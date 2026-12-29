#include "HttpServer.h"
#ifdef _WIN32
#include <winhttp.h>
#endif
#include "../core/Benchmark.h"
#include "../core/Persistence.h"
#include "JsonUtil.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <thread>

namespace server {

namespace {

bool startsWith(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string toLowerStr(const std::string& s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

bool sendAll(SOCKET sock, const char* data, size_t len) {
    size_t sentTotal = 0;
    while (sentTotal < len) {
        int chunk = (len - sentTotal > 65536) ? 65536 : static_cast<int>(len - sentTotal);
        int sent = send(sock, data + sentTotal, chunk, 0);
        if (sent <= 0) return false;
        sentTotal += static_cast<size_t>(sent);
    }
    return true;
}

bool postYouTubeMusicSearch(const std::string& query, std::string& outBody) {
    outBody.clear();
#ifdef _WIN32
    std::string payload =
        "{\"context\":{\"client\":{\"clientName\":\"WEB_REMIX\",\"clientVersion\":\"1.20240101.01.00\"}},"
        "\"query\":" + JsonUtil::str(query) + ","
        "\"params\":\"EgWKAQIIAWoMEAMQBBAJEAoQBRAV\"}";

    HINTERNET hSession = WinHttpOpen(
        L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) return false;

    WinHttpSetTimeouts(hSession, 4000, 4000, 5000, 8000);

    HINTERNET hConnect = WinHttpConnect(hSession, L"music.youtube.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"POST",
        L"/youtubei/v1/search?prettyPrint=false",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    const wchar_t* headers = L"Content-Type: application/json\r\nOrigin: https://music.youtube.com\r\n";
    BOOL sent = WinHttpSendRequest(
        hRequest,
        headers,
        static_cast<DWORD>(std::wcslen(headers)),
        reinterpret_cast<LPVOID>(const_cast<char*>(payload.data())),
        static_cast<DWORD>(payload.size()),
        static_cast<DWORD>(payload.size()),
        0);

    bool ok = false;
    if (sent && WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (WinHttpQueryHeaders(
                hRequest,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX,
                &statusCode,
                &statusSize,
                WINHTTP_NO_HEADER_INDEX) && statusCode == 200) {
            DWORD bytesAvailable = 0;
            while (WinHttpQueryDataAvailable(hRequest, &bytesAvailable) && bytesAvailable > 0) {
                std::string chunk(bytesAvailable, '\0');
                DWORD bytesRead = 0;
                if (!WinHttpReadData(hRequest, &chunk[0], bytesAvailable, &bytesRead)) {
                    outBody.clear();
                    break;
                }
                if (bytesRead == 0) break;
                chunk.resize(bytesRead);
                outBody.append(chunk);
            }
            ok = !outBody.empty();
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
#else
    (void)query;
    return false;
#endif
}

} // namespace

HttpServer::HttpServer(core::SoundSpaceEngine& engine, const std::string& publicDir, int port)
    : engine_(engine), publicDir_(publicDir), port_(port), running_(false) {}

std::string HttpServer::urlDecode(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            char hex[3] = { value[i + 1], value[i + 2], '\0' };
            char decoded = static_cast<char>(std::strtol(hex, nullptr, 16));
            out += decoded;
            i += 2;
        } else if (value[i] == '+') {
            out += ' ';
        } else {
            out += value[i];
        }
    }
    return out;
}

std::string HttpServer::getQueryParam(const std::string& query, const std::string& key, const std::string& defVal) {
    if (query.empty()) return defVal;
    size_t start = 0;
    while (start < query.size()) {
        size_t amp = query.find('&', start);
        std::string pair = (amp == std::string::npos) ? query.substr(start) : query.substr(start, amp - start);
        size_t eq = pair.find('=');
        if (eq != std::string::npos) {
            std::string k = urlDecode(pair.substr(0, eq));
            if (k == key) {
                return urlDecode(pair.substr(eq + 1));
            }
        }
        if (amp == std::string::npos) break;
        start = amp + 1;
    }
    return defVal;
}

std::string HttpServer::guessMimeType(const std::string& path) {
    std::string low = toLowerStr(path);
    if (endsWith(low, ".html")) return "text/html; charset=utf-8";
    if (endsWith(low, ".css"))  return "text/css; charset=utf-8";
    if (endsWith(low, ".js"))   return "application/javascript; charset=utf-8";
    if (endsWith(low, ".json")) return "application/json; charset=utf-8";
    if (endsWith(low, ".svg"))  return "image/svg+xml";
    if (endsWith(low, ".webp")) return "image/webp";
    if (endsWith(low, ".png"))  return "image/png";
    if (endsWith(low, ".jpg") || endsWith(low, ".jpeg")) return "image/jpeg";
    if (endsWith(low, ".ico"))  return "image/x-icon";
    if (endsWith(low, ".mp3"))  return "audio/mpeg";
    if (endsWith(low, ".wav"))  return "audio/wav";
    if (endsWith(low, ".ogg"))  return "audio/ogg";
    if (endsWith(low, ".opus")) return "audio/opus";
    if (endsWith(low, ".m4a"))  return "audio/mp4";
    if (endsWith(low, ".flac")) return "audio/flac";
    if (endsWith(low, ".csv"))  return "text/csv; charset=utf-8";
    return "application/octet-stream";
}

std::string HttpServer::sanitizeFilename(const std::string& name) {
    std::string out;
    for (size_t i = 0; i < name.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (std::isalnum(c) || c == '.' || c == '_' || c == '-') {
            out += static_cast<char>(c);
        } else if (c == ' ') {
            out += '_';
        }
    }
    // Strip leading dots to prevent traversal
    while (!out.empty() && out[0] == '.') {
        out.erase(0, 1);
    }
    if (out.empty()) out = "track.mp3";
    return out;
}

bool HttpServer::readRequest(SOCKET clientSocket, HttpRequest& req) {
    std::string raw;
    char buf[8192];
    size_t headerEnd = std::string::npos;

    while (headerEnd == std::string::npos) {
        int n = recv(clientSocket, buf, sizeof(buf), 0);
        if (n <= 0) return false;
        raw.append(buf, n);
        headerEnd = raw.find("\r\n\r\n");
        if (raw.size() > 65536 && headerEnd == std::string::npos) {
            return false; // Header too large
        }
    }

    std::string headerPart = raw.substr(0, headerEnd);
    std::string bodyPart = raw.substr(headerEnd + 4);

    std::istringstream iss(headerPart);
    std::string requestLine;
    if (!std::getline(iss, requestLine)) return false;
    if (!requestLine.empty() && requestLine[requestLine.size() - 1] == '\r') {
        requestLine.erase(requestLine.size() - 1);
    }

    std::istringstream rl(requestLine);
    std::string version;
    rl >> req.method >> req.rawTarget >> version;
    if (req.method.empty() || req.rawTarget.empty()) return false;

    size_t qPos = req.rawTarget.find('?');
    if (qPos != std::string::npos) {
        req.path = req.rawTarget.substr(0, qPos);
        req.query = req.rawTarget.substr(qPos + 1);
    } else {
        req.path = req.rawTarget;
        req.query.clear();
    }

    size_t contentLength = 0;
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string hName = toLowerStr(line.substr(0, colon));
        std::string hVal = line.substr(colon + 1);
        size_t firstNonSpace = hVal.find_first_not_of(" \t");
        if (firstNonSpace != std::string::npos) {
            hVal = hVal.substr(firstNonSpace);
        } else {
            hVal.clear();
        }

        if (hName == "content-length") {
            contentLength = static_cast<size_t>(std::strtoull(hVal.c_str(), nullptr, 10));
        } else if (hName == "range") {
            req.rangeHeader = hVal;
        } else if (hName == "accept-encoding") {
            req.acceptEncoding = hVal;
        } else if (hName == "if-none-match") {
            req.ifNoneMatch = hVal;
        } else if (hName == "content-type") {
            req.contentType = hVal;
        }
    }

    // Cap single request body at 30 MB for safe local audio upload
    if (contentLength > 30 * 1024 * 1024) return false;

    while (bodyPart.size() < contentLength) {
        int n = recv(clientSocket, buf, sizeof(buf), 0);
        if (n <= 0) break;
        bodyPart.append(buf, n);
    }
    if (bodyPart.size() > contentLength && contentLength > 0) {
        bodyPart.resize(contentLength);
    }
    req.body = bodyPart;
    return true;
}

void HttpServer::sendResponse(SOCKET clientSocket,
                              int statusCode,
                              const std::string& statusText,
                              const std::string& contentType,
                              const std::string& body,
                              const std::string& extraHeaders) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
        << "Access-Control-Allow-Headers: Content-Type, Range\r\n";
    if (extraHeaders.find("Cache-Control:") == std::string::npos) {
        hdr << "Cache-Control: no-store\r\n";
    }
    hdr << extraHeaders
        << "Connection: close\r\n\r\n";

    std::string headerStr = hdr.str();
    sendAll(clientSocket, headerStr.c_str(), headerStr.size());
    if (!body.empty()) {
        sendAll(clientSocket, body.c_str(), body.size());
    }
}

void HttpServer::sendFileResponse(SOCKET clientSocket,
                                  const std::string& filePath,
                                  const HttpRequest& req,
                                  bool immutableAsset) {
    struct stat srcStat;
    if (stat(filePath.c_str(), &srcStat) != 0) {
        sendResponse(clientSocket, 404, "Not Found", "application/json", "{\"error\":\"File not found\"}");
        return;
    }

    std::ostringstream etagStream;
    etagStream << "W/\"" << static_cast<long long>(srcStat.st_size)
               << "-" << static_cast<long long>(srcStat.st_mtime) << "\"";
    std::string etag = etagStream.str();
    std::string cacheHeader = immutableAsset
        ? "Cache-Control: public, max-age=31536000, immutable\r\n"
        : "Cache-Control: public, max-age=60, must-revalidate\r\n";

    if (req.rangeHeader.empty() && !req.ifNoneMatch.empty() && req.ifNoneMatch == etag) {
        std::ostringstream extra;
        extra << "ETag: " << etag << "\r\n"
              << cacheHeader;
        sendResponse(clientSocket, 304, "Not Modified", guessMimeType(filePath), "", extra.str());
        return;
    }

    std::string mime = guessMimeType(filePath);

    // Handle HTTP Range requests (206 Partial Content) for smooth HTML5 <audio> scrubbing
    if (!req.rangeHeader.empty() && startsWith(req.rangeHeader, "bytes=")) {
        std::ifstream file(filePath.c_str(), std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            sendResponse(clientSocket, 404, "Not Found", "application/json", "{\"error\":\"File not found\"}");
            return;
        }
        std::streamsize totalSize = file.tellg();
        if (totalSize < 0) totalSize = 0;

        std::string spec = req.rangeHeader.substr(6);
        size_t dash = spec.find('-');
        long long start = 0;
        long long end = totalSize - 1;
        if (dash != std::string::npos) {
            std::string startStr = spec.substr(0, dash);
            std::string endStr = spec.substr(dash + 1);
            if (!startStr.empty()) start = std::strtoll(startStr.c_str(), nullptr, 10);
            if (!endStr.empty()) end = std::strtoll(endStr.c_str(), nullptr, 10);
        }
        if (start < 0) start = 0;
        if (end >= totalSize) end = totalSize - 1;
        if (start > end || totalSize == 0) {
            sendResponse(clientSocket, 416, "Range Not Satisfiable", "text/plain", "");
            return;
        }

        long long length = end - start + 1;
        file.seekg(start, std::ios::beg);
        std::string chunk(static_cast<size_t>(length), '\0');
        file.read(&chunk[0], length);

        std::ostringstream extra;
        extra << "Accept-Ranges: bytes\r\n"
              << "Content-Range: bytes " << start << "-" << end << "/" << totalSize << "\r\n"
              << "ETag: " << etag << "\r\n"
              << cacheHeader;
        sendResponse(clientSocket, 206, "Partial Content", mime, chunk, extra.str());
        return;
    }

    // Serve fresh pre-compressed .gz sidecar for compressible text assets when client accepts gzip
    std::string servePath = filePath;
    bool useGzip = false;
    std::string lowPath = toLowerStr(filePath);
    bool compressible = endsWith(lowPath, ".html") || endsWith(lowPath, ".css") ||
                        endsWith(lowPath, ".js") || endsWith(lowPath, ".svg") ||
                        endsWith(lowPath, ".json");
    if (compressible && toLowerStr(req.acceptEncoding).find("gzip") != std::string::npos) {
        std::string gzPath = filePath + ".gz";
        struct stat gzStat;
        if (stat(gzPath.c_str(), &gzStat) == 0 && gzStat.st_mtime >= srcStat.st_mtime) {
            servePath = gzPath;
            useGzip = true;
        }
    }

    std::ifstream file(servePath.c_str(), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        sendResponse(clientSocket, 404, "Not Found", "application/json", "{\"error\":\"File not found\"}");
        return;
    }
    std::streamsize totalSize = file.tellg();
    if (totalSize < 0) totalSize = 0;
    file.seekg(0, std::ios::beg);
    std::string content(static_cast<size_t>(totalSize), '\0');
    if (totalSize > 0) {
        file.read(&content[0], totalSize);
    }

    std::ostringstream extra;
    extra << "Accept-Ranges: bytes\r\n"
          << "ETag: " << etag << "\r\n"
          << cacheHeader;
    if (useGzip) {
        extra << "Content-Encoding: gzip\r\n"
              << "Vary: Accept-Encoding\r\n";
    }
    sendResponse(clientSocket, 200, "OK", mime, content, extra.str());
}

std::string HttpServer::serializeSong(const core::Song& s) const {
    std::string resolvedAudioUrl = !s.audioFile.empty() ? ("/audio/" + s.audioFile) : s.streamUrl;
    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << s.id << ","
        << "\"title\":" << JsonUtil::str(s.title) << ","
        << "\"artist\":" << JsonUtil::str(s.artist) << ","
        << "\"album\":" << JsonUtil::str(s.album) << ","
        << "\"genre\":" << JsonUtil::str(s.genre) << ","
        << "\"durationSec\":" << s.durationSec << ","
        << "\"audioFile\":" << JsonUtil::str(s.audioFile) << ","
        << "\"streamUrl\":" << JsonUtil::str(s.streamUrl) << ","
        << "\"artworkUrl\":" << JsonUtil::str(s.artworkUrl) << ","
        << "\"hasAudio\":" << JsonUtil::boolean(s.hasAudioFile()) << ","
        << "\"audioUrl\":" << JsonUtil::str(resolvedAudioUrl) << ","
        << "\"coverColor\":" << JsonUtil::str(s.coverColor) << ","
        << "\"liked\":" << JsonUtil::boolean(s.liked) << ","
        << "\"playCount\":" << s.playCount
        << "}";
    return oss.str();
}

std::string HttpServer::serializeSongsArray(const dsa::DynamicArray<core::Song>& songs) const {
    std::ostringstream oss;
    oss << "[";
    for (int i = 0; i < songs.size(); ++i) {
        if (i > 0) oss << ",";
        oss << serializeSong(songs[i]);
    }
    oss << "]";
    return oss.str();
}

std::string HttpServer::serializePlaylist(const core::Playlist& pl) const {
    dsa::DynamicArray<int> ids = pl.getTrackIds();
    int totalDuration = 0;
    std::ostringstream tracksJson;
    tracksJson << "[";
    for (int i = 0; i < ids.size(); ++i) {
        if (i > 0) tracksJson << ",";
        tracksJson << ids[i];
        const core::Song* s = engine_.getSongById(ids[i]);
        if (s) totalDuration += s->durationSec;
    }
    tracksJson << "]";

    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << pl.id() << ","
        << "\"name\":" << JsonUtil::str(pl.name()) << ","
        << "\"description\":" << JsonUtil::str(pl.description()) << ","
        << "\"accentColor\":" << JsonUtil::str(pl.accentColor()) << ","
        << "\"trackCount\":" << pl.size() << ","
        << "\"totalDurationSec\":" << totalDuration << ","
        << "\"trackIds\":" << tracksJson.str()
        << "}";
    return oss.str();
}

std::string HttpServer::serializeFullState() const {
    std::ostringstream oss;
    oss << "{";
    oss << "\"library\":" << serializeSongsArray(engine_.getLibrary()) << ",";

    // Playlists
    oss << "\"playlists\":[";
    const dsa::DynamicArray<core::Playlist>& pls = engine_.getPlaylists();
    for (int i = 0; i < pls.size(); ++i) {
        if (i > 0) oss << ",";
        oss << serializePlaylist(pls[i]);
    }
    oss << "],";

    // Playback state
    oss << "\"playback\":{";
    oss << "\"currentSongId\":" << engine_.currentSongId() << ",";
    const core::Song* curr = engine_.getSongById(engine_.currentSongId());
    if (curr) {
        oss << "\"currentSong\":" << serializeSong(*curr) << ",";
    } else {
        oss << "\"currentSong\":null,";
    }
    oss << "\"activePlaylistId\":" << engine_.activePlaylistId() << ",";
    oss << "\"isPlaying\":" << JsonUtil::boolean(engine_.isPlaying()) << ",";
    oss << "\"shuffle\":" << JsonUtil::boolean(engine_.isShuffleEnabled()) << ",";
    oss << "\"repeatMode\":" << JsonUtil::str(engine_.repeatModeString()) << ",";
    oss << "\"lastSource\":" << JsonUtil::str(engine_.lastPlaybackSource());
    oss << "},";

    // Regular Queue (FIFO)
    dsa::DynamicArray<int> reg = engine_.regularQueue().toArray();
    oss << "\"regularQueue\":[";
    for (int i = 0; i < reg.size(); ++i) {
        if (i > 0) oss << ",";
        oss << reg[i];
    }
    oss << "],";

    // Priority Queue (Sorted order + raw heap index mapping)
    dsa::DynamicArray<dsa::PriorityQueue<int>::Item> heapArr = engine_.priorityQueue().toHeapArray();
    dsa::DynamicArray<dsa::PriorityQueue<int>::Item> sortedArr = engine_.priorityQueue().toSortedArray();
    oss << "\"priorityQueue\":[";
    for (int i = 0; i < sortedArr.size(); ++i) {
        if (i > 0) oss << ",";
        int heapIdx = -1;
        for (int h = 0; h < heapArr.size(); ++h) {
            if (heapArr[h].seq == sortedArr[i].seq) {
                heapIdx = h;
                break;
            }
        }
        oss << "{\"songId\":" << sortedArr[i].value
            << ",\"priority\":" << sortedArr[i].priority
            << ",\"seq\":" << sortedArr[i].seq
            << ",\"heapIndex\":" << heapIdx << "}";
    }
    oss << "],";

    // History Stack (top first)
    dsa::DynamicArray<int> hist = engine_.historyStack().toArray();
    oss << "\"historyStack\":[";
    for (int i = 0; i < hist.size(); ++i) {
        if (i > 0) oss << ",";
        oss << hist[i];
    }
    oss << "],";

    // Undo Stack (top first)
    dsa::DynamicArray<core::EditAction> undos = engine_.getUndoStack().toArray();
    oss << "\"undoStack\":[";
    for (int i = 0; i < undos.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"type\":" << JsonUtil::str(undos[i].typeName())
            << ",\"label\":" << JsonUtil::str(undos[i].label) << "}";
    }
    oss << "],";

    oss << "\"stats\":{"
        << "\"songCount\":" << engine_.getLibrary().size() << ","
        << "\"playlistCount\":" << engine_.getPlaylists().size() << ","
        << "\"bstHeight\":" << engine_.titleIndex().height() << ","
        << "\"circularRingSize\":" << engine_.repeatAllRing().size()
        << "}";

    oss << "}";
    return oss.str();
}

std::string HttpServer::serializeDsaInspect() const {
    std::ostringstream oss;
    oss << "{";

    // 1. Doubly Linked List (active playlist or first playlist)
    const core::Playlist* targetPl = nullptr;
    if (engine_.activePlaylistId() > 0) {
        targetPl = engine_.getPlaylistById(engine_.activePlaylistId());
    }
    if (!targetPl && !engine_.getPlaylists().empty()) {
        targetPl = &engine_.getPlaylists()[0];
    }
    oss << "\"doublyLinkedList\":{";
    if (targetPl) {
        oss << "\"playlistId\":" << targetPl->id() << ","
            << "\"playlistName\":" << JsonUtil::str(targetPl->name()) << ","
            << "\"size\":" << targetPl->size() << ","
            << "\"nodes\":[";
        dsa::DynamicArray<int> ids = targetPl->getTrackIds();
        for (int i = 0; i < ids.size(); ++i) {
            if (i > 0) oss << ",";
            const core::Song* s = engine_.getSongById(ids[i]);
            oss << "{\"index\":" << i
                << ",\"songId\":" << ids[i]
                << ",\"title\":" << JsonUtil::str(s ? s->title : "Unknown")
                << ",\"hasPrev\":" << JsonUtil::boolean(i > 0)
                << ",\"hasNext\":" << JsonUtil::boolean(i + 1 < ids.size())
                << "}";
        }
        oss << "]";
    } else {
        oss << "\"playlistId\":-1,\"playlistName\":\"None\",\"size\":0,\"nodes\":[]";
    }
    oss << "},";

    // 2. Circular Linked List (Repeat-All Ring)
    dsa::DynamicArray<int> ring = engine_.repeatAllRing().toArray();
    oss << "\"circularLinkedList\":{"
        << "\"size\":" << ring.size() << ","
        << "\"cursorIndex\":" << engine_.repeatAllRing().cursorIndex() << ","
        << "\"tailLinksToHead\":" << JsonUtil::boolean(engine_.repeatAllRing().isCircularValid()) << ","
        << "\"repeatMode\":" << JsonUtil::str(engine_.repeatModeString()) << ","
        << "\"nodes\":[";
    for (int i = 0; i < ring.size(); ++i) {
        if (i > 0) oss << ",";
        const core::Song* s = engine_.getSongById(ring[i]);
        oss << "{\"index\":" << i
            << ",\"songId\":" << ring[i]
            << ",\"title\":" << JsonUtil::str(s ? s->title : "Unknown")
            << ",\"nextIndex\":" << ((i + 1) % ring.size())
            << "}";
    }
    oss << "]},";

    // 3. Regular FIFO Queue
    dsa::DynamicArray<int> reg = engine_.regularQueue().toArray();
    oss << "\"queue\":{\"size\":" << reg.size() << ",\"nodes\":[";
    for (int i = 0; i < reg.size(); ++i) {
        if (i > 0) oss << ",";
        const core::Song* s = engine_.getSongById(reg[i]);
        oss << "{\"index\":" << i
            << ",\"songId\":" << reg[i]
            << ",\"title\":" << JsonUtil::str(s ? s->title : "Unknown")
            << "}";
    }
    oss << "]},";

    // 4. Priority Queue (Raw Max-Heap array for tree rendering)
    dsa::DynamicArray<dsa::PriorityQueue<int>::Item> heap = engine_.priorityQueue().toHeapArray();
    oss << "\"priorityQueueHeap\":{\"size\":" << heap.size() << ",\"heapArray\":[";
    for (int i = 0; i < heap.size(); ++i) {
        if (i > 0) oss << ",";
        const core::Song* s = engine_.getSongById(heap[i].value);
        oss << "{\"heapIndex\":" << i
            << ",\"parentIndex\":" << (i == 0 ? -1 : (i - 1) / 2)
            << ",\"leftIndex\":" << ((2 * i + 1 < heap.size()) ? (2 * i + 1) : -1)
            << ",\"rightIndex\":" << ((2 * i + 2 < heap.size()) ? (2 * i + 2) : -1)
            << ",\"songId\":" << heap[i].value
            << ",\"title\":" << JsonUtil::str(s ? s->title : "Unknown")
            << ",\"priority\":" << heap[i].priority
            << ",\"seq\":" << heap[i].seq
            << "}";
    }
    oss << "]},";

    // 5. Playback History Stack & Undo Stack
    dsa::DynamicArray<int> hist = engine_.historyStack().toArray();
    oss << "\"historyStack\":{\"size\":" << hist.size() << ",\"items\":[";
    for (int i = 0; i < hist.size(); ++i) {
        if (i > 0) oss << ",";
        const core::Song* s = engine_.getSongById(hist[i]);
        oss << "{\"songId\":" << hist[i]
            << ",\"title\":" << JsonUtil::str(s ? s->title : "Unknown") << "}";
    }
    oss << "]},";

    dsa::DynamicArray<core::EditAction> undos = engine_.getUndoStack().toArray();
    oss << "\"undoStack\":{\"size\":" << undos.size() << ",\"items\":[";
    for (int i = 0; i < undos.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"type\":" << JsonUtil::str(undos[i].typeName())
            << ",\"label\":" << JsonUtil::str(undos[i].label) << "}";
    }
    oss << "]},";

    // 6. Binary Search Tree (Title Index)
    dsa::DynamicArray<dsa::BinarySearchTree::VisualNode> bstNodes = engine_.titleIndex().exportVisualNodes(63);
    dsa::DynamicArray<int> inOrder = engine_.titleIndex().inOrderTraversal();
    oss << "\"binarySearchTree\":{"
        << "\"size\":" << engine_.titleIndex().size() << ","
        << "\"height\":" << engine_.titleIndex().height() << ","
        << "\"rootSongId\":" << engine_.titleIndex().rootSongId() << ","
        << "\"nodes\":[";
    for (int i = 0; i < bstNodes.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"songId\":" << bstNodes[i].songId
            << ",\"title\":" << JsonUtil::str(bstNodes[i].title)
            << ",\"leftSongId\":" << bstNodes[i].leftSongId
            << ",\"rightSongId\":" << bstNodes[i].rightSongId
            << ",\"depth\":" << bstNodes[i].depth
            << "}";
    }
    oss << "],\"inOrderTitles\":[";
    for (int i = 0; i < inOrder.size(); ++i) {
        if (i > 0) oss << ",";
        const core::Song* s = engine_.getSongById(inOrder[i]);
        oss << JsonUtil::str(s ? s->title : "Unknown");
    }
    oss << "]}";

    oss << "}";
    return oss.str();
}

std::string HttpServer::routeApi(const HttpRequest& req, int& statusCode, std::string& contentType) {
    statusCode = 200;
    contentType = "application/json; charset=utf-8";

    const std::string& path = req.path;
    const std::string& method = req.method;

    // GET /api/online/ytmusic?q=... (unlocked external call with 5-minute TTL cache)
    if (method == "GET" && path == "/api/online/ytmusic") {
        std::string q = getQueryParam(req.query, "q", "");
        if (q.empty()) {
            return "{\"contents\":null}";
        }
        std::string cacheKey = toLowerStr(q);
        std::time_t now = std::time(nullptr);
        {
            std::lock_guard<std::mutex> lock(ytCacheMutex_);
            auto it = ytCache_.find(cacheKey);
            if (it != ytCache_.end() && (now - it->second.storedAt) < 300) {
                contentType = "application/json; charset=utf-8";
                return it->second.body;
            }
        }
        std::string ytJson;
        if (!postYouTubeMusicSearch(q, ytJson)) {
            statusCode = 502;
            return "{\"error\":\"YouTube Music search unavailable\"}";
        }
        {
            std::lock_guard<std::mutex> lock(ytCacheMutex_);
            if (ytCache_.size() >= 32) {
                auto oldest = ytCache_.begin();
                for (auto it = ytCache_.begin(); it != ytCache_.end(); ++it) {
                    if (it->second.storedAt < oldest->second.storedAt) oldest = it;
                }
                ytCache_.erase(oldest);
            }
            ytCache_[cacheKey] = CacheEntry{ ytJson, now };
        }
        contentType = "application/json; charset=utf-8";
        return ytJson;
    }

    // Benchmarks (stateless, runs without holding engineMutex_)
    if (method == "GET" && path == "/api/benchmarks") {
        std::string sizesParam = getQueryParam(req.query, "sizes", "100,500,1000,2500,5000");
        std::string field = getQueryParam(req.query, "field", "title");
        std::string format = getQueryParam(req.query, "format", "json");

        dsa::DynamicArray<int> sizes;
        std::istringstream iss(sizesParam);
        std::string token;
        while (std::getline(iss, token, ',')) {
            int val = std::atoi(token.c_str());
            if (val > 0) sizes.pushBack(val);
        }
        if (sizes.empty()) {
            sizes.pushBack(100);
            sizes.pushBack(500);
            sizes.pushBack(1000);
            sizes.pushBack(2500);
        }

        dsa::DynamicArray<core::BenchmarkPoint> pts = core::BenchmarkRunner::runSuite(sizes, field);
        std::string csv = core::BenchmarkRunner::toCsv(pts);

        if (format == "csv") {
            contentType = "text/csv; charset=utf-8";
            return csv;
        }

        std::ostringstream oss;
        oss << "{\"field\":" << JsonUtil::str(field) << ",\"points\":[";
        for (int i = 0; i < pts.size(); ++i) {
            if (i > 0) oss << ",";
            const core::BenchmarkPoint& p = pts[i];
            oss << "{"
                << "\"n\":" << p.datasetSize << ","
                << "\"mergeSortUs\":" << JsonUtil::num(p.mergeSortUs, 2) << ","
                << "\"mergeSortComparisons\":" << p.mergeSortComparisons << ","
                << "\"insertionSortUs\":" << JsonUtil::num(p.insertionSortUs, 2) << ","
                << "\"insertionSortComparisons\":" << p.insertionSortComparisons << ","
                << "\"binarySearchUs\":" << JsonUtil::num(p.binarySearchUs, 3) << ","
                << "\"binarySearchComparisons\":" << p.binarySearchComparisons << ","
                << "\"linearSearchUs\":" << JsonUtil::num(p.linearSearchUs, 3) << ","
                << "\"linearSearchComparisons\":" << p.linearSearchComparisons << ","
                << "\"bstSearchUs\":" << JsonUtil::num(p.bstSearchUs, 3) << ","
                << "\"bstSearchComparisons\":" << p.bstSearchComparisons
                << "}";
        }
        oss << "],\"csv\":" << JsonUtil::str(csv) << "}";
        return oss.str();
    }

    std::lock_guard<std::mutex> lock(engineMutex_);

    // GET /api/state
    if (method == "GET" && path == "/api/state") {
        return serializeFullState();
    }

    // GET /api/dsa/inspect
    if (method == "GET" && path == "/api/dsa/inspect") {
        return serializeDsaInspect();
    }

    // POST /api/upload-audio?filename=...
    if (method == "POST" && path == "/api/upload-audio") {
        std::string rawName = getQueryParam(req.query, "filename", "uploaded_track.mp3");
        std::string safeName = sanitizeFilename(rawName);
        core::Persistence::ensureDataDirectories(engine_.dataDir());

        // Add timestamp prefix to avoid collisions
        std::ostringstream fname;
        fname << static_cast<unsigned long>(std::time(nullptr)) << "_" << safeName;
        std::string finalName = fname.str();
        std::string fullPath = engine_.dataDir() + "/audio/" + finalName;

        std::ofstream out(fullPath.c_str(), std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            statusCode = 500;
            return "{\"error\":\"Failed to write audio file\"}";
        }
        out.write(req.body.data(), static_cast<std::streamsize>(req.body.size()));
        out.close();

        return "{\"ok\":true,\"audioFile\":" + JsonUtil::str(finalName) +
               ",\"audioUrl\":" + JsonUtil::str("/audio/" + finalName) + "}";
    }

    // POST /api/songs
    if (method == "POST" && path == "/api/songs") {
        std::string title = JsonUtil::getString(req.body, "title");
        std::string artist = JsonUtil::getString(req.body, "artist", "Unknown Artist");
        std::string album = JsonUtil::getString(req.body, "album", "Single");
        std::string genre = JsonUtil::getString(req.body, "genre", "Pop");
        int duration = JsonUtil::getInt(req.body, "durationSec", 180);
        std::string audioFile = JsonUtil::getString(req.body, "audioFile", "");
        std::string coverColor = JsonUtil::getString(req.body, "coverColor", "");
        std::string streamUrl = JsonUtil::getString(req.body, "streamUrl", "");
        std::string artworkUrl = JsonUtil::getString(req.body, "artworkUrl", "");

        if (title.empty()) {
            statusCode = 400;
            return "{\"error\":\"Title is required\"}";
        }

        // Deduplicate if an online track with the same streamUrl or title+artist already exists
        if (!streamUrl.empty()) {
            const dsa::DynamicArray<core::Song>& lib = engine_.getLibrary();
            for (int i = 0; i < lib.size(); ++i) {
                bool sameStream = (lib[i].streamUrl == streamUrl);
                bool sameTrack = (dsa::toLowerCopy(lib[i].title) == dsa::toLowerCopy(title) &&
                                  dsa::toLowerCopy(lib[i].artist) == dsa::toLowerCopy(artist));
                if (sameStream || sameTrack) {
                    bool existingIsItunes = (lib[i].streamUrl.find("itunes.apple.com") != std::string::npos);
                    bool incomingIsItunes = (streamUrl.find("itunes.apple.com") != std::string::npos);
                    if (sameTrack && existingIsItunes && !incomingIsItunes) {
                        engine_.upgradeSongStream(lib[i].id, streamUrl, artworkUrl, duration);
                        engine_.saveToDisk();
                        const core::Song* updated = engine_.getSongById(lib[i].id);
                        return "{\"ok\":true,\"upgraded\":true,\"song\":" + serializeSong(*updated) + ",\"state\":" + serializeFullState() + "}";
                    }
                    return "{\"ok\":true,\"alreadyExists\":true,\"song\":" + serializeSong(lib[i]) + ",\"state\":" + serializeFullState() + "}";
                }
            }
        }

        core::Song added = engine_.addSong(title, artist, album, genre, duration, audioFile, coverColor, streamUrl, artworkUrl);
        engine_.saveToDisk();
        return "{\"ok\":true,\"song\":" + serializeSong(added) + ",\"state\":" + serializeFullState() + "}";
    }

    // Songs by ID: /api/songs/<id> or /api/songs/<id>/like
    if (startsWith(path, "/api/songs/")) {
        std::string rest = path.substr(11);
        size_t slash = rest.find('/');
        int songId = std::atoi((slash == std::string::npos ? rest : rest.substr(0, slash)).c_str());
        std::string sub = (slash == std::string::npos) ? "" : rest.substr(slash + 1);

        if (method == "POST" && sub == "like") {
            if (!engine_.toggleLikeSong(songId)) {
                statusCode = 404;
                return "{\"error\":\"Song not found\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }
        if (method == "DELETE" && sub.empty()) {
            if (!engine_.removeSong(songId)) {
                statusCode = 404;
                return "{\"error\":\"Song not found\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }
        if (method == "PUT" && sub.empty()) {
            std::string title = JsonUtil::getString(req.body, "title");
            std::string artist = JsonUtil::getString(req.body, "artist");
            std::string album = JsonUtil::getString(req.body, "album");
            std::string genre = JsonUtil::getString(req.body, "genre");
            int duration = JsonUtil::getInt(req.body, "durationSec", 180);
            std::string audioFile = JsonUtil::getString(req.body, "audioFile", "");
            if (!engine_.updateSong(songId, title, artist, album, genre, duration, audioFile)) {
                statusCode = 404;
                return "{\"error\":\"Song not found\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }
    }

    // GET /api/library/sort
    if (method == "GET" && path == "/api/library/sort") {
        std::string field = getQueryParam(req.query, "field", "title");
        std::string algo = getQueryParam(req.query, "algo", "merge");
        bool asc = (getQueryParam(req.query, "order", "asc") != "desc");
        bool persist = (getQueryParam(req.query, "persist", "0") == "1");

        core::LibrarySortResult res = engine_.sortLibrary(field, algo, asc, persist);
        if (persist) engine_.saveToDisk();

        std::ostringstream oss;
        oss << "{"
            << "\"algorithm\":" << JsonUtil::str(res.stats.algorithm) << ","
            << "\"field\":" << JsonUtil::str(res.field) << ","
            << "\"ascending\":" << JsonUtil::boolean(res.ascending) << ","
            << "\"elapsedUs\":" << JsonUtil::num(res.stats.elapsedUs, 3) << ","
            << "\"comparisons\":" << res.stats.comparisons << ","
            << "\"writes\":" << res.stats.writes << ","
            << "\"itemCount\":" << res.stats.itemCount << ","
            << "\"songs\":" << serializeSongsArray(res.songs)
            << "}";
        return oss.str();
    }

    // GET /api/library/search
    if (method == "GET" && path == "/api/library/search") {
        std::string q = getQueryParam(req.query, "q", "");
        std::string field = getQueryParam(req.query, "field", "all");
        std::string mode = getQueryParam(req.query, "mode", "linear");

        core::LibrarySearchResult res = engine_.searchLibrary(q, field, mode);
        std::ostringstream oss;
        oss << "{"
            << "\"algorithm\":" << JsonUtil::str(res.algorithm) << ","
            << "\"field\":" << JsonUtil::str(res.field) << ","
            << "\"query\":" << JsonUtil::str(q) << ","
            << "\"elapsedUs\":" << JsonUtil::num(res.elapsedUs, 3) << ","
            << "\"comparisons\":" << res.comparisons << ","
            << "\"totalScanned\":" << res.totalScanned << ","
            << "\"songs\":" << serializeSongsArray(res.songs)
            << "}";
        return oss.str();
    }

    // POST /api/playlists
    if (method == "POST" && path == "/api/playlists") {
        std::string name = JsonUtil::getString(req.body, "name");
        std::string desc = JsonUtil::getString(req.body, "description", "");
        std::string color = JsonUtil::getString(req.body, "accentColor", "");
        if (name.empty()) {
            statusCode = 400;
            return "{\"error\":\"Playlist name is required\"}";
        }
        core::Playlist pl = engine_.createPlaylist(name, desc, color);
        engine_.saveToDisk();
        return "{\"ok\":true,\"playlist\":" + serializePlaylist(pl) + ",\"state\":" + serializeFullState() + "}";
    }

    // /api/playlists/<id>/...
    if (startsWith(path, "/api/playlists/")) {
        std::string rest = path.substr(15);
        size_t slash = rest.find('/');
        int plId = std::atoi((slash == std::string::npos ? rest : rest.substr(0, slash)).c_str());
        std::string sub = (slash == std::string::npos) ? "" : rest.substr(slash + 1);

        if (method == "DELETE" && sub.empty()) {
            if (!engine_.deletePlaylist(plId)) {
                statusCode = 404;
                return "{\"error\":\"Playlist not found\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }

        if (method == "PUT" && sub.empty()) {
            std::string name = JsonUtil::getString(req.body, "name");
            std::string desc = JsonUtil::getString(req.body, "description");
            if (!engine_.renamePlaylist(plId, name, desc)) {
                statusCode = 404;
                return "{\"error\":\"Playlist not found\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }

        if (method == "POST" && sub == "songs") {
            int songId = JsonUtil::getInt(req.body, "songId", -1);
            int insertIdx = JsonUtil::getInt(req.body, "index", -1);
            if (!engine_.addSongToPlaylist(plId, songId, insertIdx, true)) {
                statusCode = 400;
                return "{\"error\":\"Invalid playlist or song ID\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }

        if (method == "DELETE" && startsWith(sub, "songs/")) {
            int trackIndex = std::atoi(sub.substr(6).c_str());
            if (!engine_.removeSongFromPlaylist(plId, trackIndex, true)) {
                statusCode = 400;
                return "{\"error\":\"Invalid playlist or track index\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }

        if (method == "POST" && sub == "reorder") {
            int fromIdx = JsonUtil::getInt(req.body, "fromIndex", -1);
            int toIdx = JsonUtil::getInt(req.body, "toIndex", -1);
            if (!engine_.reorderPlaylistSong(plId, fromIdx, toIdx, true)) {
                statusCode = 400;
                return "{\"error\":\"Invalid reorder indices\"}";
            }
            engine_.saveToDisk();
            return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
        }
    }

    // Queue endpoints
    if (method == "POST" && path == "/api/queue/regular") {
        int songId = JsonUtil::getInt(req.body, "songId", -1);
        if (!engine_.enqueueRegular(songId, true)) {
            statusCode = 400;
            return "{\"error\":\"Song not found\"}";
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/queue/regular/reorder") {
        int fromIdx = JsonUtil::getInt(req.body, "fromIndex", -1);
        int toIdx = JsonUtil::getInt(req.body, "toIndex", -1);
        if (!engine_.reorderRegularQueue(fromIdx, toIdx, true)) {
            statusCode = 400;
            return "{\"error\":\"Invalid reorder indices\"}";
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/queue/regular/clear") {
        engine_.clearRegularQueue();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "DELETE" && startsWith(path, "/api/queue/regular/")) {
        int idx = std::atoi(path.substr(19).c_str());
        if (!engine_.removeRegularQueueAt(idx, true)) {
            statusCode = 400;
            return "{\"error\":\"Invalid queue index\"}";
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }

    // Priority Queue endpoints
    if (method == "POST" && path == "/api/queue/priority") {
        int songId = JsonUtil::getInt(req.body, "songId", -1);
        int priority = JsonUtil::getInt(req.body, "priority", 5);
        if (!engine_.enqueuePriority(songId, priority, true)) {
            statusCode = 400;
            return "{\"error\":\"Song not found\"}";
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/queue/priority/clear") {
        engine_.clearPriorityQueue();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "DELETE" && startsWith(path, "/api/queue/priority/")) {
        int heapIdx = std::atoi(path.substr(20).c_str());
        if (!engine_.removePriorityAtHeapIndex(heapIdx, true)) {
            statusCode = 400;
            return "{\"error\":\"Invalid heap index\"}";
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }

    // Undo Stack
    if (method == "POST" && path == "/api/undo") {
        std::string undone;
        bool ok = engine_.undoLastEdit(undone);
        if (ok) engine_.saveToDisk();
        return "{\"ok\":" + JsonUtil::boolean(ok) +
               ",\"undone\":" + JsonUtil::str(undone) +
               ",\"state\":" + serializeFullState() + "}";
    }

    // Playback endpoints
    if (method == "POST" && path == "/api/playback/play") {
        if (JsonUtil::hasKey(req.body, "songId")) {
            int songId = JsonUtil::getInt(req.body, "songId", -1);
            int plId = JsonUtil::hasKey(req.body, "playlistId") ? JsonUtil::getInt(req.body, "playlistId", -1) : -2;
            engine_.playSong(songId, plId);
        } else if (JsonUtil::hasKey(req.body, "playlistId")) {
            int plId = JsonUtil::getInt(req.body, "playlistId", -1);
            int startIdx = JsonUtil::getInt(req.body, "startIndex", 0);
            engine_.playPlaylist(plId, startIdx);
        }
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/playback/toggle") {
        if (JsonUtil::hasKey(req.body, "playing")) {
            engine_.setPlaying(JsonUtil::getBool(req.body, "playing", true));
        } else {
            engine_.togglePlayPause();
        }
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/playback/next") {
        bool autoEnded = JsonUtil::getBool(req.body, "autoEnded", false);
        engine_.nextTrack(autoEnded);
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/playback/prev") {
        engine_.previousTrack();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/playback/shuffle") {
        engine_.toggleShuffle();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/playback/repeat") {
        engine_.cycleRepeatMode();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }

    // Persistence manual triggers
    if (method == "POST" && path == "/api/persistence/save") {
        bool ok = engine_.saveToDisk();
        return "{\"ok\":" + JsonUtil::boolean(ok) + "}";
    }
    if (method == "POST" && path == "/api/persistence/reload") {
        bool ok = engine_.loadFromDisk();
        return "{\"ok\":" + JsonUtil::boolean(ok) + ",\"state\":" + serializeFullState() + "}";
    }
    if (method == "POST" && path == "/api/persistence/reset") {
        engine_.seedDefaultLibrary();
        engine_.saveToDisk();
        return "{\"ok\":true,\"state\":" + serializeFullState() + "}";
    }

    statusCode = 404;
    return "{\"error\":\"API endpoint not found\"}";
}

void HttpServer::handleClient(SOCKET clientSocket) {
    HttpRequest req;
    if (!readRequest(clientSocket, req)) {
        closesocket(clientSocket);
        return;
    }

    if (req.method == "OPTIONS") {
        sendResponse(clientSocket, 204, "No Content", "text/plain", "");
        closesocket(clientSocket);
        return;
    }

    if (startsWith(req.path, "/api/")) {
        int statusCode = 200;
        std::string contentType = "application/json; charset=utf-8";
        std::string body = routeApi(req, statusCode, contentType);
        const char* statusText = (statusCode == 200) ? "OK" : (statusCode == 400 ? "Bad Request" : (statusCode == 404 ? "Not Found" : "Internal Server Error"));
        sendResponse(clientSocket, statusCode, statusText, contentType, body);
        closesocket(clientSocket);
        return;
    }

    if (startsWith(req.path, "/audio/")) {
        std::string fileName = sanitizeFilename(urlDecode(req.path.substr(7)));
        std::string fullPath = engine_.dataDir() + "/audio/" + fileName;
        sendFileResponse(clientSocket, fullPath, req, true);
        closesocket(clientSocket);
        return;
    }

    // Static Web UI files from public/
    std::string relPath = req.path;
    if (relPath == "/" || relPath.empty()) {
        relPath = "/index.html";
    }
    if (relPath.find("..") != std::string::npos) {
        sendResponse(clientSocket, 403, "Forbidden", "text/plain", "Forbidden");
        closesocket(clientSocket);
        return;
    }

    bool immutableAsset = startsWith(relPath, "/covers/");
    std::string fullStatic = publicDir_ + relPath;
    sendFileResponse(clientSocket, fullStatic, req, immutableAsset);
    closesocket(clientSocket);
}

bool HttpServer::start() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[Error] WSAStartup failed.\n";
        return false;
    }

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET) {
        std::cerr << "[Error] Failed to create listen socket.\n";
        WSACleanup();
        return false;
    }

    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<u_short>(port_));

    if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[Error] Failed to bind port " << port_ << ".\n";
        closesocket(listenSock);
        WSACleanup();
        return false;
    }

    if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "[Error] Failed to listen on port " << port_ << ".\n";
        closesocket(listenSock);
        WSACleanup();
        return false;
    }

    running_ = true;
    std::cout << "=========================================================\n";
    std::cout << "  SoundSpace - C++ DSA Music Management & Playback Engine\n";
    std::cout << "  Server listening at: http://localhost:" << port_ << "\n";
    std::cout << "  Library loaded: " << engine_.getLibrary().size() << " tracks, "
              << engine_.getPlaylists().size() << " playlists\n";
    std::cout << "  Press Ctrl+C to stop.\n";
    std::cout << "=========================================================\n";
    std::cout.flush();

    while (running_) {
        SOCKET clientSock = accept(listenSock, nullptr, nullptr);
        if (clientSock == INVALID_SOCKET) {
            if (!running_) break;
            continue;
        }
        // Set recv timeout to prevent stalled keep-alive sockets from blocking
        DWORD timeoutMs = 4000;
        setsockopt(clientSock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        std::thread(&HttpServer::handleClient, this, clientSock).detach();
    }

    closesocket(listenSock);
    WSACleanup();
    return true;
}

void HttpServer::stop() {
    running_ = false;
}

} // namespace server

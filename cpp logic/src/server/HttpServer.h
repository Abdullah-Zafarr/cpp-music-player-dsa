#ifndef SOUNDSPACE_HTTP_SERVER_H
#define SOUNDSPACE_HTTP_SERVER_H

#include "../core/SoundSpaceEngine.h"
#include <ctime>
#include <mutex>
#include <string>
#include <unordered_map>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

namespace server {

struct HttpRequest {
    std::string method;
    std::string rawTarget;
    std::string path;
    std::string query;
    std::string rangeHeader;
    std::string acceptEncoding;
    std::string ifNoneMatch;
    std::string contentType;
    std::string body;
};

class HttpServer {
private:
    struct CacheEntry {
        std::string body;
        std::time_t storedAt;
    };

    core::SoundSpaceEngine& engine_;
    std::string publicDir_;
    int port_;
    bool running_;
    std::mutex engineMutex_;
    std::mutex ytCacheMutex_;
    std::unordered_map<std::string, CacheEntry> ytCache_;

    void handleClient(SOCKET clientSocket);
    bool readRequest(SOCKET clientSocket, HttpRequest& req);
    void sendResponse(SOCKET clientSocket,
                      int statusCode,
                      const std::string& statusText,
                      const std::string& contentType,
                      const std::string& body,
                      const std::string& extraHeaders = "");
    void sendFileResponse(SOCKET clientSocket,
                          const std::string& filePath,
                          const HttpRequest& req,
                          bool immutableAsset);

    // Route handlers
    std::string routeApi(const HttpRequest& req, int& statusCode, std::string& contentType);

    // JSON Serializers
    std::string serializeSong(const core::Song& s) const;
    std::string serializeSongsArray(const dsa::DynamicArray<core::Song>& songs) const;
    std::string serializePlaylist(const core::Playlist& pl) const;
    std::string serializeFullState() const;
    std::string serializeDsaInspect() const;

    // Helpers
    static std::string urlDecode(const std::string& value);
    static std::string getQueryParam(const std::string& query, const std::string& key, const std::string& defVal = "");
    static std::string guessMimeType(const std::string& path);
    static std::string sanitizeFilename(const std::string& name);

public:
    HttpServer(core::SoundSpaceEngine& engine, const std::string& publicDir = "frontend/public", int port = 8080);
    bool start();
    void stop();
};

} // namespace server

#endif // SOUNDSPACE_HTTP_SERVER_H

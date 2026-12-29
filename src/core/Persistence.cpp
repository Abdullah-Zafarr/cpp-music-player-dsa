#include "Persistence.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace core {

namespace {

void createDirIfMissing(const std::string& path) {
#ifdef _WIN32
    CreateDirectoryA(path.c_str(), nullptr);
#else
    mkdir(path.c_str(), 0755);
#endif
}

bool fileExists(const std::string& path) {
    std::ifstream f(path.c_str());
    return f.good();
}

void writeLE16(std::ofstream& out, uint16_t val) {
    char buf[2];
    buf[0] = static_cast<char>(val & 0xFF);
    buf[1] = static_cast<char>((val >> 8) & 0xFF);
    out.write(buf, 2);
}

void writeLE32(std::ofstream& out, uint32_t val) {
    char buf[4];
    buf[0] = static_cast<char>(val & 0xFF);
    buf[1] = static_cast<char>((val >> 8) & 0xFF);
    buf[2] = static_cast<char>((val >> 16) & 0xFF);
    buf[3] = static_cast<char>((val >> 24) & 0xFF);
    out.write(buf, 4);
}

} // namespace

bool Persistence::ensureDataDirectories(const std::string& dataDir) {
    createDirIfMissing(dataDir);
    createDirIfMissing(dataDir + "/audio");
    return true;
}

bool Persistence::hasSavedData(const std::string& dataDir) {
    return fileExists(dataDir + "/library.txt");
}

std::string Persistence::escapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i) {
        char c = value[i];
        if (c == '\\') out += "\\\\";
        else if (c == '|') out += "\\|";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') continue;
        else out += c;
    }
    return out;
}

std::string Persistence::unescapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            char next = value[i + 1];
            if (next == 'n') out += '\n';
            else out += next;
            ++i;
        } else {
            out += value[i];
        }
    }
    return out;
}

dsa::DynamicArray<std::string> Persistence::splitEscapedLine(const std::string& line, char delim) {
    dsa::DynamicArray<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            current += line[i];
            current += line[i + 1];
            ++i;
        } else if (line[i] == delim) {
            fields.pushBack(unescapeField(current));
            current.clear();
        } else {
            current += line[i];
        }
    }
    fields.pushBack(unescapeField(current));
    return fields;
}

bool Persistence::saveAll(const SoundSpaceEngine& engine, const std::string& dataDir) {
    ensureDataDirectories(dataDir);

    // 1. Save Library (data/library.txt)
    {
        std::ofstream out((dataDir + "/library.txt").c_str(), std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;
        out << "# SOUNDSPACE_LIBRARY_V1\n";
        const dsa::DynamicArray<Song>& lib = engine.getLibrary();
        for (int i = 0; i < lib.size(); ++i) {
            const Song& s = lib[i];
            out << s.id << "|"
                << escapeField(s.title) << "|"
                << escapeField(s.artist) << "|"
                << escapeField(s.album) << "|"
                << escapeField(s.genre) << "|"
                << s.durationSec << "|"
                << escapeField(s.audioFile) << "|"
                << escapeField(s.coverColor) << "|"
                << (s.liked ? 1 : 0) << "|"
                << s.playCount << "|"
                << escapeField(s.streamUrl) << "|"
                << escapeField(s.artworkUrl) << "\n";
        }
    }

    // 2. Save Playlists (data/playlists.txt)
    {
        std::ofstream out((dataDir + "/playlists.txt").c_str(), std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;
        out << "# SOUNDSPACE_PLAYLISTS_V1\n";
        const dsa::DynamicArray<Playlist>& pls = engine.getPlaylists();
        for (int i = 0; i < pls.size(); ++i) {
            const Playlist& pl = pls[i];
            dsa::DynamicArray<int> trackIds = pl.getTrackIds();
            std::ostringstream idsStr;
            for (int j = 0; j < trackIds.size(); ++j) {
                if (j > 0) idsStr << ",";
                idsStr << trackIds[j];
            }
            out << pl.id() << "|"
                << escapeField(pl.name()) << "|"
                << escapeField(pl.description()) << "|"
                << escapeField(pl.accentColor()) << "|"
                << idsStr.str() << "\n";
        }
    }

    // 3. Save Queue, Priority Queue & Playback State (data/queue.txt)
    {
        std::ofstream out((dataDir + "/queue.txt").c_str(), std::ios::out | std::ios::trunc);
        if (!out.is_open()) return false;
        out << "# SOUNDSPACE_QUEUE_V1\n";
        out << "STATE|" << engine.currentSongId() << "|"
            << engine.activePlaylistId() << "|"
            << (engine.isShuffleEnabled() ? 1 : 0) << "|"
            << static_cast<int>(engine.repeatMode()) << "\n";

        dsa::DynamicArray<int> reg = engine.regularQueue().toArray();
        for (int i = 0; i < reg.size(); ++i) {
            out << "REG|" << reg[i] << "\n";
        }

        dsa::DynamicArray<dsa::PriorityQueue<int>::Item> prio = engine.priorityQueue().toSortedArray();
        for (int i = 0; i < prio.size(); ++i) {
            out << "PRIO|" << prio[i].value << "|" << prio[i].priority << "|" << prio[i].seq << "\n";
        }
    }

    return true;
}

bool Persistence::loadAll(SoundSpaceEngine& engine, const std::string& dataDir) {
    std::ifstream libIn((dataDir + "/library.txt").c_str());
    if (!libIn.is_open()) return false;

    engine.resetAll();

    // 1. Load Library
    std::string line;
    while (std::getline(libIn, line)) {
        if (line.empty() || line[0] == '#') continue;
        dsa::DynamicArray<std::string> parts = splitEscapedLine(line, '|');
        if (parts.size() < 6) continue;
        Song s;
        s.id = std::atoi(parts[0].c_str());
        s.title = parts[1];
        s.artist = parts[2];
        s.album = parts[3];
        s.genre = parts[4];
        s.durationSec = std::atoi(parts[5].c_str());
        s.audioFile = (parts.size() > 6) ? parts[6] : "";
        s.coverColor = (parts.size() > 7 && !parts[7].empty()) ? parts[7] : "#1db954";
        s.liked = (parts.size() > 8) ? (std::atoi(parts[8].c_str()) != 0) : false;
        s.playCount = (parts.size() > 9) ? std::atoi(parts[9].c_str()) : 0;
        s.streamUrl = (parts.size() > 10) ? parts[10] : "";
        s.artworkUrl = (parts.size() > 11) ? parts[11] : "";
        engine.restoreSongDirect(s);
    }

    // 2. Load Playlists
    std::ifstream plIn((dataDir + "/playlists.txt").c_str());
    if (plIn.is_open()) {
        while (std::getline(plIn, line)) {
            if (line.empty() || line[0] == '#') continue;
            dsa::DynamicArray<std::string> parts = splitEscapedLine(line, '|');
            if (parts.size() < 4) continue;
            int id = std::atoi(parts[0].c_str());
            Playlist pl(id, parts[1], parts[2], parts[3].empty() ? "#5038a0" : parts[3]);
            if (parts.size() > 4 && !parts[4].empty()) {
                std::istringstream iss(parts[4]);
                std::string token;
                while (std::getline(iss, token, ',')) {
                    if (!token.empty()) {
                        int songId = std::atoi(token.c_str());
                        if (engine.getSongById(songId) != nullptr) {
                            pl.addSong(songId);
                        }
                    }
                }
            }
            engine.restorePlaylistDirect(pl);
        }
    }

    // 3. Load Queue, Priority Queue & Playback State
    int savedCurrent = -1;
    int savedActivePl = -1;
    bool savedShuffle = false;
    RepeatMode savedRepeat = RepeatMode::OFF;

    std::ifstream qIn((dataDir + "/queue.txt").c_str());
    if (qIn.is_open()) {
        while (std::getline(qIn, line)) {
            if (line.empty() || line[0] == '#') continue;
            dsa::DynamicArray<std::string> parts = splitEscapedLine(line, '|');
            if (parts.empty()) continue;
            if (parts[0] == "STATE" && parts.size() >= 5) {
                savedCurrent = std::atoi(parts[1].c_str());
                savedActivePl = std::atoi(parts[2].c_str());
                savedShuffle = (std::atoi(parts[3].c_str()) != 0);
                int rMode = std::atoi(parts[4].c_str());
                if (rMode == 1) savedRepeat = RepeatMode::ALL;
                else if (rMode == 2) savedRepeat = RepeatMode::ONE;
                else savedRepeat = RepeatMode::OFF;
            } else if (parts[0] == "REG" && parts.size() >= 2) {
                engine.restoreRegularQueueItem(std::atoi(parts[1].c_str()));
            } else if (parts[0] == "PRIO" && parts.size() >= 4) {
                int songId = std::atoi(parts[1].c_str());
                int prio = std::atoi(parts[2].c_str());
                unsigned long long seq = std::strtoull(parts[3].c_str(), nullptr, 10);
                engine.restorePriorityQueueItem(songId, prio, seq);
            }
        }
    }

    engine.finalizeRestore(savedCurrent, savedActivePl, savedShuffle, savedRepeat);
    return true;
}

bool Persistence::generateSampleWav(const std::string& filePath, double baseFreqHz, int durationSec) {
    if (fileExists(filePath)) return true;

    const uint32_t sampleRate = 22050;
    const uint16_t numChannels = 1;
    const uint16_t bitsPerSample = 16;
    const uint32_t totalSamples = sampleRate * static_cast<uint32_t>(durationSec);
    const uint32_t dataSize = totalSamples * numChannels * (bitsPerSample / 8);

    std::ofstream out(filePath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;

    // Standard RIFF/WAVE PCM header
    out.write("RIFF", 4);
    writeLE32(out, 36 + dataSize);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    writeLE32(out, 16);
    writeLE16(out, 1); // PCM
    writeLE16(out, numChannels);
    writeLE32(out, sampleRate);
    writeLE32(out, sampleRate * numChannels * (bitsPerSample / 8));
    writeLE16(out, numChannels * (bitsPerSample / 8));
    writeLE16(out, bitsPerSample);
    out.write("data", 4);
    writeLE32(out, dataSize);

    // Pleasant warm ambient synth chord progression (4 chords cycling smoothly)
    const double ratios[4][3] = {
        {1.0, 1.25, 1.5},     // Major triad
        {0.89, 1.12, 1.33},   // Warm vi/IV color
        {1.12, 1.33, 1.68},   // Suspended lift
        {1.0, 1.20, 1.5}      // Soft minor resolve
    };
    const double pi2 = 6.283185307179586;

    for (uint32_t i = 0; i < totalSamples; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        int chordIdx = static_cast<int>(t / 3.5) % 4;
        double chordLocalT = std::fmod(t, 3.5);

        // Smooth amplitude envelope per chord + gentle LFO pulse
        double chordEnv = 1.0;
        if (chordLocalT < 0.25) chordEnv = chordLocalT / 0.25;
        else if (chordLocalT > 3.25) chordEnv = (3.5 - chordLocalT) / 0.25;

        double globalEnv = 1.0;
        if (t < 0.4) globalEnv = t / 0.4;
        else if (t > durationSec - 0.8) globalEnv = (durationSec - t) / 0.8;
        if (globalEnv < 0.0) globalEnv = 0.0;

        double pulse = 0.78 + 0.22 * std::sin(pi2 * 1.5 * t);
        double f0 = baseFreqHz * ratios[chordIdx][0];
        double f1 = baseFreqHz * ratios[chordIdx][1];
        double f2 = baseFreqHz * ratios[chordIdx][2];

        double sample = 0.42 * std::sin(pi2 * f0 * t)
                      + 0.30 * std::sin(pi2 * f1 * t)
                      + 0.22 * std::sin(pi2 * f2 * t)
                      + 0.06 * std::sin(pi2 * (f0 * 2.0) * t);

        double val = sample * chordEnv * globalEnv * pulse * 9500.0;
        int16_t pcm = static_cast<int16_t>(val);
        writeLE16(out, static_cast<uint16_t>(pcm));
    }
    return true;
}

} // namespace core

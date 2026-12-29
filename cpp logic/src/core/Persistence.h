#ifndef SOUNDSPACE_PERSISTENCE_H
#define SOUNDSPACE_PERSISTENCE_H

#include "SoundSpaceEngine.h"
#include <string>

namespace core {

class Persistence {
public:
    static bool ensureDataDirectories(const std::string& dataDir);
    static bool saveAll(const SoundSpaceEngine& engine, const std::string& dataDir);
    static bool loadAll(SoundSpaceEngine& engine, const std::string& dataDir);
    static bool hasSavedData(const std::string& dataDir);

    // Generates small clean procedural .wav files for immediate real-audio demo playback
    static bool generateSampleWav(const std::string& filePath, double baseFreqHz, int durationSec);

    static std::string escapeField(const std::string& value);
    static std::string unescapeField(const std::string& value);
    static dsa::DynamicArray<std::string> splitEscapedLine(const std::string& line, char delim = '|');
};

} // namespace core

#endif // SOUNDSPACE_PERSISTENCE_H

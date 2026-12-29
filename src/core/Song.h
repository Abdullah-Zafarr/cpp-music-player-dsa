#ifndef SOUNDSPACE_SONG_H
#define SOUNDSPACE_SONG_H

#include "../dsa/SearchingAlgorithms.h"
#include <string>

namespace core {

struct Song {
    int id;
    std::string title;
    std::string artist;
    std::string album;
    std::string genre;
    int durationSec;
    std::string audioFile;   // Filename inside data/audio/ (empty => check streamUrl or simulated)
    std::string streamUrl;   // External stream URL (YouTube Music / Audius full stream)
    std::string artworkUrl;  // External album cover art URL
    std::string coverColor;  // Hex color accent for album artwork gradient
    bool liked;
    int playCount;

    Song()
        : id(0), durationSec(180), coverColor("#1db954"), liked(false), playCount(0) {}

    Song(int songId,
         const std::string& t,
         const std::string& ar,
         const std::string& al,
         const std::string& g,
         int dur,
         const std::string& audio = "",
         const std::string& color = "#1db954",
         bool isLiked = false,
         int plays = 0,
         const std::string& stream = "",
         const std::string& artwork = "")
        : id(songId),
          title(t),
          artist(ar),
          album(al),
          genre(g),
          durationSec(dur),
          audioFile(audio),
          streamUrl(stream),
          artworkUrl(artwork),
          coverColor(color),
          liked(isLiked),
          playCount(plays) {}

    std::string fieldLower(const std::string& field) const {
        if (field == "artist") return dsa::toLowerCopy(artist);
        if (field == "album") return dsa::toLowerCopy(album);
        if (field == "genre") return dsa::toLowerCopy(genre);
        return dsa::toLowerCopy(title);
    }

    bool hasAudioFile() const {
        return !audioFile.empty() || !streamUrl.empty();
    }
};

struct SongFieldComparator {
    std::string field;
    bool ascending;

    SongFieldComparator(const std::string& f, bool asc = true)
        : field(f), ascending(asc) {}

    bool operator()(const Song& a, const Song& b) const {
        std::string ka = a.fieldLower(field);
        std::string kb = b.fieldLower(field);
        if (ka != kb) {
            return ascending ? (ka < kb) : (ka > kb);
        }
        std::string ta = dsa::toLowerCopy(a.title);
        std::string tb = dsa::toLowerCopy(b.title);
        if (ta != tb) {
            return ascending ? (ta < tb) : (ta > tb);
        }
        return ascending ? (a.id < b.id) : (a.id > b.id);
    }
};

} // namespace core

#endif // SOUNDSPACE_SONG_H

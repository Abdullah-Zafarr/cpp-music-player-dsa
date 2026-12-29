#include "SoundSpaceEngine.h"
#include "Persistence.h"
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace core {

namespace {

const char* kCoverPalette[] = {
    "#1db954", "#5038a0", "#e8115b", "#1e3264", "#dc148c",
    "#006450", "#8d67ab", "#b02897", "#d84000", "#477d95",
    "#0d73ec", "#ba5d07", "#27856a", "#af2896", "#e13300"
};
const int kPaletteCount = 15;

std::string pickColorForId(int id) {
    int idx = (id >= 0 ? id : -id) % kPaletteCount;
    return kCoverPalette[idx];
}

bool containsSubstringLower(const std::string& haystack, const std::string& needleLower) {
    if (needleLower.empty()) return true;
    std::string h = dsa::toLowerCopy(haystack);
    return h.find(needleLower) != std::string::npos;
}

} // namespace

SoundSpaceEngine::SoundSpaceEngine(const std::string& dataDir)
    : historyStack_(100),
      undoStack_(100),
      shufflePos_(-1),
      nextSongId_(1),
      nextPlaylistId_(1),
      currentSongId_(-1),
      activePlaylistId_(-1),
      isPlaying_(false),
      shuffleEnabled_(false),
      repeatMode_(RepeatMode::OFF),
      lastPlaybackSource_("library"),
      dataDir_(dataDir) {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
}

int SoundSpaceEngine::findSongIndexById(int songId) const {
    for (int i = 0; i < library_.size(); ++i) {
        if (library_[i].id == songId) return i;
    }
    return -1;
}

int SoundSpaceEngine::findPlaylistIndexById(int playlistId) const {
    for (int i = 0; i < playlists_.size(); ++i) {
        if (playlists_[i].id() == playlistId) return i;
    }
    return -1;
}

void SoundSpaceEngine::rebuildTitleIndex() {
    titleIndex_.clear();
    for (int i = 0; i < library_.size(); ++i) {
        titleIndex_.insert(library_[i].title, library_[i].id);
    }
}

void SoundSpaceEngine::rebuildRepeatRing() {
    repeatAllRing_.clear();
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1) {
            dsa::DynamicArray<int> ids = playlists_[pIdx].getTrackIds();
            for (int i = 0; i < ids.size(); ++i) {
                if (findSongIndexById(ids[i]) != -1) {
                    repeatAllRing_.append(ids[i]);
                }
            }
        }
    } else {
        for (int i = 0; i < library_.size(); ++i) {
            repeatAllRing_.append(library_[i].id);
        }
    }
    if (currentSongId_ > 0) {
        repeatAllRing_.setCursorByValue(currentSongId_);
    } else {
        repeatAllRing_.resetCursor();
    }
}

void SoundSpaceEngine::rebuildShuffleOrder(int anchorSongId) {
    shuffleOrder_.clear();
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1) {
            dsa::DynamicArray<int> ids = playlists_[pIdx].getTrackIds();
            for (int i = 0; i < ids.size(); ++i) {
                if (findSongIndexById(ids[i]) != -1) {
                    shuffleOrder_.pushBack(ids[i]);
                }
            }
        }
    } else {
        for (int i = 0; i < library_.size(); ++i) {
            shuffleOrder_.pushBack(library_[i].id);
        }
    }

    // Manual Fisher-Yates shuffle
    for (int i = shuffleOrder_.size() - 1; i > 0; --i) {
        int j = std::rand() % (i + 1);
        shuffleOrder_.swapElements(i, j);
    }

    // Place anchor song at position 0 if present so shuffle starts cleanly from current song
    shufflePos_ = -1;
    if (anchorSongId > 0) {
        for (int i = 0; i < shuffleOrder_.size(); ++i) {
            if (shuffleOrder_[i] == anchorSongId) {
                shuffleOrder_.swapElements(0, i);
                shufflePos_ = 0;
                break;
            }
        }
    }
}

int SoundSpaceEngine::resolveNextLinearSongId() const {
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1 && !playlists_[pIdx].empty()) {
            const Playlist& pl = playlists_[pIdx];
            int idx = pl.indexOf(currentSongId_);
            if (idx == -1) return pl.getSongAt(0);
            if (idx + 1 < pl.size()) return pl.getSongAt(idx + 1);
            return -1;
        }
    }
    if (library_.empty()) return -1;
    int idx = findSongIndexById(currentSongId_);
    if (idx == -1) return library_[0].id;
    if (idx + 1 < library_.size()) return library_[idx + 1].id;
    return -1;
}

void SoundSpaceEngine::recordCurrentInHistory() {
    if (currentSongId_ > 0 && findSongIndexById(currentSongId_) != -1) {
        historyStack_.push(currentSongId_);
    }
}

bool SoundSpaceEngine::loadFromDisk() {
    if (Persistence::hasSavedData(dataDir_)) {
        if (Persistence::loadAll(*this, dataDir_)) {
            return true;
        }
    }
    seedDefaultLibrary();
    saveToDisk();
    return true;
}

bool SoundSpaceEngine::saveToDisk() const {
    return Persistence::saveAll(*this, dataDir_);
}

void SoundSpaceEngine::seedDefaultLibrary() {
    resetAll();
    Persistence::ensureDataDirectories(dataDir_);

    // Generate 3 real local .wav demo tracks so real audio playback works immediately out of the box
    std::string audioDir = dataDir_ + "/audio/";
    Persistence::generateSampleWav(audioDir + "midnight_pulse.wav", 261.63, 14);
    Persistence::generateSampleWav(audioDir + "velvet_horizon.wav", 293.66, 14);
    Persistence::generateSampleWav(audioDir + "deep_focus_ambient.wav", 220.00, 14);

    Song s1  = addSong("Midnight Pulse (Real Audio)", "Lumen & Static", "After Hours Telemetry", "Electronic", 14, "midnight_pulse.wav", "#5038a0", "", "https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/7b/b8/d6/7bb8d640-dfdc-1473-3948-4060af9a3819/804297820828.jpg/300x300bb.jpg");
    Song s2  = addSong("Velvet Horizon (Real Audio)", "Sora Vance", "Nocturne Echoes", "Lo-Fi", 14, "velvet_horizon.wav", "#1e3264", "", "https://is1-ssl.mzstatic.com/image/thumb/Music126/v4/81/92/29/81922931-16a5-01ef-4d44-5e6846f77ca7/509.jpg/300x300bb.jpg");
    Song s3  = addSong("Deep Focus Ambient (Real Audio)", "Kairo Synthesis", "Code & Flow", "Classical", 14, "deep_focus_ambient.wav", "#006450", "", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/ef/1d/a5/ef1da57b-d7f9-fc43-c605-1ee2370d65bc/055120211263.png/300x300bb.jpg");
    Song s4  = addSong("Starboy (feat. Daft Punk)", "The Weeknd", "Starboy", "Pop", 230, "", "#e8115b", "yt:3_g2un5M350", "https://is1-ssl.mzstatic.com/image/thumb/Music115/v4/b5/92/bb/b592bb72-52e3-e756-9b26-9f56d08f47ab/16UMGIM67864.rgb.jpg/300x300bb.jpg");
    Song s5  = addSong("Midnight City", "M83", "Hurry up, We're Dreaming", "Electronic", 244, "", "#8d67ab", "yt:K8v_DaCcORQ", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/73/c6/ed/73c6edb3-924c-27f0-28f8-1470906d6780/cover.jpg/300x300bb.jpg");
    Song s6  = addSong("Nightcall", "Kavinsky", "Nightcall", "Electronic", 258, "", "#dc148c", "yt:LfgNorryffc", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/c1/2d/fe/c12dfe8f-cdf6-e179-d69a-8ec35f760266/00602537248681.rgb.jpg/300x300bb.jpg");
    Song s7  = addSong("Snowfall", "Oneheart & reidenshi", "Snowfall - Single", "Lo-Fi", 124, "", "#477d95", "yt:OtLcqr3RQJY", "https://is1-ssl.mzstatic.com/image/thumb/Music116/v4/c3/3d/f1/c33df11e-1244-3f80-672c-9b7f88010f17/1963620475841_cover.jpg/300x300bb.jpg");
    Song s8  = addSong("Do I Wanna Know?", "Arctic Monkeys", "AM", "Rock", 272, "", "#d84000", "yt:pqrUQrAcfo4", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/69/9c/b5/699cb5d6-115c-ff73-9d26-e57ea4350d72/887828031795.png/300x300bb.jpg");
    Song s9  = addSong("HUMBLE.", "Kendrick Lamar", "DAMN.", "Hip-Hop", 177, "", "#ba5d07", "yt:H4RELGc9su8", "https://is1-ssl.mzstatic.com/image/thumb/Music112/v4/ab/16/ef/ab16efe9-e7f1-66ec-021c-5592a23f0f9e/17UMGIM88793.rgb.jpg/300x300bb.jpg");
    Song s10 = addSong("Take Five", "Dave Brubeck", "Dave Brubeck's Greatest Hits", "Jazz", 324, "", "#0d73ec", "yt:ryA6eHZNnXY", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/c3/32/c0/c332c05b-d589-c64f-7ba4-c3633fe75e3f/mzi.uusqmfyq.jpg/300x300bb.jpg");
    Song s11 = addSong("Apocalypse", "Cigarettes After Sex", "Cigarettes After Sex", "Indie", 290, "", "#27856a", "yt:DdI598gKkKw", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/b3/5e/0f/b35e0fbe-2370-fc48-0f0c-977525e93bf2/720841214601_Cover.jpg/300x300bb.jpg");
    Song s12 = addSong("Experience", "Ludovico Einaudi", "In a Time Lapse", "Classical", 315, "", "#6b4c9a", "yt:2MHsDNV9lgY", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/13/fd/7b/13fd7bfd-125a-4493-dc85-96aef9c25562/12UMGIM65023.rgb.jpg/300x300bb.jpg");
    Song s13 = addSong("Instant Crush", "Daft Punk & Julian Casablancas", "Random Access Memories", "Electronic", 338, "", "#1db954", "yt:khnokW3Mw24", "https://is1-ssl.mzstatic.com/image/thumb/Music115/v4/e8/43/5f/e8435ffa-b6b9-b171-40ab-4ff3959ab661/886443919266.jpg/300x300bb.jpg");
    Song s14 = addSong("Sweater Weather", "The Neighbourhood", "I Love You.", "Indie", 240, "", "#b02897", "yt:cULQhvuq1Zc", "https://is1-ssl.mzstatic.com/image/thumb/Music126/v4/28/71/00/287100fb-5c31-0195-5343-e6b3625886d0/886443969834.jpg/300x300bb.jpg");
    Song s15 = addSong("SICKO MODE", "Travis Scott", "ASTROWORLD", "Hip-Hop", 313, "", "#e13300", "yt:NQbkGDoD7B0", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/e7/49/8f/e7498f65-df8f-bead-d6e3-2a8d4d642a79/886447235317.jpg/300x300bb.jpg");
    Song s16 = addSong("Bohemian Rhapsody", "Queen", "A Night At The Opera", "Rock", 354, "", "#9e1c34", "yt:BSTsnWoslP4", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/8b/0a/ea/8b0aea60-6f4a-195b-5958-cdf459c2333b/602527644271.jpg/300x300bb.jpg");
    Song s17 = addSong("Cornfield Chase", "Hans Zimmer", "Interstellar (Original Motion Picture Soundtrack)", "Classical", 127, "", "#2d46b9", "yt:7GlsxNI4LVI", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/f4/5b/73/f45b735a-8d7a-9713-b217-0f8e1593c28b/794043201943.jpg/300x300bb.jpg");
    Song s18 = addSong("So What", "Miles Davis", "Kind of Blue", "Jazz", 548, "", "#148a08", "yt:9rD3zdscDRQ", "https://is1-ssl.mzstatic.com/image/thumb/Music/7f/9f/d6/mzi.vtnaewef.jpg/300x300bb.jpg");

    // Mark a few liked tracks
    toggleLikeSong(s1.id);
    toggleLikeSong(s2.id);
    toggleLikeSong(s4.id);
    toggleLikeSong(s7.id);
    toggleLikeSong(s10.id);

    // Create 4 starter playlists backed by DoublyLinkedList
    Playlist p1 = createPlaylist("Midnight Drive", "Synth-heavy late night cruisers and neon beats.", "#5038a0");
    addSongToPlaylist(p1.id(), s1.id, -1, false);
    addSongToPlaylist(p1.id(), s4.id, -1, false);
    addSongToPlaylist(p1.id(), s5.id, -1, false);
    addSongToPlaylist(p1.id(), s6.id, -1, false);
    addSongToPlaylist(p1.id(), s13.id, -1, false);

    Playlist p2 = createPlaylist("Deep Focus Coding", "Calm lo-fi, ambient chords, and classical flow for DSA sessions.", "#006450");
    addSongToPlaylist(p2.id(), s2.id, -1, false);
    addSongToPlaylist(p2.id(), s3.id, -1, false);
    addSongToPlaylist(p2.id(), s7.id, -1, false);
    addSongToPlaylist(p2.id(), s12.id, -1, false);
    addSongToPlaylist(p2.id(), s17.id, -1, false);

    Playlist p3 = createPlaylist("Top Hits 2026", "High-energy essentials across pop, hip-hop, and rock.", "#e8115b");
    addSongToPlaylist(p3.id(), s4.id, -1, false);
    addSongToPlaylist(p3.id(), s8.id, -1, false);
    addSongToPlaylist(p3.id(), s9.id, -1, false);
    addSongToPlaylist(p3.id(), s15.id, -1, false);
    addSongToPlaylist(p3.id(), s16.id, -1, false);

    Playlist p4 = createPlaylist("Late Night Jazz & Indie", "Warm acoustic textures and smoky blue notes.", "#1e3264");
    addSongToPlaylist(p4.id(), s10.id, -1, false);
    addSongToPlaylist(p4.id(), s11.id, -1, false);
    addSongToPlaylist(p4.id(), s14.id, -1, false);
    addSongToPlaylist(p4.id(), s18.id, -1, false);

    // Seed initial queue and priority queue for immediate visual richness
    enqueuePriority(s2.id, 5, false);
    enqueueRegular(s4.id, false);
    enqueueRegular(s7.id, false);

    // Set initial ready track (paused)
    currentSongId_ = s1.id;
    activePlaylistId_ = -1;
    isPlaying_ = false;
    repeatMode_ = RepeatMode::ALL;
    rebuildRepeatRing();
}

Song SoundSpaceEngine::addSong(const std::string& title,
                               const std::string& artist,
                               const std::string& album,
                               const std::string& genre,
                               int durationSec,
                               const std::string& audioFile,
                               const std::string& coverColor,
                               const std::string& streamUrl,
                               const std::string& artworkUrl) {
    int id = nextSongId_++;
    int safeDur = (durationSec > 0) ? durationSec : 180;
    std::string color = coverColor.empty() ? pickColorForId(id) : coverColor;

    Song song(id, title, artist, album, genre, safeDur, audioFile, color, false, 0, streamUrl, artworkUrl);
    library_.pushBack(song);
    titleIndex_.insert(song.title, song.id);
    if (activePlaylistId_ == -1) {
        rebuildRepeatRing();
    }
    return song;
}

bool SoundSpaceEngine::updateSong(int songId,
                                  const std::string& title,
                                  const std::string& artist,
                                  const std::string& album,
                                  const std::string& genre,
                                  int durationSec,
                                  const std::string& audioFile) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;

    std::string oldTitle = library_[idx].title;
    library_[idx].title = title;
    library_[idx].artist = artist;
    library_[idx].album = album;
    library_[idx].genre = genre;
    if (durationSec > 0) library_[idx].durationSec = durationSec;
    if (!audioFile.empty()) library_[idx].audioFile = audioFile;

    if (oldTitle != title) {
        titleIndex_.remove(oldTitle, songId);
        titleIndex_.insert(title, songId);
    }
    return true;
}

bool SoundSpaceEngine::upgradeSongStream(int songId,
                                         const std::string& streamUrl,
                                         const std::string& artworkUrl,
                                         int durationSec) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;
    if (!streamUrl.empty()) library_[idx].streamUrl = streamUrl;
    if (!artworkUrl.empty()) library_[idx].artworkUrl = artworkUrl;
    if (durationSec > 0) library_[idx].durationSec = durationSec;
    return true;
}

bool SoundSpaceEngine::removeSong(int songId) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;

    std::string oldTitle = library_[idx].title;
    library_.removeAt(idx);
    titleIndex_.remove(oldTitle, songId);

    for (int i = 0; i < playlists_.size(); ++i) {
        playlists_[i].removeAllOccurrences(songId);
    }
    regularQueue_.removeAll(songId);
    priorityQueue_.removeAllByValue(songId);
    historyStack_.removeAll(songId);

    if (currentSongId_ == songId) {
        currentSongId_ = library_.empty() ? -1 : library_[0].id;
        isPlaying_ = false;
    }
    rebuildRepeatRing();
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    }
    return true;
}

bool SoundSpaceEngine::toggleLikeSong(int songId) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;
    library_[idx].liked = !library_[idx].liked;
    return true;
}

const Song* SoundSpaceEngine::getSongById(int songId) const {
    int idx = findSongIndexById(songId);
    if (idx == -1) return nullptr;
    return &library_[idx];
}

LibrarySortResult SoundSpaceEngine::sortLibrary(const std::string& field,
                                                const std::string& algorithm,
                                                bool ascending,
                                                bool persistOrder) {
    LibrarySortResult res;
    res.field = field;
    res.ascending = ascending;

    if (algorithm == "bst" && field == "title") {
        double startUs = dsa::getHighResTimeUs();
        dsa::DynamicArray<int> orderedIds = titleIndex_.inOrderTraversal();
        dsa::DynamicArray<Song> orderedSongs(orderedIds.size());
        if (ascending) {
            for (int i = 0; i < orderedIds.size(); ++i) {
                const Song* s = getSongById(orderedIds[i]);
                if (s) orderedSongs.pushBack(*s);
            }
        } else {
            for (int i = orderedIds.size() - 1; i >= 0; --i) {
                const Song* s = getSongById(orderedIds[i]);
                if (s) orderedSongs.pushBack(*s);
            }
        }
        res.stats.algorithm = "BST In-Order Traversal";
        res.stats.elapsedUs = dsa::getHighResTimeUs() - startUs;
        res.stats.comparisons = orderedIds.size();
        res.stats.writes = orderedIds.size();
        res.stats.itemCount = orderedSongs.size();
        res.songs = orderedSongs;
        if (persistOrder) {
            library_ = orderedSongs;
            if (activePlaylistId_ == -1) rebuildRepeatRing();
        }
        return res;
    }

    dsa::DynamicArray<Song> copy = library_;
    SongFieldComparator comp(field, ascending);

    if (algorithm == "insertion") {
        res.stats = dsa::insertionSort(copy, comp);
    } else if (algorithm == "bubble") {
        res.stats = dsa::bubbleSort(copy, comp);
    } else {
        res.stats = dsa::mergeSort(copy, comp);
    }
    res.songs = copy;

    if (persistOrder) {
        library_ = copy;
        if (activePlaylistId_ == -1) rebuildRepeatRing();
    }
    return res;
}

LibrarySearchResult SoundSpaceEngine::searchLibrary(const std::string& query,
                                                    const std::string& field,
                                                    const std::string& mode) const {
    LibrarySearchResult res;
    res.field = field;
    res.totalScanned = library_.size();

    if (query.empty()) {
        res.algorithm = (mode == "bst") ? "BST In-Order" : (mode == "binary" ? "Binary Search" : "Linear Search");
        res.songs = library_;
        return res;
    }

    if (mode == "bst") {
        res.algorithm = "BST Title Index";
        res.field = "title";
        double startUs = dsa::getHighResTimeUs();
        long long comps = 0;
        dsa::DynamicArray<int> matchedIds = titleIndex_.searchExact(query, comps);
        res.elapsedUs = dsa::getHighResTimeUs() - startUs;
        res.comparisons = comps;
        for (int i = 0; i < matchedIds.size(); ++i) {
            const Song* s = getSongById(matchedIds[i]);
            if (s) res.songs.pushBack(*s);
        }
        return res;
    }

    if (mode == "binary") {
        std::string targetField = (field == "all" || field.empty()) ? "title" : field;
        res.field = targetField;
        // Sort a working copy first via Merge Sort so Binary Search precondition holds
        dsa::DynamicArray<Song> sortedCopy = library_;
        dsa::mergeSort(sortedCopy, SongFieldComparator(targetField, true));

        dsa::SearchStats stats = dsa::binarySearchExact(sortedCopy, query, [&](const Song& s) {
            return s.fieldLower(targetField);
        });
        res.algorithm = stats.algorithm;
        res.elapsedUs = stats.elapsedUs;
        res.comparisons = stats.comparisons;
        for (int i = 0; i < stats.matchedIndices.size(); ++i) {
            res.songs.pushBack(sortedCopy[stats.matchedIndices[i]]);
        }
        return res;
    }

    // Default: Linear Search for partial-text substring queries across fields
    std::string needleLower = dsa::toLowerCopy(query);
    dsa::SearchStats stats = dsa::linearSearchPartial(library_, [&](const Song& s) {
        if (field == "title")  return containsSubstringLower(s.title, needleLower);
        if (field == "artist") return containsSubstringLower(s.artist, needleLower);
        if (field == "album")  return containsSubstringLower(s.album, needleLower);
        if (field == "genre")  return containsSubstringLower(s.genre, needleLower);
        return containsSubstringLower(s.title, needleLower) ||
               containsSubstringLower(s.artist, needleLower) ||
               containsSubstringLower(s.album, needleLower) ||
               containsSubstringLower(s.genre, needleLower);
    });
    res.algorithm = stats.algorithm;
    res.elapsedUs = stats.elapsedUs;
    res.comparisons = stats.comparisons;
    for (int i = 0; i < stats.matchedIndices.size(); ++i) {
        res.songs.pushBack(library_[stats.matchedIndices[i]]);
    }
    return res;
}

Playlist SoundSpaceEngine::createPlaylist(const std::string& name,
                                          const std::string& description,
                                          const std::string& accentColor) {
    int id = nextPlaylistId_++;
    std::string color = accentColor.empty() ? pickColorForId(id + 3) : accentColor;
    Playlist pl(id, name, description, color);
    playlists_.pushBack(pl);
    return pl;
}

bool SoundSpaceEngine::deletePlaylist(int playlistId) {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return false;
    playlists_.removeAt(idx);
    if (activePlaylistId_ == playlistId) {
        activePlaylistId_ = -1;
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::renamePlaylist(int playlistId, const std::string& name, const std::string& description) {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return false;
    playlists_[idx].setName(name);
    playlists_[idx].setDescription(description);
    return true;
}

bool SoundSpaceEngine::addSongToPlaylist(int playlistId, int songId, int insertIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    int sIdx = findSongIndexById(songId);
    if (pIdx == -1 || sIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    int targetIdx = (insertIndex < 0 || insertIndex > pl.size()) ? pl.size() : insertIndex;
    pl.insertSongAt(targetIdx, songId);

    if (recordUndo) {
        EditAction action;
        action.type = EditActionType::PLAYLIST_ADD_SONG;
        action.playlistId = playlistId;
        action.songId = songId;
        action.indexA = targetIdx;
        action.label = "Added \"" + library_[sIdx].title + "\" to " + pl.name();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::removeSongFromPlaylist(int playlistId, int trackIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    if (trackIndex < 0 || trackIndex >= pl.size()) return false;

    int removedSongId = pl.removeSongAt(trackIndex);
    if (recordUndo) {
        const Song* s = getSongById(removedSongId);
        EditAction action;
        action.type = EditActionType::PLAYLIST_REMOVE_SONG;
        action.playlistId = playlistId;
        action.songId = removedSongId;
        action.indexA = trackIndex;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from " + pl.name();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::reorderPlaylistSong(int playlistId, int fromIndex, int toIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    if (!pl.reorderSong(fromIndex, toIndex)) return false;

    if (recordUndo && fromIndex != toIndex) {
        EditAction action;
        action.type = EditActionType::PLAYLIST_REORDER_SONG;
        action.playlistId = playlistId;
        action.indexA = fromIndex;
        action.indexB = toIndex;
        std::ostringstream oss;
        oss << "Reordered " << pl.name() << " (#" << (fromIndex + 1) << " -> #" << (toIndex + 1) << ")";
        action.label = oss.str();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

const Playlist* SoundSpaceEngine::getPlaylistById(int playlistId) const {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return nullptr;
    return &playlists_[idx];
}

bool SoundSpaceEngine::enqueueRegular(int songId, bool recordUndo) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    int pos = regularQueue_.size();
    regularQueue_.enqueue(songId);

    if (recordUndo) {
        EditAction action;
        action.type = EditActionType::QUEUE_ENQUEUE;
        action.songId = songId;
        action.indexA = pos;
        action.label = "Queued \"" + library_[sIdx].title + "\"";
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::removeRegularQueueAt(int index, bool recordUndo) {
    if (index < 0 || index >= regularQueue_.size()) return false;
    int removedId = regularQueue_.removeAt(index);

    if (recordUndo) {
        const Song* s = getSongById(removedId);
        EditAction action;
        action.type = EditActionType::QUEUE_REMOVE;
        action.songId = removedId;
        action.indexA = index;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from Queue";
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::reorderRegularQueue(int fromIndex, int toIndex, bool recordUndo) {
    if (!regularQueue_.reorder(fromIndex, toIndex)) return false;

    if (recordUndo && fromIndex != toIndex) {
        EditAction action;
        action.type = EditActionType::QUEUE_REORDER;
        action.indexA = fromIndex;
        action.indexB = toIndex;
        std::ostringstream oss;
        oss << "Reordered Queue (#" << (fromIndex + 1) << " -> #" << (toIndex + 1) << ")";
        action.label = oss.str();
        undoStack_.push(action);
    }
    return true;
}

void SoundSpaceEngine::clearRegularQueue() {
    regularQueue_.clear();
}

bool SoundSpaceEngine::enqueuePriority(int songId, int priority, bool recordUndo) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    int clampedP = priority;
    if (clampedP < 1) clampedP = 1;
    if (clampedP > 5) clampedP = 5;

    priorityQueue_.push(songId, clampedP);

    if (recordUndo) {
        // Locate newly inserted item's max sequence number
        dsa::DynamicArray<dsa::PriorityQueue<int>::Item> heapItems = priorityQueue_.toHeapArray();
        unsigned long long maxSeq = 0;
        for (int i = 0; i < heapItems.size(); ++i) {
            if (heapItems[i].seq > maxSeq) maxSeq = heapItems[i].seq;
        }
        EditAction action;
        action.type = EditActionType::PRIORITY_ENQUEUE;
        action.songId = songId;
        action.priority = clampedP;
        action.seq = maxSeq;
        std::ostringstream oss;
        oss << "Priority P" << clampedP << " \"" << library_[sIdx].title << "\"";
        action.label = oss.str();
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::removePriorityAtHeapIndex(int heapIndex, bool recordUndo) {
    if (heapIndex < 0 || heapIndex >= priorityQueue_.size()) return false;
    dsa::PriorityQueue<int>::Item removed = priorityQueue_.removeAtHeapIndex(heapIndex);

    if (recordUndo) {
        const Song* s = getSongById(removed.value);
        EditAction action;
        action.type = EditActionType::PRIORITY_REMOVE;
        action.songId = removed.value;
        action.priority = removed.priority;
        action.seq = removed.seq;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from Priority Heap";
        undoStack_.push(action);
    }
    return true;
}

void SoundSpaceEngine::clearPriorityQueue() {
    priorityQueue_.clear();
}

bool SoundSpaceEngine::undoLastEdit(std::string& undoneDescription) {
    if (undoStack_.empty()) {
        undoneDescription = "Nothing to undo";
        return false;
    }

    EditAction action = undoStack_.pop();
    undoneDescription = action.label;

    switch (action.type) {
        case EditActionType::PLAYLIST_ADD_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1 && action.indexA >= 0 && action.indexA < playlists_[pIdx].size()) {
                playlists_[pIdx].removeSongAt(action.indexA);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::PLAYLIST_REMOVE_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1 && findSongIndexById(action.songId) != -1) {
                int idx = action.indexA;
                if (idx < 0) idx = 0;
                if (idx > playlists_[pIdx].size()) idx = playlists_[pIdx].size();
                playlists_[pIdx].insertSongAt(idx, action.songId);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::PLAYLIST_REORDER_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1) {
                playlists_[pIdx].reorderSong(action.indexB, action.indexA);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::QUEUE_ENQUEUE: {
            if (action.indexA >= 0 && action.indexA < regularQueue_.size()) {
                regularQueue_.removeAt(action.indexA);
            } else if (!regularQueue_.empty()) {
                regularQueue_.removeAt(regularQueue_.size() - 1);
            }
            return true;
        }
        case EditActionType::QUEUE_REMOVE: {
            if (findSongIndexById(action.songId) != -1) {
                int idx = action.indexA;
                if (idx < 0) idx = 0;
                if (idx > regularQueue_.size()) idx = regularQueue_.size();
                regularQueue_.insertAt(idx, action.songId);
            }
            return true;
        }
        case EditActionType::QUEUE_REORDER: {
            regularQueue_.reorder(action.indexB, action.indexA);
            return true;
        }
        case EditActionType::PRIORITY_ENQUEUE: {
            priorityQueue_.removeBySeq(action.seq);
            return true;
        }
        case EditActionType::PRIORITY_REMOVE: {
            if (findSongIndexById(action.songId) != -1) {
                priorityQueue_.pushWithSeq(action.songId, action.priority, action.seq);
            }
            return true;
        }
    }
    return false;
}

bool SoundSpaceEngine::playSong(int songId, int playlistContextId) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    if (currentSongId_ > 0 && currentSongId_ != songId) {
        recordCurrentInHistory();
    }

    bool contextChanged = (playlistContextId != -2 && playlistContextId != activePlaylistId_);
    if (playlistContextId != -2) {
        activePlaylistId_ = playlistContextId;
    }

    currentSongId_ = songId;
    isPlaying_ = true;
    library_[sIdx].playCount++;
    lastPlaybackSource_ = (activePlaylistId_ > 0) ? "playlist_dll" : "library";

    if (contextChanged || repeatAllRing_.empty()) {
        rebuildRepeatRing();
    } else {
        repeatAllRing_.setCursorByValue(currentSongId_);
    }

    if (shuffleEnabled_) {
        if (contextChanged || shuffleOrder_.empty()) {
            rebuildShuffleOrder(currentSongId_);
        } else {
            for (int i = 0; i < shuffleOrder_.size(); ++i) {
                if (shuffleOrder_[i] == currentSongId_) {
                    shufflePos_ = i;
                    break;
                }
            }
        }
    }
    return true;
}

bool SoundSpaceEngine::playPlaylist(int playlistId, int startIndex) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1 || playlists_[pIdx].empty()) return false;

    int safeIdx = startIndex;
    if (safeIdx < 0 || safeIdx >= playlists_[pIdx].size()) safeIdx = 0;

    int songId = playlists_[pIdx].getSongAt(safeIdx);
    return playSong(songId, playlistId);
}

void SoundSpaceEngine::togglePlayPause() {
    if (currentSongId_ <= 0) {
        if (!library_.empty()) {
            playSong(library_[0].id, -1);
        }
        return;
    }
    isPlaying_ = !isPlaying_;
}

void SoundSpaceEngine::setPlaying(bool playing) {
    if (playing && currentSongId_ <= 0 && !library_.empty()) {
        playSong(library_[0].id, -1);
        return;
    }
    isPlaying_ = playing;
}

bool SoundSpaceEngine::nextTrack(bool autoEnded) {
    if (library_.empty()) return false;

    // 1. Repeat One on automatic track end
    if (autoEnded && repeatMode_ == RepeatMode::ONE && currentSongId_ > 0) {
        int sIdx = findSongIndexById(currentSongId_);
        if (sIdx != -1) {
            library_[sIdx].playCount++;
            isPlaying_ = true;
            lastPlaybackSource_ = "repeat_one";
            return true;
        }
    }

    // 2. Priority Queue (Max-Heap) always takes precedence over regular queue
    while (!priorityQueue_.empty()) {
        dsa::PriorityQueue<int>::Item item = priorityQueue_.pop();
        int sIdx = findSongIndexById(item.value);
        if (sIdx != -1) {
            recordCurrentInHistory();
            currentSongId_ = item.value;
            isPlaying_ = true;
            library_[sIdx].playCount++;
            lastPlaybackSource_ = "priority_queue";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 3. Regular FIFO Queue
    while (!regularQueue_.empty()) {
        int nextId = regularQueue_.dequeue();
        int sIdx = findSongIndexById(nextId);
        if (sIdx != -1) {
            recordCurrentInHistory();
            currentSongId_ = nextId;
            isPlaying_ = true;
            library_[sIdx].playCount++;
            lastPlaybackSource_ = "regular_queue";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 4. Shuffle Mode
    if (shuffleEnabled_) {
        if (shuffleOrder_.empty()) {
            rebuildShuffleOrder(currentSongId_);
        }
        if (!shuffleOrder_.empty()) {
            if (shufflePos_ + 1 < shuffleOrder_.size()) {
                recordCurrentInHistory();
                ++shufflePos_;
                currentSongId_ = shuffleOrder_[shufflePos_];
                int sIdx = findSongIndexById(currentSongId_);
                if (sIdx != -1) library_[sIdx].playCount++;
                isPlaying_ = true;
                lastPlaybackSource_ = "shuffle";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            } else if (repeatMode_ == RepeatMode::ALL) {
                recordCurrentInHistory();
                rebuildShuffleOrder(-1);
                shufflePos_ = 0;
                currentSongId_ = shuffleOrder_[0];
                int sIdx = findSongIndexById(currentSongId_);
                if (sIdx != -1) library_[sIdx].playCount++;
                isPlaying_ = true;
                lastPlaybackSource_ = "circular_repeat";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            } else {
                isPlaying_ = false;
                return false;
            }
        }
    }

    // 5. Repeat-All via Circular Linked List (last song seamlessly links back to first)
    if (repeatMode_ == RepeatMode::ALL) {
        if (repeatAllRing_.empty()) rebuildRepeatRing();
        if (!repeatAllRing_.empty()) {
            recordCurrentInHistory();
            if (currentSongId_ > 0) {
                repeatAllRing_.setCursorByValue(currentSongId_);
            }
            int nextId = repeatAllRing_.advance();
            currentSongId_ = nextId;
            int sIdx = findSongIndexById(currentSongId_);
            if (sIdx != -1) library_[sIdx].playCount++;
            isPlaying_ = true;
            lastPlaybackSource_ = "circular_repeat";
            return true;
        }
    }

    // 6. Standard sequential next in active Doubly Linked List playlist or Library
    int nextId = resolveNextLinearSongId();
    if (nextId > 0) {
        recordCurrentInHistory();
        currentSongId_ = nextId;
        int sIdx = findSongIndexById(currentSongId_);
        if (sIdx != -1) library_[sIdx].playCount++;
        isPlaying_ = true;
        lastPlaybackSource_ = (activePlaylistId_ > 0) ? "playlist_dll" : "library";
        repeatAllRing_.setCursorByValue(currentSongId_);
        return true;
    }

    isPlaying_ = false;
    return false;
}

bool SoundSpaceEngine::previousTrack() {
    // 1. Pop from Playback History Stack
    while (!historyStack_.empty()) {
        int prevId = historyStack_.pop();
        int sIdx = findSongIndexById(prevId);
        if (sIdx != -1) {
            currentSongId_ = prevId;
            isPlaying_ = true;
            lastPlaybackSource_ = "history_stack";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 2. Fallback: previous node in active Doubly Linked List playlist or library
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1 && !playlists_[pIdx].empty()) {
            int idx = playlists_[pIdx].indexOf(currentSongId_);
            if (idx > 0) {
                currentSongId_ = playlists_[pIdx].getSongAt(idx - 1);
                isPlaying_ = true;
                lastPlaybackSource_ = "playlist_dll";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            }
        }
    } else if (!library_.empty()) {
        int idx = findSongIndexById(currentSongId_);
        if (idx > 0) {
            currentSongId_ = library_[idx - 1].id;
            isPlaying_ = true;
            lastPlaybackSource_ = "library";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }
    return false;
}

void SoundSpaceEngine::toggleShuffle() {
    setShuffle(!shuffleEnabled_);
}

void SoundSpaceEngine::setShuffle(bool enabled) {
    shuffleEnabled_ = enabled;
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    } else {
        shuffleOrder_.clear();
        shufflePos_ = -1;
    }
}

void SoundSpaceEngine::cycleRepeatMode() {
    if (repeatMode_ == RepeatMode::OFF) {
        setRepeatMode(RepeatMode::ALL);
    } else if (repeatMode_ == RepeatMode::ALL) {
        setRepeatMode(RepeatMode::ONE);
    } else {
        setRepeatMode(RepeatMode::OFF);
    }
}

void SoundSpaceEngine::setRepeatMode(RepeatMode mode) {
    repeatMode_ = mode;
    if (repeatMode_ == RepeatMode::ALL) {
        rebuildRepeatRing();
    }
}

std::string SoundSpaceEngine::repeatModeString() const {
    switch (repeatMode_) {
        case RepeatMode::OFF: return "off";
        case RepeatMode::ALL: return "all";
        case RepeatMode::ONE: return "one";
    }
    return "off";
}

void SoundSpaceEngine::resetAll() {
    library_.clear();
    titleIndex_.clear();
    playlists_.clear();
    repeatAllRing_.clear();
    regularQueue_.clear();
    priorityQueue_.clear();
    historyStack_.clear();
    undoStack_.clear();
    shuffleOrder_.clear();
    shufflePos_ = -1;
    nextSongId_ = 1;
    nextPlaylistId_ = 1;
    currentSongId_ = -1;
    activePlaylistId_ = -1;
    isPlaying_ = false;
    shuffleEnabled_ = false;
    repeatMode_ = RepeatMode::OFF;
    lastPlaybackSource_ = "library";
}

void SoundSpaceEngine::restoreSongDirect(const Song& song) {
    library_.pushBack(song);
    titleIndex_.insert(song.title, song.id);
    if (song.id >= nextSongId_) {
        nextSongId_ = song.id + 1;
    }
}

void SoundSpaceEngine::restorePlaylistDirect(const Playlist& playlist) {
    playlists_.pushBack(playlist);
    if (playlist.id() >= nextPlaylistId_) {
        nextPlaylistId_ = playlist.id() + 1;
    }
}

void SoundSpaceEngine::restoreRegularQueueItem(int songId) {
    if (findSongIndexById(songId) != -1) {
        regularQueue_.enqueue(songId);
    }
}

void SoundSpaceEngine::restorePriorityQueueItem(int songId, int priority, unsigned long long seq) {
    if (findSongIndexById(songId) != -1) {
        priorityQueue_.pushWithSeq(songId, priority, seq);
    }
}

void SoundSpaceEngine::finalizeRestore(int currentSongId, int activePlaylistId, bool shuffle, RepeatMode repeat) {
    currentSongId_ = (findSongIndexById(currentSongId) != -1)
                         ? currentSongId
                         : (library_.empty() ? -1 : library_[0].id);
    activePlaylistId_ = (findPlaylistIndexById(activePlaylistId) != -1) ? activePlaylistId : -1;
    shuffleEnabled_ = shuffle;
    repeatMode_ = repeat;
    isPlaying_ = false;
    rebuildRepeatRing();
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    }
}

} // namespace core

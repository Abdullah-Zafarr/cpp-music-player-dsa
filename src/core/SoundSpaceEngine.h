#ifndef SOUNDSPACE_ENGINE_H
#define SOUNDSPACE_ENGINE_H

#include "../dsa/BinarySearchTree.h"
#include "../dsa/CircularLinkedList.h"
#include "../dsa/DoublyLinkedList.h"
#include "../dsa/DynamicArray.h"
#include "../dsa/PriorityQueue.h"
#include "../dsa/Queue.h"
#include "../dsa/SearchingAlgorithms.h"
#include "../dsa/SortingAlgorithms.h"
#include "../dsa/Stack.h"
#include "EditAction.h"
#include "Playlist.h"
#include "Song.h"
#include <string>

namespace core {

enum class RepeatMode {
    OFF = 0,
    ALL = 1,
    ONE = 2
};

struct LibrarySearchResult {
    dsa::DynamicArray<Song> songs;
    std::string algorithm;
    std::string field;
    double elapsedUs;
    long long comparisons;
    int totalScanned;

    LibrarySearchResult() : elapsedUs(0.0), comparisons(0), totalScanned(0) {}
};

struct LibrarySortResult {
    dsa::DynamicArray<Song> songs;
    dsa::SortStats stats;
    std::string field;
    bool ascending;

    LibrarySortResult() : ascending(true) {}
};

class SoundSpaceEngine {
private:
    dsa::DynamicArray<Song> library_;
    dsa::BinarySearchTree titleIndex_;
    dsa::DynamicArray<Playlist> playlists_;

    // Playback and Queue Data Structures
    dsa::CircularLinkedList<int> repeatAllRing_;
    dsa::Queue<int> regularQueue_;
    dsa::PriorityQueue<int> priorityQueue_;
    dsa::Stack<int> historyStack_;
    dsa::Stack<EditAction> undoStack_;

    // Shuffle state (Fisher-Yates over active source)
    dsa::DynamicArray<int> shuffleOrder_;
    int shufflePos_;

    int nextSongId_;
    int nextPlaylistId_;

    int currentSongId_;
    int activePlaylistId_; // -1 = full library
    bool isPlaying_;
    bool shuffleEnabled_;
    RepeatMode repeatMode_;
    std::string lastPlaybackSource_;
    std::string dataDir_;

    int findSongIndexById(int songId) const;
    int findPlaylistIndexById(int playlistId) const;
    void rebuildTitleIndex();
    void rebuildRepeatRing();
    void rebuildShuffleOrder(int anchorSongId);
    int resolveNextLinearSongId() const;
    void recordCurrentInHistory();

public:
    explicit SoundSpaceEngine(const std::string& dataDir = "data");

    // Persistence hooks
    bool loadFromDisk();
    bool saveToDisk() const;
    void seedDefaultLibrary();
    const std::string& dataDir() const { return dataDir_; }

    // Library Management
    Song addSong(const std::string& title,
                 const std::string& artist,
                 const std::string& album,
                 const std::string& genre,
                 int durationSec,
                 const std::string& audioFile = "",
                 const std::string& coverColor = "",
                 const std::string& streamUrl = "",
                 const std::string& artworkUrl = "");
    bool updateSong(int songId,
                    const std::string& title,
                    const std::string& artist,
                    const std::string& album,
                    const std::string& genre,
                    int durationSec,
                    const std::string& audioFile);
    bool upgradeSongStream(int songId,
                           const std::string& streamUrl,
                           const std::string& artworkUrl = "",
                           int durationSec = 0);
    bool removeSong(int songId);
    bool toggleLikeSong(int songId);
    const Song* getSongById(int songId) const;
    const dsa::DynamicArray<Song>& getLibrary() const { return library_; }

    // Sorting & Searching
    LibrarySortResult sortLibrary(const std::string& field,
                                  const std::string& algorithm,
                                  bool ascending = true,
                                  bool persistOrder = false);
    LibrarySearchResult searchLibrary(const std::string& query,
                                      const std::string& field,
                                      const std::string& mode) const;

    // Playlist Management (Doubly Linked List)
    Playlist createPlaylist(const std::string& name,
                            const std::string& description = "",
                            const std::string& accentColor = "");
    bool deletePlaylist(int playlistId);
    bool renamePlaylist(int playlistId, const std::string& name, const std::string& description);
    bool addSongToPlaylist(int playlistId, int songId, int insertIndex = -1, bool recordUndo = true);
    bool removeSongFromPlaylist(int playlistId, int trackIndex, bool recordUndo = true);
    bool reorderPlaylistSong(int playlistId, int fromIndex, int toIndex, bool recordUndo = true);
    const Playlist* getPlaylistById(int playlistId) const;
    const dsa::DynamicArray<Playlist>& getPlaylists() const { return playlists_; }

    // Queue & Priority Queue Management
    bool enqueueRegular(int songId, bool recordUndo = true);
    bool removeRegularQueueAt(int index, bool recordUndo = true);
    bool reorderRegularQueue(int fromIndex, int toIndex, bool recordUndo = true);
    void clearRegularQueue();

    bool enqueuePriority(int songId, int priority, bool recordUndo = true);
    bool removePriorityAtHeapIndex(int heapIndex, bool recordUndo = true);
    void clearPriorityQueue();

    // Undo Stack
    bool undoLastEdit(std::string& undoneDescription);
    const dsa::Stack<EditAction>& getUndoStack() const { return undoStack_; }

    // Playback Controls
    bool playSong(int songId, int playlistContextId = -1);
    bool playPlaylist(int playlistId, int startIndex = 0);
    void togglePlayPause();
    void setPlaying(bool playing);
    bool nextTrack(bool autoEnded = false);
    bool previousTrack();
    void toggleShuffle();
    void setShuffle(bool enabled);
    void cycleRepeatMode();
    void setRepeatMode(RepeatMode mode);

    // State Accessors
    int currentSongId() const { return currentSongId_; }
    int activePlaylistId() const { return activePlaylistId_; }
    bool isPlaying() const { return isPlaying_; }
    bool isShuffleEnabled() const { return shuffleEnabled_; }
    RepeatMode repeatMode() const { return repeatMode_; }
    std::string repeatModeString() const;
    const std::string& lastPlaybackSource() const { return lastPlaybackSource_; }

    const dsa::BinarySearchTree& titleIndex() const { return titleIndex_; }
    const dsa::CircularLinkedList<int>& repeatAllRing() const { return repeatAllRing_; }
    const dsa::Queue<int>& regularQueue() const { return regularQueue_; }
    const dsa::PriorityQueue<int>& priorityQueue() const { return priorityQueue_; }
    const dsa::Stack<int>& historyStack() const { return historyStack_; }

    // Internal setters used by Persistence
    void resetAll();
    void restoreSongDirect(const Song& song);
    void restorePlaylistDirect(const Playlist& playlist);
    void restoreRegularQueueItem(int songId);
    void restorePriorityQueueItem(int songId, int priority, unsigned long long seq);
    void finalizeRestore(int currentSongId, int activePlaylistId, bool shuffle, RepeatMode repeat);
};

} // namespace core

#endif // SOUNDSPACE_ENGINE_H

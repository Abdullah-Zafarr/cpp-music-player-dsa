#ifndef SOUNDSPACE_PLAYLIST_H
#define SOUNDSPACE_PLAYLIST_H

#include "../dsa/DoublyLinkedList.h"
#include <string>

namespace core {

class Playlist {
private:
    int id_;
    std::string name_;
    std::string description_;
    std::string accentColor_;
    dsa::DoublyLinkedList<int> tracks_; // Stores Song IDs in a manual Doubly Linked List

public:
    Playlist() : id_(0), accentColor_("#5038a0") {}

    Playlist(int id, const std::string& name, const std::string& description = "",
             const std::string& accentColor = "#5038a0")
        : id_(id), name_(name), description_(description), accentColor_(accentColor) {}

    int id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& description() const { return description_; }
    const std::string& accentColor() const { return accentColor_; }

    void setName(const std::string& name) { name_ = name; }
    void setDescription(const std::string& desc) { description_ = desc; }
    void setAccentColor(const std::string& color) { accentColor_ = color; }

    void addSong(int songId) {
        tracks_.pushBack(songId);
    }

    void insertSongAt(int index, int songId) {
        tracks_.insertAt(index, songId);
    }

    int removeSongAt(int index) {
        return tracks_.removeAt(index);
    }

    int removeAllOccurrences(int songId) {
        return tracks_.removeAll(songId);
    }

    bool reorderSong(int fromIndex, int toIndex) {
        return tracks_.move(fromIndex, toIndex);
    }

    int getSongAt(int index) const {
        return tracks_.getAt(index);
    }

    int indexOf(int songId) const {
        return tracks_.indexOf(songId);
    }

    int size() const { return tracks_.size(); }
    bool empty() const { return tracks_.empty(); }

    dsa::DynamicArray<int> getTrackIds() const {
        return tracks_.toArray();
    }

    const dsa::DoublyLinkedList<int>& list() const {
        return tracks_;
    }

    void clear() {
        tracks_.clear();
    }
};

} // namespace core

#endif // SOUNDSPACE_PLAYLIST_H

#ifndef SOUNDSPACE_EDIT_ACTION_H
#define SOUNDSPACE_EDIT_ACTION_H

#include <string>

namespace core {

enum class EditActionType {
    PLAYLIST_ADD_SONG,
    PLAYLIST_REMOVE_SONG,
    PLAYLIST_REORDER_SONG,
    QUEUE_ENQUEUE,
    QUEUE_REMOVE,
    QUEUE_REORDER,
    PRIORITY_ENQUEUE,
    PRIORITY_REMOVE
};

struct EditAction {
    EditActionType type;
    int playlistId;
    int songId;
    int indexA;
    int indexB;
    int priority;
    unsigned long long seq;
    std::string label;

    EditAction()
        : type(EditActionType::QUEUE_ENQUEUE),
          playlistId(-1),
          songId(-1),
          indexA(-1),
          indexB(-1),
          priority(0),
          seq(0) {}

    std::string typeName() const {
        switch (type) {
            case EditActionType::PLAYLIST_ADD_SONG: return "PLAYLIST_ADD_SONG";
            case EditActionType::PLAYLIST_REMOVE_SONG: return "PLAYLIST_REMOVE_SONG";
            case EditActionType::PLAYLIST_REORDER_SONG: return "PLAYLIST_REORDER_SONG";
            case EditActionType::QUEUE_ENQUEUE: return "QUEUE_ENQUEUE";
            case EditActionType::QUEUE_REMOVE: return "QUEUE_REMOVE";
            case EditActionType::QUEUE_REORDER: return "QUEUE_REORDER";
            case EditActionType::PRIORITY_ENQUEUE: return "PRIORITY_ENQUEUE";
            case EditActionType::PRIORITY_REMOVE: return "PRIORITY_REMOVE";
        }
        return "UNKNOWN";
    }
};

} // namespace core

#endif // SOUNDSPACE_EDIT_ACTION_H

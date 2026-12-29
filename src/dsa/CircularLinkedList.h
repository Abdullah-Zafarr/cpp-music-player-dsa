#ifndef SOUNDSPACE_CIRCULAR_LINKED_LIST_H
#define SOUNDSPACE_CIRCULAR_LINKED_LIST_H

#include "DynamicArray.h"
#include <stdexcept>

namespace dsa {

template <typename T>
class CircularLinkedList {
public:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& val) : data(val), next(nullptr) {}
    };

private:
    Node* head_;
    Node* tail_;
    Node* cursor_;
    int size_;

public:
    CircularLinkedList() : head_(nullptr), tail_(nullptr), cursor_(nullptr), size_(0) {}

    CircularLinkedList(const CircularLinkedList& other)
        : head_(nullptr), tail_(nullptr), cursor_(nullptr), size_(0) {
        if (other.head_) {
            Node* curr = other.head_;
            for (int i = 0; i < other.size_; ++i) {
                append(curr->data);
                if (curr == other.cursor_) {
                    cursor_ = tail_;
                }
                curr = curr->next;
            }
        }
    }

    CircularLinkedList& operator=(const CircularLinkedList& other) {
        if (this == &other) return *this;
        clear();
        if (other.head_) {
            Node* curr = other.head_;
            for (int i = 0; i < other.size_; ++i) {
                append(curr->data);
                if (curr == other.cursor_) {
                    cursor_ = tail_;
                }
                curr = curr->next;
            }
        }
        return *this;
    }

    ~CircularLinkedList() {
        clear();
    }

    void append(const T& value) {
        Node* node = new Node(value);
        if (!head_) {
            head_ = tail_ = cursor_ = node;
            node->next = head_; // Circular link back to head
        } else {
            tail_->next = node;
            node->next = head_; // Tail always points back to head
            tail_ = node;
        }
        ++size_;
    }

    bool removeFirst(const T& value) {
        if (!head_) return false;

        Node* curr = head_;
        Node* prev = tail_;
        for (int i = 0; i < size_; ++i) {
            if (curr->data == value) {
                if (size_ == 1) {
                    delete curr;
                    head_ = tail_ = cursor_ = nullptr;
                    size_ = 0;
                    return true;
                }
                prev->next = curr->next;
                if (curr == head_) head_ = curr->next;
                if (curr == tail_) tail_ = prev;
                if (curr == cursor_) cursor_ = curr->next;
                delete curr;
                --size_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    bool setCursorByValue(const T& value) {
        if (!head_) return false;
        Node* curr = head_;
        for (int i = 0; i < size_; ++i) {
            if (curr->data == value) {
                cursor_ = curr;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    void resetCursor() {
        cursor_ = head_;
    }

    const T& current() const {
        if (!cursor_) {
            throw std::out_of_range("CircularLinkedList::current on empty list");
        }
        return cursor_->data;
    }

    // Advances to next node, seamlessly wrapping from tail back to head
    const T& advance() {
        if (!cursor_) {
            throw std::out_of_range("CircularLinkedList::advance on empty list");
        }
        cursor_ = cursor_->next;
        return cursor_->data;
    }

    const T& peekNext() const {
        if (!cursor_) {
            throw std::out_of_range("CircularLinkedList::peekNext on empty list");
        }
        return cursor_->next->data;
    }

    int cursorIndex() const {
        if (!head_ || !cursor_) return -1;
        Node* curr = head_;
        for (int i = 0; i < size_; ++i) {
            if (curr == cursor_) return i;
            curr = curr->next;
        }
        return -1;
    }

    bool isCircularValid() const {
        if (size_ == 0) return head_ == nullptr && tail_ == nullptr;
        return tail_ != nullptr && tail_->next == head_;
    }

    DynamicArray<T> toArray() const {
        DynamicArray<T> arr(size_);
        if (!head_) return arr;
        Node* curr = head_;
        for (int i = 0; i < size_; ++i) {
            arr.pushBack(curr->data);
            curr = curr->next;
        }
        return arr;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        if (!head_) return;
        Node* curr = head_;
        for (int i = 0; i < size_; ++i) {
            Node* nextNode = curr->next;
            delete curr;
            curr = nextNode;
        }
        head_ = tail_ = cursor_ = nullptr;
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_CIRCULAR_LINKED_LIST_H

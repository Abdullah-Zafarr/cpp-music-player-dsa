#ifndef SOUNDSPACE_DOUBLY_LINKED_LIST_H
#define SOUNDSPACE_DOUBLY_LINKED_LIST_H

#include "DynamicArray.h"
#include <stdexcept>

namespace dsa {

template <typename T>
class DoublyLinkedList {
public:
    struct Node {
        T data;
        Node* prev;
        Node* next;
        explicit Node(const T& val) : data(val), prev(nullptr), next(nullptr) {}
    };

private:
    Node* head_;
    Node* tail_;
    int size_;

    Node* nodeAt(int index) const {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("DoublyLinkedList index out of range");
        }
        Node* curr = nullptr;
        if (index < size_ / 2) {
            curr = head_;
            for (int i = 0; i < index; ++i) curr = curr->next;
        } else {
            curr = tail_;
            for (int i = size_ - 1; i > index; --i) curr = curr->prev;
        }
        return curr;
    }

    void unlinkNode(Node* node) {
        if (!node) return;
        if (node->prev) {
            node->prev->next = node->next;
        } else {
            head_ = node->next;
        }
        if (node->next) {
            node->next->prev = node->prev;
        } else {
            tail_ = node->prev;
        }
        node->prev = nullptr;
        node->next = nullptr;
        --size_;
    }

public:
    DoublyLinkedList() : head_(nullptr), tail_(nullptr), size_(0) {}

    DoublyLinkedList(const DoublyLinkedList& other) : head_(nullptr), tail_(nullptr), size_(0) {
        Node* curr = other.head_;
        while (curr) {
            pushBack(curr->data);
            curr = curr->next;
        }
    }

    DoublyLinkedList& operator=(const DoublyLinkedList& other) {
        if (this == &other) return *this;
        clear();
        Node* curr = other.head_;
        while (curr) {
            pushBack(curr->data);
            curr = curr->next;
        }
        return *this;
    }

    ~DoublyLinkedList() {
        clear();
    }

    void pushBack(const T& value) {
        Node* node = new Node(value);
        if (!tail_) {
            head_ = tail_ = node;
        } else {
            tail_->next = node;
            node->prev = tail_;
            tail_ = node;
        }
        ++size_;
    }

    void pushFront(const T& value) {
        Node* node = new Node(value);
        if (!head_) {
            head_ = tail_ = node;
        } else {
            node->next = head_;
            head_->prev = node;
            head_ = node;
        }
        ++size_;
    }

    void insertAt(int index, const T& value) {
        if (index < 0 || index > size_) {
            throw std::out_of_range("DoublyLinkedList::insertAt index out of range");
        }
        if (index == 0) {
            pushFront(value);
            return;
        }
        if (index == size_) {
            pushBack(value);
            return;
        }
        Node* target = nodeAt(index);
        Node* node = new Node(value);
        node->prev = target->prev;
        node->next = target;
        target->prev->next = node;
        target->prev = node;
        ++size_;
    }

    T removeAt(int index) {
        Node* target = nodeAt(index);
        T val = target->data;
        unlinkNode(target);
        delete target;
        return val;
    }

    bool removeFirst(const T& value) {
        Node* curr = head_;
        while (curr) {
            if (curr->data == value) {
                unlinkNode(curr);
                delete curr;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    int removeAll(const T& value) {
        int removed = 0;
        Node* curr = head_;
        while (curr) {
            Node* nextNode = curr->next;
            if (curr->data == value) {
                unlinkNode(curr);
                delete curr;
                ++removed;
            }
            curr = nextNode;
        }
        return removed;
    }

    bool move(int fromIndex, int toIndex) {
        if (fromIndex < 0 || fromIndex >= size_ || toIndex < 0 || toIndex >= size_) {
            return false;
        }
        if (fromIndex == toIndex) return true;

        Node* node = nodeAt(fromIndex);
        unlinkNode(node);

        if (toIndex == 0) {
            if (!head_) {
                head_ = tail_ = node;
            } else {
                node->next = head_;
                head_->prev = node;
                head_ = node;
            }
            ++size_;
        } else if (toIndex >= size_) {
            if (!tail_) {
                head_ = tail_ = node;
            } else {
                tail_->next = node;
                node->prev = tail_;
                tail_ = node;
            }
            ++size_;
        } else {
            Node* target = nodeAt(toIndex);
            node->prev = target->prev;
            node->next = target;
            if (target->prev) {
                target->prev->next = node;
            } else {
                head_ = node;
            }
            target->prev = node;
            ++size_;
        }
        return true;
    }

    T& getAt(int index) {
        return nodeAt(index)->data;
    }

    const T& getAt(int index) const {
        return nodeAt(index)->data;
    }

    int indexOf(const T& value) const {
        Node* curr = head_;
        int idx = 0;
        while (curr) {
            if (curr->data == value) return idx;
            curr = curr->next;
            ++idx;
        }
        return -1;
    }

    bool hasNext(int index) const {
        return index >= 0 && index + 1 < size_;
    }

    bool hasPrev(int index) const {
        return index > 0 && index < size_;
    }

    T getNext(int index) const {
        return nodeAt(index + 1)->data;
    }

    T getPrev(int index) const {
        return nodeAt(index - 1)->data;
    }

    DynamicArray<T> toArray() const {
        DynamicArray<T> arr(size_);
        Node* curr = head_;
        while (curr) {
            arr.pushBack(curr->data);
            curr = curr->next;
        }
        return arr;
    }

    Node* head() const { return head_; }
    Node* tail() const { return tail_; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        Node* curr = head_;
        while (curr) {
            Node* nextNode = curr->next;
            delete curr;
            curr = nextNode;
        }
        head_ = nullptr;
        tail_ = nullptr;
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_DOUBLY_LINKED_LIST_H

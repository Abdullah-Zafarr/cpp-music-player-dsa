#ifndef SOUNDSPACE_QUEUE_H
#define SOUNDSPACE_QUEUE_H

#include "DynamicArray.h"
#include <stdexcept>

namespace dsa {

template <typename T>
class Queue {
public:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& val) : data(val), next(nullptr) {}
    };

private:
    Node* front_;
    Node* rear_;
    int size_;

public:
    Queue() : front_(nullptr), rear_(nullptr), size_(0) {}

    Queue(const Queue& other) : front_(nullptr), rear_(nullptr), size_(0) {
        Node* curr = other.front_;
        while (curr) {
            enqueue(curr->data);
            curr = curr->next;
        }
    }

    Queue& operator=(const Queue& other) {
        if (this == &other) return *this;
        clear();
        Node* curr = other.front_;
        while (curr) {
            enqueue(curr->data);
            curr = curr->next;
        }
        return *this;
    }

    ~Queue() {
        clear();
    }

    void enqueue(const T& value) {
        Node* node = new Node(value);
        if (!rear_) {
            front_ = rear_ = node;
        } else {
            rear_->next = node;
            rear_ = node;
        }
        ++size_;
    }

    T dequeue() {
        if (!front_) {
            throw std::out_of_range("Queue::dequeue on empty queue");
        }
        Node* temp = front_;
        T val = temp->data;
        front_ = front_->next;
        if (!front_) {
            rear_ = nullptr;
        }
        delete temp;
        --size_;
        return val;
    }

    const T& peek() const {
        if (!front_) {
            throw std::out_of_range("Queue::peek on empty queue");
        }
        return front_->data;
    }

    void insertAt(int index, const T& value) {
        if (index < 0 || index > size_) {
            throw std::out_of_range("Queue::insertAt index out of range");
        }
        if (index == size_) {
            enqueue(value);
            return;
        }
        Node* node = new Node(value);
        if (index == 0) {
            node->next = front_;
            front_ = node;
            if (!rear_) rear_ = node;
        } else {
            Node* prev = front_;
            for (int i = 0; i < index - 1; ++i) {
                prev = prev->next;
            }
            node->next = prev->next;
            prev->next = node;
        }
        ++size_;
    }

    T removeAt(int index) {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("Queue::removeAt index out of range");
        }
        if (index == 0) {
            return dequeue();
        }
        Node* prev = front_;
        for (int i = 0; i < index - 1; ++i) {
            prev = prev->next;
        }
        Node* target = prev->next;
        T val = target->data;
        prev->next = target->next;
        if (target == rear_) {
            rear_ = prev;
        }
        delete target;
        --size_;
        return val;
    }

    int removeAll(const T& value) {
        int removed = 0;
        Node* curr = front_;
        Node* prev = nullptr;
        while (curr) {
            if (curr->data == value) {
                Node* toDelete = curr;
                if (!prev) {
                    front_ = curr->next;
                } else {
                    prev->next = curr->next;
                }
                if (curr == rear_) {
                    rear_ = prev;
                }
                curr = curr->next;
                delete toDelete;
                --size_;
                ++removed;
            } else {
                prev = curr;
                curr = curr->next;
            }
        }
        return removed;
    }

    bool reorder(int fromIndex, int toIndex) {
        if (fromIndex < 0 || fromIndex >= size_ || toIndex < 0 || toIndex >= size_) {
            return false;
        }
        if (fromIndex == toIndex) return true;
        T val = removeAt(fromIndex);
        insertAt(toIndex, val);
        return true;
    }

    DynamicArray<T> toArray() const {
        DynamicArray<T> arr(size_);
        Node* curr = front_;
        while (curr) {
            arr.pushBack(curr->data);
            curr = curr->next;
        }
        return arr;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        while (front_) {
            Node* temp = front_;
            front_ = front_->next;
            delete temp;
        }
        rear_ = nullptr;
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_QUEUE_H

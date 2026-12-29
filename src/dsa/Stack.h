#ifndef SOUNDSPACE_STACK_H
#define SOUNDSPACE_STACK_H

#include "DynamicArray.h"
#include <stdexcept>

namespace dsa {

template <typename T>
class Stack {
public:
    struct Node {
        T data;
        Node* next;
        explicit Node(const T& val) : data(val), next(nullptr) {}
    };

private:
    Node* top_;
    int size_;
    int maxCapacity_; // 0 means unbounded

    void trimBottomIfNeeded() {
        if (maxCapacity_ <= 0 || size_ <= maxCapacity_) return;
        Node* curr = top_;
        for (int i = 1; i < maxCapacity_ && curr; ++i) {
            curr = curr->next;
        }
        if (curr && curr->next) {
            Node* toDelete = curr->next;
            curr->next = nullptr;
            while (toDelete) {
                Node* nextNode = toDelete->next;
                delete toDelete;
                toDelete = nextNode;
                --size_;
            }
        }
    }

public:
    explicit Stack(int maxCapacity = 0) : top_(nullptr), size_(0), maxCapacity_(maxCapacity) {}

    Stack(const Stack& other) : top_(nullptr), size_(0), maxCapacity_(other.maxCapacity_) {
        DynamicArray<T> items = other.toArray();
        for (int i = items.size() - 1; i >= 0; --i) {
            push(items[i]);
        }
    }

    Stack& operator=(const Stack& other) {
        if (this == &other) return *this;
        clear();
        maxCapacity_ = other.maxCapacity_;
        DynamicArray<T> items = other.toArray();
        for (int i = items.size() - 1; i >= 0; --i) {
            push(items[i]);
        }
        return *this;
    }

    ~Stack() {
        clear();
    }

    void push(const T& value) {
        Node* node = new Node(value);
        node->next = top_;
        top_ = node;
        ++size_;
        trimBottomIfNeeded();
    }

    T pop() {
        if (!top_) {
            throw std::out_of_range("Stack::pop on empty stack");
        }
        Node* temp = top_;
        T val = temp->data;
        top_ = top_->next;
        delete temp;
        --size_;
        return val;
    }

    const T& peek() const {
        if (!top_) {
            throw std::out_of_range("Stack::peek on empty stack");
        }
        return top_->data;
    }

    int removeAll(const T& value) {
        int removed = 0;
        Node* curr = top_;
        Node* prev = nullptr;
        while (curr) {
            if (curr->data == value) {
                Node* toDelete = curr;
                if (!prev) {
                    top_ = curr->next;
                } else {
                    prev->next = curr->next;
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

    // Returns elements from top (index 0) to bottom (index size - 1)
    DynamicArray<T> toArray() const {
        DynamicArray<T> arr(size_);
        Node* curr = top_;
        while (curr) {
            arr.pushBack(curr->data);
            curr = curr->next;
        }
        return arr;
    }

    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        while (top_) {
            Node* temp = top_;
            top_ = top_->next;
            delete temp;
        }
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_STACK_H

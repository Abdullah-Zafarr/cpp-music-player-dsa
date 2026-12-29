#ifndef SOUNDSPACE_PRIORITY_QUEUE_H
#define SOUNDSPACE_PRIORITY_QUEUE_H

#include "DynamicArray.h"
#include <stdexcept>

namespace dsa {

template <typename T>
class PriorityQueue {
public:
    struct Item {
        T value;
        int priority;               // Higher value = higher priority (1..5)
        unsigned long long seq;     // Tie-breaker: smaller seq = inserted earlier (FIFO)

        Item() : value(), priority(0), seq(0) {}
        Item(const T& v, int p, unsigned long long s) : value(v), priority(p), seq(s) {}
    };

private:
    DynamicArray<Item> heap_;
    unsigned long long nextSeq_;

    static bool higherPriority(const Item& a, const Item& b) {
        if (a.priority != b.priority) {
            return a.priority > b.priority;
        }
        return a.seq < b.seq;
    }

    void siftUp(int idx) {
        while (idx > 0) {
            int parent = (idx - 1) / 2;
            if (higherPriority(heap_[idx], heap_[parent])) {
                heap_.swapElements(idx, parent);
                idx = parent;
            } else {
                break;
            }
        }
    }

    void siftDown(int idx) {
        int n = heap_.size();
        while (true) {
            int left = 2 * idx + 1;
            int right = 2 * idx + 2;
            int best = idx;

            if (left < n && higherPriority(heap_[left], heap_[best])) {
                best = left;
            }
            if (right < n && higherPriority(heap_[right], heap_[best])) {
                best = right;
            }
            if (best != idx) {
                heap_.swapElements(idx, best);
                idx = best;
            } else {
                break;
            }
        }
    }

    void rebuildHeap() {
        for (int i = heap_.size() / 2 - 1; i >= 0; --i) {
            siftDown(i);
        }
    }

public:
    PriorityQueue() : nextSeq_(1) {}

    void push(const T& value, int priority) {
        heap_.pushBack(Item(value, priority, nextSeq_++));
        siftUp(heap_.size() - 1);
    }

    void pushWithSeq(const T& value, int priority, unsigned long long seq) {
        if (seq >= nextSeq_) nextSeq_ = seq + 1;
        heap_.pushBack(Item(value, priority, seq));
        siftUp(heap_.size() - 1);
    }

    Item pop() {
        if (heap_.empty()) {
            throw std::out_of_range("PriorityQueue::pop on empty heap");
        }
        Item topItem = heap_[0];
        int lastIdx = heap_.size() - 1;
        if (lastIdx > 0) {
            heap_[0] = heap_[lastIdx];
        }
        heap_.popBack();
        if (!heap_.empty()) {
            siftDown(0);
        }
        return topItem;
    }

    const Item& top() const {
        if (heap_.empty()) {
            throw std::out_of_range("PriorityQueue::top on empty heap");
        }
        return heap_[0];
    }

    Item removeAtHeapIndex(int idx) {
        if (idx < 0 || idx >= heap_.size()) {
            throw std::out_of_range("PriorityQueue::removeAtHeapIndex out of range");
        }
        Item removed = heap_[idx];
        int lastIdx = heap_.size() - 1;
        if (idx != lastIdx) {
            heap_[idx] = heap_[lastIdx];
        }
        heap_.popBack();
        if (idx < heap_.size()) {
            siftUp(idx);
            siftDown(idx);
        }
        return removed;
    }

    bool removeBySeq(unsigned long long seq, Item* removedOut = nullptr) {
        for (int i = 0; i < heap_.size(); ++i) {
            if (heap_[i].seq == seq) {
                Item rem = removeAtHeapIndex(i);
                if (removedOut) *removedOut = rem;
                return true;
            }
        }
        return false;
    }

    int removeAllByValue(const T& value) {
        DynamicArray<Item> kept;
        int removed = 0;
        for (int i = 0; i < heap_.size(); ++i) {
            if (heap_[i].value == value) {
                ++removed;
            } else {
                kept.pushBack(heap_[i]);
            }
        }
        if (removed > 0) {
            heap_ = kept;
            rebuildHeap();
        }
        return removed;
    }

    // Raw binary heap array representation (level-order tree layout)
    DynamicArray<Item> toHeapArray() const {
        return heap_;
    }

    // Sorted preview in playback priority order (non-destructive)
    DynamicArray<Item> toSortedArray() const {
        PriorityQueue<T> copy = *this;
        DynamicArray<Item> result(copy.size());
        while (!copy.empty()) {
            result.pushBack(copy.pop());
        }
        return result;
    }

    int size() const { return heap_.size(); }
    bool empty() const { return heap_.empty(); }

    void clear() {
        heap_.clear();
    }
};

} // namespace dsa

#endif // SOUNDSPACE_PRIORITY_QUEUE_H

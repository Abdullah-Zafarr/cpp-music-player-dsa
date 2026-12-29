#ifndef SOUNDSPACE_DYNAMIC_ARRAY_H
#define SOUNDSPACE_DYNAMIC_ARRAY_H

#include <stdexcept>

namespace dsa {

template <typename T>
class DynamicArray {
private:
    T* data_;
    int size_;
    int capacity_;

    void grow(int newCapacity) {
        if (newCapacity <= capacity_) return;
        T* newData = new T[newCapacity];
        for (int i = 0; i < size_; ++i) {
            newData[i] = data_[i];
        }
        delete[] data_;
        data_ = newData;
        capacity_ = newCapacity;
    }

public:
    DynamicArray() : data_(nullptr), size_(0), capacity_(0) {}

    explicit DynamicArray(int initialCapacity) : data_(nullptr), size_(0), capacity_(0) {
        if (initialCapacity > 0) {
            data_ = new T[initialCapacity];
            capacity_ = initialCapacity;
        }
    }

    DynamicArray(const DynamicArray& other) : data_(nullptr), size_(other.size_), capacity_(other.capacity_) {
        if (capacity_ > 0) {
            data_ = new T[capacity_];
            for (int i = 0; i < size_; ++i) {
                data_[i] = other.data_[i];
            }
        }
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this == &other) return *this;
        delete[] data_;
        data_ = nullptr;
        size_ = other.size_;
        capacity_ = other.capacity_;
        if (capacity_ > 0) {
            data_ = new T[capacity_];
            for (int i = 0; i < size_; ++i) {
                data_[i] = other.data_[i];
            }
        }
        return *this;
    }

    ~DynamicArray() {
        delete[] data_;
    }

    void reserve(int newCapacity) {
        if (newCapacity > capacity_) {
            grow(newCapacity);
        }
    }

    void pushBack(const T& value) {
        if (size_ >= capacity_) {
            int nextCap = (capacity_ == 0) ? 8 : capacity_ * 2;
            grow(nextCap);
        }
        data_[size_++] = value;
    }

    void popBack() {
        if (size_ == 0) {
            throw std::out_of_range("DynamicArray::popBack on empty array");
        }
        --size_;
    }

    void insertAt(int index, const T& value) {
        if (index < 0 || index > size_) {
            throw std::out_of_range("DynamicArray::insertAt index out of range");
        }
        if (size_ >= capacity_) {
            int nextCap = (capacity_ == 0) ? 8 : capacity_ * 2;
            grow(nextCap);
        }
        for (int i = size_; i > index; --i) {
            data_[i] = data_[i - 1];
        }
        data_[index] = value;
        ++size_;
    }

    void removeAt(int index) {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("DynamicArray::removeAt index out of range");
        }
        for (int i = index; i < size_ - 1; ++i) {
            data_[i] = data_[i + 1];
        }
        --size_;
    }

    void swapElements(int i, int j) {
        if (i < 0 || i >= size_ || j < 0 || j >= size_) {
            throw std::out_of_range("DynamicArray::swapElements index out of range");
        }
        if (i == j) return;
        T temp = data_[i];
        data_[i] = data_[j];
        data_[j] = temp;
    }

    T& operator[](int index) {
        return data_[index];
    }

    const T& operator[](int index) const {
        return data_[index];
    }

    T& at(int index) {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("DynamicArray::at index out of range");
        }
        return data_[index];
    }

    const T& at(int index) const {
        if (index < 0 || index >= size_) {
            throw std::out_of_range("DynamicArray::at index out of range");
        }
        return data_[index];
    }

    int size() const { return size_; }
    int capacity() const { return capacity_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        size_ = 0;
    }
};

} // namespace dsa

#endif // SOUNDSPACE_DYNAMIC_ARRAY_H

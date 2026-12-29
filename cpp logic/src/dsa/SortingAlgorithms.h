#ifndef SOUNDSPACE_SORTING_ALGORITHMS_H
#define SOUNDSPACE_SORTING_ALGORITHMS_H

#include "DynamicArray.h"
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <chrono>
#endif

namespace dsa {

inline double getHighResTimeUs() {
#ifdef _WIN32
    static LARGE_INTEGER freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (static_cast<double>(counter.QuadPart) * 1000000.0) / static_cast<double>(freq.QuadPart);
#else
    auto now = std::chrono::high_resolution_clock::now().time_since_epoch();
    return static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count()) / 1000.0;
#endif
}

struct SortStats {
    std::string algorithm;
    double elapsedUs;
    long long comparisons;
    long long writes;
    int itemCount;

    SortStats() : elapsedUs(0.0), comparisons(0), writes(0), itemCount(0) {}
};

namespace detail {

template <typename T, typename Compare>
void mergeRanges(DynamicArray<T>& arr, DynamicArray<T>& buffer, int left, int mid, int right,
                 Compare comp, long long& comparisons, long long& writes) {
    int i = left;
    int j = mid + 1;
    int k = left;

    while (i <= mid && j <= right) {
        ++comparisons;
        if (!comp(arr[j], arr[i])) {
            buffer[k++] = arr[i++];
        } else {
            buffer[k++] = arr[j++];
        }
        ++writes;
    }
    while (i <= mid) {
        buffer[k++] = arr[i++];
        ++writes;
    }
    while (j <= right) {
        buffer[k++] = arr[j++];
        ++writes;
    }
    for (int idx = left; idx <= right; ++idx) {
        arr[idx] = buffer[idx];
        ++writes;
    }
}

template <typename T, typename Compare>
void mergeSortRec(DynamicArray<T>& arr, DynamicArray<T>& buffer, int left, int right,
                  Compare comp, long long& comparisons, long long& writes) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    mergeSortRec(arr, buffer, left, mid, comp, comparisons, writes);
    mergeSortRec(arr, buffer, mid + 1, right, comp, comparisons, writes);
    mergeRanges(arr, buffer, left, mid, right, comp, comparisons, writes);
}

} // namespace detail

// O(n log n) stable divide-and-conquer Merge Sort
template <typename T, typename Compare>
SortStats mergeSort(DynamicArray<T>& arr, Compare comp) {
    SortStats stats;
    stats.algorithm = "Merge Sort";
    stats.itemCount = arr.size();

    double startUs = getHighResTimeUs();
    if (arr.size() > 1) {
        DynamicArray<T> buffer(arr.size());
        for (int i = 0; i < arr.size(); ++i) {
            buffer.pushBack(arr[i]);
        }
        detail::mergeSortRec(arr, buffer, 0, arr.size() - 1, comp, stats.comparisons, stats.writes);
    }
    stats.elapsedUs = getHighResTimeUs() - startUs;
    return stats;
}

// O(n^2) quadratic Insertion Sort (for direct comparison against Merge Sort)
template <typename T, typename Compare>
SortStats insertionSort(DynamicArray<T>& arr, Compare comp) {
    SortStats stats;
    stats.algorithm = "Insertion Sort";
    stats.itemCount = arr.size();

    double startUs = getHighResTimeUs();
    int n = arr.size();
    for (int i = 1; i < n; ++i) {
        T key = arr[i];
        int j = i - 1;
        while (j >= 0) {
            ++stats.comparisons;
            if (comp(key, arr[j])) {
                arr[j + 1] = arr[j];
                ++stats.writes;
                --j;
            } else {
                break;
            }
        }
        arr[j + 1] = key;
        ++stats.writes;
    }
    stats.elapsedUs = getHighResTimeUs() - startUs;
    return stats;
}

// O(n^2) quadratic Bubble Sort (optional secondary quadratic sort)
template <typename T, typename Compare>
SortStats bubbleSort(DynamicArray<T>& arr, Compare comp) {
    SortStats stats;
    stats.algorithm = "Bubble Sort";
    stats.itemCount = arr.size();

    double startUs = getHighResTimeUs();
    int n = arr.size();
    for (int i = 0; i < n - 1; ++i) {
        bool swapped = false;
        for (int j = 0; j < n - 1 - i; ++j) {
            ++stats.comparisons;
            if (comp(arr[j + 1], arr[j])) {
                arr.swapElements(j, j + 1);
                stats.writes += 2;
                swapped = true;
            }
        }
        if (!swapped) break;
    }
    stats.elapsedUs = getHighResTimeUs() - startUs;
    return stats;
}

} // namespace dsa

#endif // SOUNDSPACE_SORTING_ALGORITHMS_H

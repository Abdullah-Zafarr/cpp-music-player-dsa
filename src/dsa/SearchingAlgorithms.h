#ifndef SOUNDSPACE_SEARCHING_ALGORITHMS_H
#define SOUNDSPACE_SEARCHING_ALGORITHMS_H

#include "DynamicArray.h"
#include "SortingAlgorithms.h"
#include <cctype>
#include <string>

namespace dsa {

struct SearchStats {
    std::string algorithm;
    DynamicArray<int> matchedIndices;
    double elapsedUs;
    long long comparisons;
    int scannedCount;

    SearchStats() : elapsedUs(0.0), comparisons(0), scannedCount(0) {}
};

inline std::string toLowerCopy(const std::string& input) {
    std::string out = input;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

// O(log n) Binary Search on a sorted DynamicArray<T>
// keyExtractor(item) returns a lowercase std::string for the sorted field.
// Finds all items matching targetKey exactly (handles duplicates cleanly around the match).
template <typename T, typename KeyExtractor>
SearchStats binarySearchExact(const DynamicArray<T>& sortedArr, const std::string& query, KeyExtractor keyExtractor) {
    SearchStats stats;
    stats.algorithm = "Binary Search";
    stats.scannedCount = sortedArr.size();

    std::string target = toLowerCopy(query);
    double startUs = getHighResTimeUs();

    int left = 0;
    int right = sortedArr.size() - 1;
    int foundIdx = -1;

    while (left <= right) {
        int mid = left + (right - left) / 2;
        std::string midKey = keyExtractor(sortedArr[mid]);
        ++stats.comparisons;
        if (midKey == target) {
            foundIdx = mid;
            break;
        } else if (midKey < target) {
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }

    if (foundIdx != -1) {
        int start = foundIdx;
        while (start > 0) {
            ++stats.comparisons;
            if (keyExtractor(sortedArr[start - 1]) == target) {
                --start;
            } else {
                break;
            }
        }
        int end = foundIdx;
        while (end + 1 < sortedArr.size()) {
            ++stats.comparisons;
            if (keyExtractor(sortedArr[end + 1]) == target) {
                ++end;
            } else {
                break;
            }
        }
        for (int i = start; i <= end; ++i) {
            stats.matchedIndices.pushBack(i);
        }
    }

    stats.elapsedUs = getHighResTimeUs() - startUs;
    return stats;
}

// O(n) Linear Search for partial-text queries across multiple fields
template <typename T, typename Predicate>
SearchStats linearSearchPartial(const DynamicArray<T>& arr, Predicate matches) {
    SearchStats stats;
    stats.algorithm = "Linear Search";
    stats.scannedCount = arr.size();

    double startUs = getHighResTimeUs();
    for (int i = 0; i < arr.size(); ++i) {
        ++stats.comparisons;
        if (matches(arr[i])) {
            stats.matchedIndices.pushBack(i);
        }
    }
    stats.elapsedUs = getHighResTimeUs() - startUs;
    return stats;
}

} // namespace dsa

#endif // SOUNDSPACE_SEARCHING_ALGORITHMS_H

#ifndef SOUNDSPACE_BENCHMARK_H
#define SOUNDSPACE_BENCHMARK_H

#include "../dsa/DynamicArray.h"
#include <string>

namespace core {

struct BenchmarkPoint {
    int datasetSize;

    double mergeSortUs;
    long long mergeSortComparisons;

    double insertionSortUs;
    long long insertionSortComparisons;

    double binarySearchUs;
    long long binarySearchComparisons;

    double linearSearchUs;
    long long linearSearchComparisons;

    double bstSearchUs;
    long long bstSearchComparisons;

    BenchmarkPoint()
        : datasetSize(0),
          mergeSortUs(0.0),
          mergeSortComparisons(0),
          insertionSortUs(0.0),
          insertionSortComparisons(0),
          binarySearchUs(0.0),
          binarySearchComparisons(0),
          linearSearchUs(0.0),
          linearSearchComparisons(0),
          bstSearchUs(0.0),
          bstSearchComparisons(0) {}
};

class BenchmarkRunner {
public:
    static dsa::DynamicArray<BenchmarkPoint> runSuite(const dsa::DynamicArray<int>& sizes,
                                                      const std::string& sortField = "title");
    static std::string toCsv(const dsa::DynamicArray<BenchmarkPoint>& points);
};

} // namespace core

#endif // SOUNDSPACE_BENCHMARK_H

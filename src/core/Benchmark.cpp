#include "Benchmark.h"
#include "../dsa/BinarySearchTree.h"
#include "../dsa/SearchingAlgorithms.h"
#include "../dsa/SortingAlgorithms.h"
#include "Song.h"
#include <iomanip>
#include <sstream>

namespace core {

namespace {

const char* kWordsA[] = {
    "Midnight", "Velvet", "Neon", "Solar", "Binary", "Crimson", "Golden", "Shadow",
    "Electric", "Cosmic", "Emerald", "Silver", "Phantom", "Horizon", "Crystal", "Static"
};
const char* kWordsB[] = {
    "Pulse", "Echo", "Drift", "Mirage", "Rhythm", "Skyline", "Signal", "Nocturne",
    "Wave", "Circuit", "Dreams", "Odyssey", "Voyage", "Glow", "Chorus", "Harmony"
};
const char* kArtists[] = {
    "Lumen", "Sora Vance", "Nova Arcade", "Kairo", "Clara June",
    "Zayn Mercer", "Elena Rostova", "Cyberdrift", "Hollow Pines", "Rico Voss"
};
const char* kGenres[] = {
    "Pop", "Electronic", "Lo-Fi", "Rock", "Hip-Hop", "Jazz", "Indie", "Classical"
};

dsa::DynamicArray<Song> buildSyntheticDataset(int n) {
    dsa::DynamicArray<Song> arr(n);
    unsigned int seed = 133791u + static_cast<unsigned int>(n) * 31u;
    auto nextRand = [&seed]() -> unsigned int {
        seed = seed * 1664525u + 1013904223u;
        return seed;
    };

    for (int i = 0; i < n; ++i) {
        unsigned int r1 = nextRand();
        unsigned int r2 = nextRand();
        unsigned int r3 = nextRand();
        std::ostringstream title;
        title << kWordsA[r1 % 16] << " " << kWordsB[r2 % 16] << " " << std::setw(5) << std::setfill('0') << (r3 % 100000);
        std::string artist = kArtists[r1 % 10];
        std::string album = std::string(kWordsA[(r2 + 3) % 16]) + " Sessions";
        std::string genre = kGenres[r3 % 8];
        arr.pushBack(Song(i + 1, title.str(), artist, album, genre, 150 + static_cast<int>(r1 % 150)));
    }
    return arr;
}

} // namespace

dsa::DynamicArray<BenchmarkPoint> BenchmarkRunner::runSuite(const dsa::DynamicArray<int>& sizes,
                                                            const std::string& sortField) {
    dsa::DynamicArray<BenchmarkPoint> results(sizes.size());

    for (int s = 0; s < sizes.size(); ++s) {
        int n = sizes[s];
        if (n < 10) n = 10;
        if (n > 20000) n = 20000;

        BenchmarkPoint pt;
        pt.datasetSize = n;

        dsa::DynamicArray<Song> base = buildSyntheticDataset(n);
        SongFieldComparator comp(sortField, true);

        // 1. Merge Sort O(n log n)
        dsa::DynamicArray<Song> mergeCopy = base;
        dsa::SortStats mergeStats = dsa::mergeSort(mergeCopy, comp);
        pt.mergeSortUs = mergeStats.elapsedUs;
        pt.mergeSortComparisons = mergeStats.comparisons;

        // 2. Insertion Sort O(n^2)
        dsa::DynamicArray<Song> insertionCopy = base;
        dsa::SortStats insStats = dsa::insertionSort(insertionCopy, comp);
        pt.insertionSortUs = insStats.elapsedUs;
        pt.insertionSortComparisons = insStats.comparisons;

        // Build BST on unsorted base titles so tree stays realistic/average-case balanced
        dsa::BinarySearchTree bst;
        for (int i = 0; i < base.size(); ++i) {
            bst.insert(base[i].title, base[i].id);
        }

        // 3. Searching Benchmarks (average across 64 queries for microsecond precision)
        const int trials = 64;
        dsa::DynamicArray<std::string> queries(trials);
        for (int t = 0; t < trials; ++t) {
            if (t % 4 == 3) {
                queries.pushBack("Nonexistent Track Query 99999");
            } else {
                int pickIdx = (t * 97 + 13) % mergeCopy.size();
                queries.pushBack(mergeCopy[pickIdx].fieldLower(sortField));
            }
        }

        // Binary Search on sorted mergeCopy
        double binTotalUs = 0.0;
        long long binTotalComps = 0;
        for (int t = 0; t < trials; ++t) {
            dsa::SearchStats bs = dsa::binarySearchExact(mergeCopy, queries[t], [&](const Song& item) {
                return item.fieldLower(sortField);
            });
            binTotalUs += bs.elapsedUs;
            binTotalComps += bs.comparisons;
        }
        pt.binarySearchUs = binTotalUs / trials;
        pt.binarySearchComparisons = binTotalComps / trials;

        // Linear Search on unsorted base
        double linTotalUs = 0.0;
        long long linTotalComps = 0;
        for (int t = 0; t < trials; ++t) {
            std::string q = queries[t];
            dsa::SearchStats ls = dsa::linearSearchPartial(base, [&](const Song& item) {
                return item.fieldLower(sortField).find(q) != std::string::npos;
            });
            linTotalUs += ls.elapsedUs;
            linTotalComps += ls.comparisons;
        }
        pt.linearSearchUs = linTotalUs / trials;
        pt.linearSearchComparisons = linTotalComps / trials;

        // BST Exact Title Lookup
        double bstTotalUs = 0.0;
        long long bstTotalComps = 0;
        for (int t = 0; t < trials; ++t) {
            std::string titleQ = (t % 4 == 3)
                                     ? std::string("Nonexistent Track Query 99999")
                                     : base[(t * 97 + 13) % base.size()].title;
            long long comps = 0;
            double t0 = dsa::getHighResTimeUs();
            bst.searchExact(titleQ, comps);
            bstTotalUs += (dsa::getHighResTimeUs() - t0);
            bstTotalComps += comps;
        }
        pt.bstSearchUs = bstTotalUs / trials;
        pt.bstSearchComparisons = bstTotalComps / trials;

        results.pushBack(pt);
    }

    return results;
}

std::string BenchmarkRunner::toCsv(const dsa::DynamicArray<BenchmarkPoint>& points) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "N,MergeSort_us,MergeSort_Comparisons,InsertionSort_us,InsertionSort_Comparisons,"
           "BinarySearch_us,BinarySearch_Comparisons,LinearSearch_us,LinearSearch_Comparisons,"
           "BSTSearch_us,BSTSearch_Comparisons\n";
    for (int i = 0; i < points.size(); ++i) {
        const BenchmarkPoint& p = points[i];
        oss << p.datasetSize << ","
            << p.mergeSortUs << "," << p.mergeSortComparisons << ","
            << p.insertionSortUs << "," << p.insertionSortComparisons << ","
            << p.binarySearchUs << "," << p.binarySearchComparisons << ","
            << p.linearSearchUs << "," << p.linearSearchComparisons << ","
            << p.bstSearchUs << "," << p.bstSearchComparisons << "\n";
    }
    return oss.str();
}

} // namespace core

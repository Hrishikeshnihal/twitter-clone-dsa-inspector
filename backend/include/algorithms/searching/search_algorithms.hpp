#pragma once

#include "../../structures/arrays/dynamic_array.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace xclone::dsa {

struct SearchResult {
    bool found = false;
    size_t index = DynamicArray<int>::npos;
    size_t comparisons = 0;
    int64_t duration_ns = 0;
};

/**
 * @brief Unit II: Custom Linear Search over a DynamicArray. O(n).
 */
template <typename T, typename Predicate>
SearchResult linear_search(const DynamicArray<T>& arr, Predicate&& match) {
    const auto t0 = std::chrono::steady_clock::now();
    SearchResult res;
    for (size_t i = 0; i < arr.size(); ++i) {
        ++res.comparisons;
        if (match(arr[i])) {
            res.found = true;
            res.index = i;
            break;
        }
    }
    const auto t1 = std::chrono::steady_clock::now();
    res.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return res;
}

template <typename T, typename Less>
bool is_sorted_by(const DynamicArray<T>& arr, Less&& less) {
    for (size_t i = 1; i < arr.size(); ++i) {
        if (less(arr[i], arr[i - 1])) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Unit II: Custom Binary Search over a sorted DynamicArray. O(log n).
 *
 * Precondition: `arr` must be sorted according to `compare(elem, target)`
 * returning < 0 if elem < target, 0 if equal, > 0 if elem > target.
 * Verifies sortedness via `less` and throws std::invalid_argument if unsorted.
 */
template <typename T, typename Key, typename CompareToKey, typename Less>
SearchResult binary_search(const DynamicArray<T>& arr,
                           const Key& target,
                           CompareToKey&& cmp,
                           Less&& less) {
    if (!is_sorted_by(arr, less)) {
        throw std::invalid_argument("binary_search requires a sorted DynamicArray");
    }

    const auto t0 = std::chrono::steady_clock::now();
    SearchResult res;
    size_t low = 0;
    size_t high = arr.size();

    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        ++res.comparisons;
        const int c = cmp(arr[mid], target);
        if (c == 0) {
            res.found = true;
            res.index = mid;
            break;
        }
        if (c < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    res.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return res;
}

}  // namespace xclone::dsa

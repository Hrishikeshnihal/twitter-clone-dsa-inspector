#pragma once

#include "../../structures/arrays/dynamic_array.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace xclone::dsa {

struct SortMetrics {
    std::string algorithm;
    size_t element_count = 0;
    size_t comparisons = 0;
    size_t swaps = 0;
    size_t moves = 0;
    int64_t duration_ns = 0;
};

/**
 * @brief Unit II: Bubble Sort.
 * Best O(n), Average O(n^2), Worst O(n^2) | Space O(1) | Stable: Yes.
 */
template <typename T, typename Less>
SortMetrics bubble_sort(DynamicArray<T>& arr, Less&& less) {
    SortMetrics m{"Bubble Sort", arr.size(), 0, 0, 0, 0};
    const auto t0 = std::chrono::steady_clock::now();

    const size_t n = arr.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        bool swapped = false;
        for (size_t j = 0; j + 1 < n - i; ++j) {
            ++m.comparisons;
            if (less(arr[j + 1], arr[j])) {
                std::swap(arr[j], arr[j + 1]);
                ++m.swaps;
                m.moves += 3;
                swapped = true;
            }
        }
        if (!swapped) break;
    }

    const auto t1 = std::chrono::steady_clock::now();
    m.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return m;
}

/**
 * @brief Unit II: Selection Sort.
 * Best/Avg/Worst O(n^2) | Space O(1) | Stable: No.
 */
template <typename T, typename Less>
SortMetrics selection_sort(DynamicArray<T>& arr, Less&& less) {
    SortMetrics m{"Selection Sort", arr.size(), 0, 0, 0, 0};
    const auto t0 = std::chrono::steady_clock::now();

    const size_t n = arr.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        size_t min_idx = i;
        for (size_t j = i + 1; j < n; ++j) {
            ++m.comparisons;
            if (less(arr[j], arr[min_idx])) {
                min_idx = j;
            }
        }
        if (min_idx != i) {
            std::swap(arr[i], arr[min_idx]);
            ++m.swaps;
            m.moves += 3;
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    m.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return m;
}

/**
 * @brief Unit II: Insertion Sort.
 * Best O(n), Average/Worst O(n^2) | Space O(1) | Stable: Yes.
 */
template <typename T, typename Less>
SortMetrics insertion_sort(DynamicArray<T>& arr, Less&& less) {
    SortMetrics m{"Insertion Sort", arr.size(), 0, 0, 0, 0};
    const auto t0 = std::chrono::steady_clock::now();

    const size_t n = arr.size();
    for (size_t i = 1; i < n; ++i) {
        T key = std::move(arr[i]);
        ++m.moves;
        size_t j = i;
        while (j > 0) {
            ++m.comparisons;
            if (less(key, arr[j - 1])) {
                arr[j] = std::move(arr[j - 1]);
                ++m.moves;
                --j;
            } else {
                break;
            }
        }
        arr[j] = std::move(key);
        ++m.moves;
    }

    const auto t1 = std::chrono::steady_clock::now();
    m.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return m;
}

namespace detail {

template <typename T, typename Less>
void merge_range(DynamicArray<T>& arr,
                 DynamicArray<T>& scratch,
                 size_t left,
                 size_t mid,
                 size_t right,
                 Less& less,
                 SortMetrics& m) {
    size_t i = left;
    size_t j = mid;
    size_t k = left;

    while (i < mid && j < right) {
        ++m.comparisons;
        if (!less(arr[j], arr[i])) {
            scratch[k++] = std::move(arr[i++]);
        } else {
            scratch[k++] = std::move(arr[j++]);
        }
        ++m.moves;
    }
    while (i < mid) {
        scratch[k++] = std::move(arr[i++]);
        ++m.moves;
    }
    while (j < right) {
        scratch[k++] = std::move(arr[j++]);
        ++m.moves;
    }
    for (size_t idx = left; idx < right; ++idx) {
        arr[idx] = std::move(scratch[idx]);
        ++m.moves;
    }
}

template <typename T, typename Less>
void merge_sort_rec(DynamicArray<T>& arr,
                    DynamicArray<T>& scratch,
                    size_t left,
                    size_t right,
                    Less& less,
                    SortMetrics& m) {
    if (right - left <= 1) return;
    const size_t mid = left + (right - left) / 2;
    merge_sort_rec(arr, scratch, left, mid, less, m);
    merge_sort_rec(arr, scratch, mid, right, less, m);
    merge_range(arr, scratch, left, mid, right, less, m);
}

template <typename T, typename Less>
size_t partition_lomuto(DynamicArray<T>& arr,
                        size_t low,
                        size_t high,
                        Less& less,
                        SortMetrics& m) {
    // Median-of-three pivot selection to avoid worst-case O(n^2) on sorted feeds.
    const size_t mid = low + (high - low) / 2;
    if (less(arr[mid], arr[low])) {
        std::swap(arr[mid], arr[low]);
        ++m.swaps;
    }
    if (less(arr[high], arr[low])) {
        std::swap(arr[high], arr[low]);
        ++m.swaps;
    }
    if (less(arr[mid], arr[high])) {
        std::swap(arr[mid], arr[high]);
        ++m.swaps;
    }

    const T pivot = arr[high];
    size_t i = low;
    for (size_t j = low; j < high; ++j) {
        ++m.comparisons;
        if (less(arr[j], pivot)) {
            if (i != j) {
                std::swap(arr[i], arr[j]);
                ++m.swaps;
                m.moves += 3;
            }
            ++i;
        }
    }
    if (i != high) {
        std::swap(arr[i], arr[high]);
        ++m.swaps;
        m.moves += 3;
    }
    return i;
}

template <typename T, typename Less>
void quick_sort_rec(DynamicArray<T>& arr, size_t low, size_t high, Less& less, SortMetrics& m) {
    if (low >= high) return;
    const size_t p = partition_lomuto(arr, low, high, less, m);
    if (p > 0) {
        quick_sort_rec(arr, low, p - 1, less, m);
    }
    quick_sort_rec(arr, p + 1, high, less, m);
}

}  // namespace detail

/**
 * @brief Unit II: Merge Sort (used for chronological timeline sorting).
 * Best/Avg/Worst O(n log n) | Space O(n) | Stable: Yes.
 */
template <typename T, typename Less>
SortMetrics merge_sort(DynamicArray<T>& arr, Less&& less) {
    SortMetrics m{"Merge Sort", arr.size(), 0, 0, 0, 0};
    const auto t0 = std::chrono::steady_clock::now();

    if (arr.size() > 1) {
        DynamicArray<T> scratch(arr.size());
        for (size_t i = 0; i < arr.size(); ++i) {
            scratch.push_back(T{});
        }
        detail::merge_sort_rec(arr, scratch, 0, arr.size(), less, m);
    }

    const auto t1 = std::chrono::steady_clock::now();
    m.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return m;
}

/**
 * @brief Unit II: Quick Sort (used for engagement-based ranking).
 * Best/Avg O(n log n), Worst O(n^2) | Space O(log n) | Stable: No.
 */
template <typename T, typename Less>
SortMetrics quick_sort(DynamicArray<T>& arr, Less&& less) {
    SortMetrics m{"Quick Sort", arr.size(), 0, 0, 0, 0};
    const auto t0 = std::chrono::steady_clock::now();

    if (arr.size() > 1) {
        detail::quick_sort_rec(arr, 0, arr.size() - 1, less, m);
    }

    const auto t1 = std::chrono::steady_clock::now();
    m.duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    return m;
}

}  // namespace xclone::dsa

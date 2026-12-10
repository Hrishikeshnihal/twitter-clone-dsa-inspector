#include "algorithms/searching/search_algorithms.hpp"
#include "algorithms/sorting/sort_algorithms.hpp"
#include "structures/arrays/dynamic_array.hpp"

#include <cstdlib>
#define CHECK(expr) do { if (!(expr)) { std::cerr << "CHECK FAILED: " << #expr << " at " << __FILE__ << ":" << __LINE__ << "\n"; std::exit(1); } } while (false)

#include <iostream>
#include <stdexcept>
#include <vector>

using namespace xclone::dsa;

namespace {

DynamicArray<int> make_sample() {
    DynamicArray<int> arr;
    const int vals[] = {42, 7, 19, 7, 100, 3, 25, 11};
    for (int v : vals) {
        arr.push_back(v);
    }
    return arr;
}

void verify_sorted(const DynamicArray<int>& arr) {
    for (size_t i = 1; i < arr.size(); ++i) {
        CHECK(arr[i - 1] <= arr[i]);
    }
}

void test_all_five_sorts() {
    auto less = [](int a, int b) { return a < b; };

    {
        auto a = make_sample();
        const auto m = bubble_sort(a, less);
        verify_sorted(a);
        CHECK(m.comparisons > 0);
    }
    {
        auto a = make_sample();
        const auto m = selection_sort(a, less);
        verify_sorted(a);
        CHECK(m.comparisons > 0);
    }
    {
        auto a = make_sample();
        const auto m = insertion_sort(a, less);
        verify_sorted(a);
        CHECK(m.comparisons > 0);
    }
    {
        auto a = make_sample();
        const auto m = merge_sort(a, less);
        verify_sorted(a);
        CHECK(m.comparisons > 0);
    }
    {
        auto a = make_sample();
        const auto m = quick_sort(a, less);
        verify_sorted(a);
        CHECK(m.comparisons > 0);
    }
}

void test_searching() {
    auto arr = make_sample();
    const auto lin = linear_search(arr, [](int v) { return v == 25; });
    CHECK(lin.found && lin.index == 6);

    // Binary search must reject unsorted array
    bool rejected = false;
    try {
        (void)binary_search(
            arr,
            25,
            [](int a, int b) { return a < b ? -1 : (a > b ? 1 : 0); },
            [](int a, int b) { return a < b; });
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);

    merge_sort(arr, [](int a, int b) { return a < b; });
    const auto bin = binary_search(
        arr,
        25,
        [](int a, int b) { return a < b ? -1 : (a > b ? 1 : 0); },
        [](int a, int b) { return a < b; });
    CHECK(bin.found && arr[bin.index] == 25);

    const auto miss = binary_search(
        arr,
        999,
        [](int a, int b) { return a < b ? -1 : (a > b ? 1 : 0); },
        [](int a, int b) { return a < b; });
    CHECK(!miss.found);
}

}  // namespace

int main() {
    test_all_five_sorts();
    test_searching();
    std::cout << "All Searching & Sorting algorithm tests passed!\n";
    return 0;
}

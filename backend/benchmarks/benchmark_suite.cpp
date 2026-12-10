#include "algorithms/searching/search_algorithms.hpp"
#include "algorithms/sorting/sort_algorithms.hpp"
#include "structures/arrays/dynamic_array.hpp"
#include "structures/hashing/hash_table_chaining.hpp"
#include "structures/hashing/hash_table_linear_probing.hpp"
#include "structures/queues/priority_queue.hpp"
#include "structures/trees/binary_search_tree.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace xclone::dsa;

namespace {

// Optimization barrier to prevent MSVC /O2 from eliminating benchmarked lookups.
volatile uint64_t g_benchmark_sink = 0;

double median_double(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

DynamicArray<int64_t> make_random_array(size_t n, uint32_t seed = 42) {
    DynamicArray<int64_t> arr(n);
    std::mt19937_64 rng(seed);
    for (size_t i = 0; i < n; ++i) {
        arr.push_back(static_cast<int64_t>(rng() % (n * 10)));
    }
    return arr;
}

DynamicArray<int64_t> make_sorted_array(size_t n) {
    DynamicArray<int64_t> arr(n);
    for (size_t i = 0; i < n; ++i) {
        arr.push_back(static_cast<int64_t>(i * 2));
    }
    return arr;
}

// Binary search without per-call O(n) sortedness re-scan so lookup cost is measured cleanly.
size_t binary_search_raw(const DynamicArray<int64_t>& arr, int64_t target) {
    size_t low = 0;
    size_t high = arr.size();
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        if (arr[mid] == target) return mid;
        if (arr[mid] < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return DynamicArray<int64_t>::npos;
}

void bench_search(size_t n) {
    const auto arr = make_sorted_array(n);
    // Separate preprocessing validation from lookup timing.
    const bool sorted_ok = is_sorted_by(arr, [](int64_t a, int64_t b) { return a < b; });
    if (!sorted_ok) {
        std::cerr << "Precondition failed in bench_search\n";
        return;
    }

    const size_t lin_batch = (n <= 1000) ? 1000 : 200;
    const size_t bin_batch = 50000;

    std::vector<double> lin_ns_per_op, bin_ns_per_op;
    for (int trial = 0; trial < 5; ++trial) {
        uint64_t acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < lin_batch; ++b) {
            const int64_t target = static_cast<int64_t>(((b * 13) % n) * 2);
            const auto r = linear_search(arr, [&](int64_t v) { return v == target; });
            acc += r.index;
        }
        const auto t1 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= acc;
        lin_ns_per_op.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()) /
            static_cast<double>(lin_batch));

        uint64_t bacc = 0;
        const auto b0 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < bin_batch; ++b) {
            const int64_t target = static_cast<int64_t>(((b * 13) % n) * 2);
            bacc += binary_search_raw(arr, target);
        }
        const auto b1 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= bacc;
        bin_ns_per_op.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(b1 - b0).count()) /
            static_cast<double>(bin_batch));
    }

    std::cout << std::fixed << std::setprecision(1)
              << "Search (N=" << n << "): Linear=" << median_double(lin_ns_per_op)
              << " ns/op | Binary=" << median_double(bin_ns_per_op) << " ns/op\n";
}

void bench_hashing(size_t n) {
    HashTableChaining<int64_t, int64_t> chain(16);
    HashTableLinearProbing<int64_t, int64_t> probe(16);

    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < n; ++i) {
        chain.insert_or_assign(static_cast<int64_t>(i * 7 + 3), static_cast<int64_t>(i));
    }
    const auto t1 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < n; ++i) {
        probe.insert_or_assign(static_cast<int64_t>(i * 7 + 3), static_cast<int64_t>(i));
    }
    const auto t2 = std::chrono::steady_clock::now();

    const size_t lookup_batch = 20000;
    std::vector<double> chain_ns, probe_ns;
    for (int trial = 0; trial < 5; ++trial) {
        uint64_t c_acc = 0;
        const auto l0 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < lookup_batch; ++b) {
            const int64_t key = static_cast<int64_t>(((b * 17) % n) * 7 + 3);
            if (const auto* v = chain.find(key)) c_acc += static_cast<uint64_t>(*v);
        }
        const auto l1 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= c_acc;

        uint64_t p_acc = 0;
        const auto l2 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < lookup_batch; ++b) {
            const int64_t key = static_cast<int64_t>(((b * 17) % n) * 7 + 3);
            if (const auto* v = probe.find(key)) p_acc += static_cast<uint64_t>(*v);
        }
        const auto l3 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= p_acc;

        chain_ns.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(l1 - l0).count()) /
            static_cast<double>(lookup_batch));
        probe_ns.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(l3 - l2).count()) /
            static_cast<double>(lookup_batch));
    }

    const double chain_ins =
        static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()) /
        static_cast<double>(n);
    const double probe_ins =
        static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1).count()) /
        static_cast<double>(n);

    std::cout << std::fixed << std::setprecision(1)
              << "Hash (N=" << n << "): Chaining ins=" << chain_ins
              << " ns/op lookup=" << median_double(chain_ns)
              << " ns/op | LinearProbing ins=" << probe_ins
              << " ns/op lookup=" << median_double(probe_ns) << " ns/op\n";
}

void bench_sorts(size_t n, bool include_quadratic) {
    const auto base = make_random_array(n);
    auto less = [](int64_t a, int64_t b) { return a < b; };

    if (include_quadratic) {
        std::vector<double> b_s, s_s, i_s;
        for (int t = 0; t < 5; ++t) {
            auto a1 = base;
            b_s.push_back(static_cast<double>(bubble_sort(a1, less).duration_ns));
            auto a2 = base;
            s_s.push_back(static_cast<double>(selection_sort(a2, less).duration_ns));
            auto a3 = base;
            i_s.push_back(static_cast<double>(insertion_sort(a3, less).duration_ns));
            g_benchmark_sink ^= static_cast<uint64_t>(a1[0] + a2[0] + a3[0]);
        }
        std::cout << std::fixed << std::setprecision(0)
                  << "Sort Quadratic (N=" << n << "): Bubble=" << median_double(b_s)
                  << " ns | Selection=" << median_double(s_s)
                  << " ns | Insertion=" << median_double(i_s) << " ns\n";
    }

    std::vector<double> m_s, q_s;
    for (int t = 0; t < 5; ++t) {
        auto a4 = base;
        m_s.push_back(static_cast<double>(merge_sort(a4, less).duration_ns));
        auto a5 = base;
        q_s.push_back(static_cast<double>(quick_sort(a5, less).duration_ns));
        g_benchmark_sink ^= static_cast<uint64_t>(a4[0] + a5[0]);
    }
    std::cout << std::fixed << std::setprecision(0)
              << "Sort O(n log n) (N=" << n << "): Merge=" << median_double(m_s)
              << " ns | Quick=" << median_double(q_s) << " ns\n";
}

void bench_bst(size_t n) {
    std::vector<int64_t> keys(n);
    for (size_t i = 0; i < n; ++i) keys[i] = static_cast<int64_t>(i);
    std::mt19937_64 rng(99);
    std::shuffle(keys.begin(), keys.end(), rng);

    BinarySearchTree<int64_t, int64_t> bst;
    DynamicArray<int64_t> arr(n);
    for (int64_t k : keys) {
        bst.insert(k, k);
        arr.push_back(k);
    }

    const size_t bst_batch = 20000;
    const size_t lin_batch = (n <= 1000) ? 1000 : 200;
    std::vector<double> bst_ns, lin_ns;

    for (int trial = 0; trial < 5; ++trial) {
        uint64_t bacc = 0;
        const auto b0 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < bst_batch; ++b) {
            const int64_t target = static_cast<int64_t>((b * 13) % n);
            if (const auto* v = bst.search(target)) bacc += static_cast<uint64_t>(*v);
        }
        const auto b1 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= bacc;
        bst_ns.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(b1 - b0).count()) /
            static_cast<double>(bst_batch));

        uint64_t lacc = 0;
        const auto l0 = std::chrono::steady_clock::now();
        for (size_t b = 0; b < lin_batch; ++b) {
            const int64_t target = static_cast<int64_t>((b * 13) % n);
            const auto r = linear_search(arr, [&](int64_t v) { return v == target; });
            lacc += r.index;
        }
        const auto l1 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= lacc;
        lin_ns.push_back(
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(l1 - l0).count()) /
            static_cast<double>(lin_batch));
    }

    std::cout << std::fixed << std::setprecision(1)
              << "BST vs Linear (N=" << n << ", height=" << bst.height()
              << "): BST=" << median_double(bst_ns)
              << " ns/op | Linear=" << median_double(lin_ns) << " ns/op\n";
}

void bench_priority_queue(size_t n) {
    std::mt19937_64 rng(7);
    std::vector<int64_t> vals(n);
    for (size_t i = 0; i < n; ++i) vals[i] = static_cast<int64_t>(rng() % 100000);

    std::vector<double> enq_ns, deq_ns;
    for (int trial = 0; trial < 5; ++trial) {
        SortedPriorityQueue<int64_t, std::less<int64_t>> pq;
        const auto t0 = std::chrono::steady_clock::now();
        for (int64_t v : vals) pq.enqueue(v);
        const auto t1 = std::chrono::steady_clock::now();
        uint64_t acc = 0;
        while (!pq.empty()) acc += static_cast<uint64_t>(pq.dequeue_top());
        const auto t2 = std::chrono::steady_clock::now();
        g_benchmark_sink ^= acc;

        enq_ns.push_back(static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()));
        deq_ns.push_back(static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1).count()));
    }

    std::cout << std::fixed << std::setprecision(0)
              << "SortedPriorityQueue (N=" << n << "): EnqueueAll=" << median_double(enq_ns)
              << " ns | DequeueAll=" << median_double(deq_ns) << " ns\n";
}

}  // namespace

int main() {
    std::cout << "=== X-Clone C++ Data Structures Benchmark Suite (Batched Median) ===\n";
    for (size_t n : {size_t{100}, size_t{1000}, size_t{10000}}) {
        bench_search(n);
        bench_hashing(n);
        bench_sorts(n, n <= 1000);
        bench_bst(n);
        if (n <= 1000) {
            bench_priority_queue(n);
        }
        std::cout << "--------------------------------------------------------------------\n";
    }
    return 0;
}

#pragma once

#include "../arrays/dynamic_array.hpp"

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace xclone::dsa {

/**
 * @brief Unit V: Priority Queue implemented manually using a sorted DynamicArray.
 *
 * Strictly adheres to the college syllabus (no binary heap).
 * Higher-priority elements are kept toward the back so peek_top() and
 * dequeue_top() run in O(1), while enqueue() inserts in sorted order in O(n).
 * Comparator `has_lower_priority(a, b)` returns true if `a` has lower priority than `b`.
 */
template <typename T, typename LowerPriorityCompare>
class SortedPriorityQueue {
public:
    explicit SortedPriorityQueue(LowerPriorityCompare comp = LowerPriorityCompare{})
        : items_(16), lower_priority_(std::move(comp)) {}

    /// Inserts item in sorted position. O(n).
    void enqueue(const T& item) {
        size_t pos = items_.size();
        while (pos > 0 && lower_priority_(item, items_[pos - 1])) {
            --pos;
        }
        items_.insert_at(pos, item);
    }

    /// Removes and returns highest-priority element. O(1).
    T dequeue_top() {
        if (empty()) {
            throw std::underflow_error("SortedPriorityQueue underflow");
        }
        T top = items_[items_.size() - 1];
        items_.pop_back();
        return top;
    }

    const T& peek_top() const {
        if (empty()) {
            throw std::underflow_error("SortedPriorityQueue peek on empty queue");
        }
        return items_[items_.size() - 1];
    }

    template <typename Predicate>
    bool remove_if(Predicate&& pred) {
        bool removed = false;
        for (size_t i = items_.size(); i > 0; --i) {
            if (pred(items_[i - 1])) {
                items_.remove_at(i - 1);
                removed = true;
            }
        }
        return removed;
    }

    /// Returns elements ordered from highest priority to lowest priority.
    std::vector<T> to_descending_vector() const {
        std::vector<T> out;
        out.reserve(items_.size());
        for (size_t i = items_.size(); i > 0; --i) {
            out.push_back(items_[i - 1]);
        }
        return out;
    }

    void clear() noexcept { items_.clear(); }
    bool empty() const noexcept { return items_.empty(); }
    size_t size() const noexcept { return items_.size(); }

private:
    DynamicArray<T> items_;
    LowerPriorityCompare lower_priority_;
};

}  // namespace xclone::dsa

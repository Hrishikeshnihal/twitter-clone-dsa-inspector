#pragma once

#include "../arrays/dynamic_array.hpp"

#include <cstddef>
#include <vector>

namespace xclone::dsa {

/**
 * @brief Unit VI: Sequential (Array-Based) Binary Tree representation.
 *
 * Stores nodes in level-order using index math:
 *   left(i)  = 2 * i + 1
 *   right(i) = 2 * i + 2
 *   parent(i) = (i - 1) / 2
 */
template <typename T>
class ArrayBinaryTree {
public:
    explicit ArrayBinaryTree(size_t initial_capacity = 16) : nodes_(initial_capacity) {}

    void insert_level_order(const T& value) {
        nodes_.push_back(value);
    }

    std::vector<T> inorder() const {
        std::vector<T> out;
        out.reserve(nodes_.size());
        inorder_rec(0, out);
        return out;
    }

    std::vector<T> preorder() const {
        std::vector<T> out;
        out.reserve(nodes_.size());
        preorder_rec(0, out);
        return out;
    }

    std::vector<T> postorder() const {
        std::vector<T> out;
        out.reserve(nodes_.size());
        postorder_rec(0, out);
        return out;
    }

    size_t size() const noexcept { return nodes_.size(); }
    bool empty() const noexcept { return nodes_.empty(); }
    void clear() noexcept { nodes_.clear(); }

private:
    DynamicArray<T> nodes_;

    void inorder_rec(size_t idx, std::vector<T>& out) const {
        if (idx >= nodes_.size()) return;
        inorder_rec(2 * idx + 1, out);
        out.push_back(nodes_[idx]);
        inorder_rec(2 * idx + 2, out);
    }

    void preorder_rec(size_t idx, std::vector<T>& out) const {
        if (idx >= nodes_.size()) return;
        out.push_back(nodes_[idx]);
        preorder_rec(2 * idx + 1, out);
        preorder_rec(2 * idx + 2, out);
    }

    void postorder_rec(size_t idx, std::vector<T>& out) const {
        if (idx >= nodes_.size()) return;
        postorder_rec(2 * idx + 1, out);
        postorder_rec(2 * idx + 2, out);
        out.push_back(nodes_[idx]);
    }
};

}  // namespace xclone::dsa

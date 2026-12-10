#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace xclone::dsa {

/**
 * @brief Unit VI: Linked Binary Search Tree (BST) ADT.
 *
 * Used as the live username index. Inorder traversal produces an
 * alphabetically sorted user directory, and bounded range traversal supports
 * username prefix suggestions without introducing an out-of-syllabus Trie.
 *
 * Complexity: Operations run in O(h) time where h is the tree height.
 * In a balanced shape h = O(log n), while skewed insertion order degrades to O(n).
 */
template <typename K, typename V>
class BinarySearchTree {
public:
    struct Node {
        K key;
        V value;
        Node* left = nullptr;
        Node* right = nullptr;

        Node(K k, V v) : key(std::move(k)), value(std::move(v)) {}
    };

    BinarySearchTree() = default;
    ~BinarySearchTree() { clear(); }

    BinarySearchTree(const BinarySearchTree&) = delete;
    BinarySearchTree& operator=(const BinarySearchTree&) = delete;

    /// Inserts or updates a key-value pair. Returns true if newly inserted. O(h).
    bool insert(const K& key, const V& value) {
        bool inserted = false;
        root_ = insert_rec(root_, key, value, inserted);
        if (inserted) {
            ++count_;
        }
        return inserted;
    }

    V* search(const K& key, size_t* comparisons_out = nullptr) {
        Node* curr = root_;
        while (curr != nullptr) {
            if (comparisons_out != nullptr) {
                ++(*comparisons_out);
            }
            if (key == curr->key) {
                return &curr->value;
            }
            if (key < curr->key) {
                curr = curr->left;
            } else {
                curr = curr->right;
            }
        }
        return nullptr;
    }

    const V* search(const K& key, size_t* comparisons_out = nullptr) const {
        const Node* curr = root_;
        while (curr != nullptr) {
            if (comparisons_out != nullptr) {
                ++(*comparisons_out);
            }
            if (key == curr->key) {
                return &curr->value;
            }
            if (key < curr->key) {
                curr = curr->left;
            } else {
                curr = curr->right;
            }
        }
        return nullptr;
    }

    /// Removes `key`, handling leaf, single-child, and two-child cases. O(h).
    bool remove(const K& key) {
        bool removed = false;
        root_ = remove_rec(root_, key, removed);
        if (removed) {
            --count_;
        }
        return removed;
    }

    template <typename Visitor>
    void inorder(Visitor&& visitor) const {
        inorder_rec(root_, visitor);
    }

    template <typename Visitor>
    void preorder(Visitor&& visitor) const {
        preorder_rec(root_, visitor);
    }

    template <typename Visitor>
    void postorder(Visitor&& visitor) const {
        postorder_rec(root_, visitor);
    }

    struct BstTraceStep {
        std::string key;
        std::string action;    // "match" | "skip" | "prune_left" | "prune_right"
        std::string decision;
        std::string reason;
    };

    struct BstNodeSnapshot {
        std::string key;
        std::string left_key;
        std::string right_key;
        bool is_root = false;
    };

    /// Collects keys/values matching `prefix` in alphabetical order via BST range pruning.
    std::vector<std::pair<K, V>> prefix_search(const std::string& prefix, size_t limit = 10) const {
        std::vector<std::pair<K, V>> results;
        prefix_search_rec(root_, prefix, limit, results);
        return results;
    }

    /// Traced variant of `prefix_search` capturing real visited nodes and comparisons.
    std::vector<std::pair<K, V>> prefix_search_traced(const std::string& prefix,
                                                      size_t limit,
                                                      std::vector<BstTraceStep>& steps_out,
                                                      size_t& comparisons_out) const {
        std::vector<std::pair<K, V>> results;
        comparisons_out = 0;
        prefix_search_traced_rec(root_, prefix, limit, results, steps_out, comparisons_out);
        return results;
    }

    /// Bounded preorder snapshot of tree structure for live visualization.
    std::vector<BstNodeSnapshot> snapshot_nodes(size_t max_nodes = 31) const {
        std::vector<BstNodeSnapshot> out;
        snapshot_rec(root_, true, max_nodes, out);
        return out;
    }

    size_t node_count() const noexcept { return count_; }
    bool empty() const noexcept { return count_ == 0; }

    /// Height measured in nodes (0 for empty tree, 1 for a single root node). O(n).
    size_t height() const noexcept { return height_rec(root_); }

    void clear() noexcept {
        clear_rec(root_);
        root_ = nullptr;
        count_ = 0;
    }

private:
    Node* root_ = nullptr;
    size_t count_ = 0;

    static Node* insert_rec(Node* node, const K& key, const V& value, bool& inserted) {
        if (node == nullptr) {
            inserted = true;
            return new Node(key, value);
        }
        if (key < node->key) {
            node->left = insert_rec(node->left, key, value, inserted);
        } else if (key > node->key) {
            node->right = insert_rec(node->right, key, value, inserted);
        } else {
            node->value = value;
            inserted = false;
        }
        return node;
    }

    static Node* find_min(Node* node) noexcept {
        while (node != nullptr && node->left != nullptr) {
            node = node->left;
        }
        return node;
    }

    static Node* remove_rec(Node* node, const K& key, bool& removed) {
        if (node == nullptr) {
            return nullptr;
        }
        if (key < node->key) {
            node->left = remove_rec(node->left, key, removed);
        } else if (key > node->key) {
            node->right = remove_rec(node->right, key, removed);
        } else {
            removed = true;
            // Case 1 & 2: Leaf or single child
            if (node->left == nullptr) {
                Node* right = node->right;
                delete node;
                return right;
            }
            if (node->right == nullptr) {
                Node* left = node->left;
                delete node;
                return left;
            }
            // Case 3: Two children -> replace with inorder successor
            Node* succ = find_min(node->right);
            node->key = succ->key;
            node->value = succ->value;
            bool dummy = false;
            node->right = remove_rec(node->right, succ->key, dummy);
        }
        return node;
    }

    template <typename Visitor>
    static void inorder_rec(const Node* node, Visitor& visitor) {
        if (node == nullptr) return;
        inorder_rec(node->left, visitor);
        visitor(node->key, node->value);
        inorder_rec(node->right, visitor);
    }

    template <typename Visitor>
    static void preorder_rec(const Node* node, Visitor& visitor) {
        if (node == nullptr) return;
        visitor(node->key, node->value);
        preorder_rec(node->left, visitor);
        preorder_rec(node->right, visitor);
    }

    template <typename Visitor>
    static void postorder_rec(const Node* node, Visitor& visitor) {
        if (node == nullptr) return;
        postorder_rec(node->left, visitor);
        postorder_rec(node->right, visitor);
        visitor(node->key, node->value);
    }

    static void prefix_search_rec(const Node* node,
                                  const std::string& prefix,
                                  size_t limit,
                                  std::vector<std::pair<K, V>>& out) {
        if (node == nullptr || out.size() >= limit) {
            return;
        }
        if (node->key >= prefix) {
            prefix_search_rec(node->left, prefix, limit, out);
        }
        if (out.size() >= limit) {
            return;
        }
        if (node->key.compare(0, prefix.size(), prefix) == 0) {
            out.emplace_back(node->key, node->value);
        }
        if (prefix.empty() || node->key.compare(0, prefix.size(), prefix) <= 0) {
            prefix_search_rec(node->right, prefix, limit, out);
        }
    }

    static void prefix_search_traced_rec(const Node* node,
                                         const std::string& prefix,
                                         size_t limit,
                                         std::vector<std::pair<K, V>>& out,
                                         std::vector<BstTraceStep>& steps,
                                         size_t& comparisons) {
        if (node == nullptr || out.size() >= limit) {
            return;
        }
        ++comparisons;
        if (node->key >= prefix) {
            if (node->left != nullptr) {
                steps.push_back({node->key, "go_left", "left",
                                 "Checking '@" + node->key + "': moving into the left branch because smaller usernames may match '" + prefix + "'."});
            }
            prefix_search_traced_rec(node->left, prefix, limit, out, steps, comparisons);
        } else if (node->left != nullptr) {
            steps.push_back({node->key, "prune_left", "skip_left",
                             "Skipping left branch of '@" + node->key + "' because those usernames come before '" + prefix + "'."});
        }
        if (out.size() >= limit) {
            return;
        }
        ++comparisons;
        if (node->key.compare(0, prefix.size(), prefix) == 0) {
            out.emplace_back(node->key, node->value);
            steps.push_back({node->key, "match", "match",
                             "Found matching account '@" + node->key + "' (starts with '" + prefix + "')!"});
        } else {
            steps.push_back({node->key, "skip", "no_match",
                             "Checked '@" + node->key + "' — does not start with '" + prefix + "'."});
        }
        ++comparisons;
        if (prefix.empty() || node->key.compare(0, prefix.size(), prefix) <= 0) {
            if (node->right != nullptr) {
                steps.push_back({node->key, "go_right", "right",
                                 "Moving into the right branch of '@" + node->key + "' to check for more '" + prefix + "' matches."});
            }
            prefix_search_traced_rec(node->right, prefix, limit, out, steps, comparisons);
        } else if (node->right != nullptr) {
            steps.push_back({node->key, "prune_right", "skip_right",
                             "Skipping right branch of '@" + node->key + "' because all those usernames are past '" + prefix + "'."});
        }
    }

    static void snapshot_rec(const Node* node,
                             bool is_root,
                             size_t max_nodes,
                             std::vector<BstNodeSnapshot>& out) {
        if (node == nullptr || out.size() >= max_nodes) return;
        BstNodeSnapshot snap;
        snap.key = node->key;
        snap.left_key = node->left ? node->left->key : "";
        snap.right_key = node->right ? node->right->key : "";
        snap.is_root = is_root;
        out.push_back(std::move(snap));
        snapshot_rec(node->left, false, max_nodes, out);
        snapshot_rec(node->right, false, max_nodes, out);
    }

    static size_t height_rec(const Node* node) noexcept {
        if (node == nullptr) return 0;
        return 1 + std::max(height_rec(node->left), height_rec(node->right));
    }

    static void clear_rec(Node* node) noexcept {
        if (node == nullptr) return;
        clear_rec(node->left);
        clear_rec(node->right);
        delete node;
    }
};

}  // namespace xclone::dsa

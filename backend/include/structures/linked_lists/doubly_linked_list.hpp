#pragma once

#include <cstddef>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit IV: Doubly Linked List ADT.
 *
 * Primary timeline container supporting O(1) head/tail insertion,
 * O(1) node removal given a Node* (from the Hash Table index),
 * and forward & reverse traversal.
 */
template <typename T>
class DoublyLinkedList {
public:
    struct Node {
        T data;
        Node* prev = nullptr;
        Node* next = nullptr;

        explicit Node(T val) : data(std::move(val)), prev(nullptr), next(nullptr) {}
    };

    DoublyLinkedList() = default;

    ~DoublyLinkedList() { clear(); }

    DoublyLinkedList(const DoublyLinkedList&) = delete;
    DoublyLinkedList& operator=(const DoublyLinkedList&) = delete;

    /// Inserts at head in O(1) and returns the allocated Node* for hash indexing.
    Node* insert_head(const T& value) {
        Node* node = new Node(value);
        node->next = head_;
        if (head_ != nullptr) {
            head_->prev = node;
        } else {
            tail_ = node;
        }
        head_ = node;
        ++size_;
        return node;
    }

    Node* insert_tail(const T& value) {
        Node* node = new Node(value);
        node->prev = tail_;
        if (tail_ != nullptr) {
            tail_->next = node;
        } else {
            head_ = node;
        }
        tail_ = node;
        ++size_;
        return node;
    }

    /// Removes `node` in O(1) updating head_, tail_, prev, and next safely.
    bool remove_node(Node* node) noexcept {
        if (node == nullptr) {
            return false;
        }
        if (node->prev != nullptr) {
            node->prev->next = node->next;
        } else {
            head_ = node->next;
        }
        if (node->next != nullptr) {
            node->next->prev = node->prev;
        } else {
            tail_ = node->prev;
        }
        delete node;
        --size_;
        return true;
    }

    template <typename Predicate>
    Node* search_if(Predicate&& pred) {
        Node* curr = head_;
        while (curr != nullptr) {
            if (pred(curr->data)) {
                return curr;
            }
            curr = curr->next;
        }
        return nullptr;
    }

    template <typename Visitor>
    void traverse_forward(Visitor&& visitor) const {
        Node* curr = head_;
        while (curr != nullptr) {
            visitor(curr->data);
            curr = curr->next;
        }
    }

    template <typename Visitor>
    void traverse_reverse(Visitor&& visitor) const {
        Node* curr = tail_;
        while (curr != nullptr) {
            visitor(curr->data);
            curr = curr->prev;
        }
    }

    void clear() noexcept {
        Node* curr = head_;
        while (curr != nullptr) {
            Node* next = curr->next;
            delete curr;
            curr = next;
        }
        head_ = nullptr;
        tail_ = nullptr;
        size_ = 0;
    }

    size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    Node* head() const noexcept { return head_; }
    Node* tail() const noexcept { return tail_; }

private:
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    size_t size_ = 0;
};

}  // namespace xclone::dsa

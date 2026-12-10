#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit IV: Circular Linked List ADT.
 *
 * Used for cycling through recommended accounts without duplicating entries.
 * Safely handles empty and single-node circular lists.
 */
template <typename T>
class CircularLinkedList {
public:
    struct Node {
        T data;
        Node* next = nullptr;

        explicit Node(T val) : data(std::move(val)), next(nullptr) {}
    };

    CircularLinkedList() = default;

    ~CircularLinkedList() { clear(); }

    CircularLinkedList(const CircularLinkedList&) = delete;
    CircularLinkedList& operator=(const CircularLinkedList&) = delete;

    void insert(const T& value) {
        Node* node = new Node(value);
        if (tail_ == nullptr) {
            node->next = node;
            tail_ = node;
            cursor_ = node;
        } else {
            node->next = tail_->next;
            tail_->next = node;
            tail_ = node;
        }
        ++size_;
    }

    template <typename Predicate>
    bool remove_if(Predicate&& pred) {
        if (tail_ == nullptr) {
            return false;
        }
        Node* head = tail_->next;
        Node* curr = head;
        Node* prev = tail_;

        for (size_t i = 0; i < size_; ++i) {
            if (pred(curr->data)) {
                if (size_ == 1) {
                    delete curr;
                    tail_ = nullptr;
                    cursor_ = nullptr;
                    size_ = 0;
                    return true;
                }
                prev->next = curr->next;
                if (curr == tail_) {
                    tail_ = prev;
                }
                if (cursor_ == curr) {
                    cursor_ = curr->next;
                }
                delete curr;
                --size_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    /// Returns the current item and advances the circular cursor in O(1).
    T rotate_next() {
        if (cursor_ == nullptr) {
            throw std::underflow_error("CircularLinkedList::rotate_next on empty list");
        }
        T val = cursor_->data;
        cursor_ = cursor_->next;
        return val;
    }

    const T& peek_current() const {
        if (cursor_ == nullptr) {
            throw std::underflow_error("CircularLinkedList::peek_current on empty list");
        }
        return cursor_->data;
    }

    template <typename Visitor>
    void traverse_once(Visitor&& visitor) const {
        if (tail_ == nullptr) {
            return;
        }
        Node* curr = tail_->next;
        for (size_t i = 0; i < size_; ++i) {
            visitor(curr->data);
            curr = curr->next;
        }
    }

    void clear() noexcept {
        if (tail_ == nullptr) {
            return;
        }
        Node* head = tail_->next;
        tail_->next = nullptr;
        Node* curr = head;
        while (curr != nullptr) {
            Node* next = curr->next;
            delete curr;
            curr = next;
        }
        tail_ = nullptr;
        cursor_ = nullptr;
        size_ = 0;
    }

    size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

private:
    Node* tail_ = nullptr;    // tail_->next is head
    Node* cursor_ = nullptr;  // current rotation position
    size_t size_ = 0;
};

}  // namespace xclone::dsa

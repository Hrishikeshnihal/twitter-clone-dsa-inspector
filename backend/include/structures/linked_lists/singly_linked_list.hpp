#pragma once

#include <cstddef>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit IV: Singly Linked List ADT.
 *
 * Used for tweet replies and follower/following adjacency lists.
 * Supports create, insert (front/back), delete, traverse, search, sort, and concatenate.
 */
template <typename T>
class SinglyLinkedList {
public:
    struct Node {
        T data;
        Node* next = nullptr;

        explicit Node(T val) : data(std::move(val)), next(nullptr) {}
    };

    SinglyLinkedList() = default;

    ~SinglyLinkedList() { clear(); }

    SinglyLinkedList(const SinglyLinkedList&) = delete;
    SinglyLinkedList& operator=(const SinglyLinkedList&) = delete;

    SinglyLinkedList(SinglyLinkedList&& other) noexcept
        : head_(other.head_), tail_(other.tail_), size_(other.size_) {
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
    }

    SinglyLinkedList& operator=(SinglyLinkedList&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        clear();
        head_ = other.head_;
        tail_ = other.tail_;
        size_ = other.size_;
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
        return *this;
    }

    void push_front(const T& value) {
        Node* node = new Node(value);
        node->next = head_;
        head_ = node;
        if (tail_ == nullptr) {
            tail_ = node;
        }
        ++size_;
    }

    void push_back(const T& value) {
        Node* node = new Node(value);
        if (tail_ == nullptr) {
            head_ = node;
            tail_ = node;
        } else {
            tail_->next = node;
            tail_ = node;
        }
        ++size_;
    }

    template <typename Predicate>
    bool remove_first_if(Predicate&& pred) {
        Node* curr = head_;
        Node* prev = nullptr;
        while (curr != nullptr) {
            if (pred(curr->data)) {
                if (prev == nullptr) {
                    head_ = curr->next;
                } else {
                    prev->next = curr->next;
                }
                if (curr == tail_) {
                    tail_ = prev;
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

    template <typename Predicate>
    T* find_if(Predicate&& pred) {
        Node* curr = head_;
        while (curr != nullptr) {
            if (pred(curr->data)) {
                return &curr->data;
            }
            curr = curr->next;
        }
        return nullptr;
    }

    template <typename Predicate>
    const T* find_if(Predicate&& pred) const {
        Node* curr = head_;
        while (curr != nullptr) {
            if (pred(curr->data)) {
                return &curr->data;
            }
            curr = curr->next;
        }
        return nullptr;
    }

    template <typename Visitor>
    void traverse(Visitor&& visitor) const {
        Node* curr = head_;
        while (curr != nullptr) {
            visitor(curr->data);
            curr = curr->next;
        }
    }

    /// Insertion sort over linked list nodes using comparator `less(a, b)`. O(n^2).
    template <typename Compare>
    void sort(Compare&& less) {
        if (size_ < 2) {
            return;
        }
        Node* sorted = nullptr;
        Node* curr = head_;
        while (curr != nullptr) {
            Node* next = curr->next;
            if (sorted == nullptr || less(curr->data, sorted->data)) {
                curr->next = sorted;
                sorted = curr;
            } else {
                Node* s = sorted;
                while (s->next != nullptr && !less(curr->data, s->next->data)) {
                    s = s->next;
                }
                curr->next = s->next;
                s->next = curr;
            }
            curr = next;
        }
        head_ = sorted;
        tail_ = head_;
        while (tail_ != nullptr && tail_->next != nullptr) {
            tail_ = tail_->next;
        }
    }

    /// Concatenates `other` onto the end of `*this` in O(1), emptying `other`.
    void concatenate(SinglyLinkedList& other) noexcept {
        if (other.empty()) {
            return;
        }
        if (empty()) {
            head_ = other.head_;
            tail_ = other.tail_;
        } else {
            tail_->next = other.head_;
            tail_ = other.tail_;
        }
        size_ += other.size_;
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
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
    const Node* head() const noexcept { return head_; }
    const Node* tail() const noexcept { return tail_; }

private:
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    size_t size_ = 0;
};

}  // namespace xclone::dsa

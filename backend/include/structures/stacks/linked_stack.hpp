#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit III: Linked-List-Based Stack ADT.
 *
 * Unbounded (limited only by heap memory) LIFO stack with RAII cleanup.
 */
template <typename T>
class LinkedStack {
private:
    struct Node {
        T data;
        Node* next = nullptr;

        explicit Node(T val, Node* n) : data(std::move(val)), next(n) {}
    };

public:
    LinkedStack() = default;

    ~LinkedStack() { clear(); }

    LinkedStack(const LinkedStack&) = delete;
    LinkedStack& operator=(const LinkedStack&) = delete;

    LinkedStack(LinkedStack&& other) noexcept : top_(other.top_), size_(other.size_) {
        other.top_ = nullptr;
        other.size_ = 0;
    }

    LinkedStack& operator=(LinkedStack&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        clear();
        top_ = other.top_;
        size_ = other.size_;
        other.top_ = nullptr;
        other.size_ = 0;
        return *this;
    }

    void push(const T& value) {
        top_ = new Node(value, top_);
        ++size_;
    }

    void push(T&& value) {
        top_ = new Node(std::move(value), top_);
        ++size_;
    }

    T pop() {
        if (empty()) {
            throw std::underflow_error("LinkedStack underflow");
        }
        Node* victim = top_;
        T out = std::move(victim->data);
        top_ = victim->next;
        delete victim;
        --size_;
        return out;
    }

    const T& peek() const {
        if (empty()) {
            throw std::underflow_error("LinkedStack peek on empty stack");
        }
        return top_->data;
    }

    void clear() noexcept {
        while (top_ != nullptr) {
            Node* next = top_->next;
            delete top_;
            top_ = next;
        }
        size_ = 0;
    }

    bool empty() const noexcept { return size_ == 0; }
    size_t size() const noexcept { return size_; }

private:
    Node* top_ = nullptr;
    size_t size_ = 0;
};

}  // namespace xclone::dsa

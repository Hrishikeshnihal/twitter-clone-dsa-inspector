#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit III: Bounded Array-Based Stack ADT.
 *
 * Explicitly demonstrates fixed-capacity stack overflow and underflow handling.
 */
template <typename T>
class ArrayStack {
public:
    explicit ArrayStack(size_t capacity = 32)
        : data_(nullptr), capacity_(capacity > 0 ? capacity : 1), top_index_(0) {
        data_ = new T[capacity_];
    }

    ~ArrayStack() {
        delete[] data_;
        data_ = nullptr;
    }

    ArrayStack(const ArrayStack& other)
        : data_(new T[other.capacity_]), capacity_(other.capacity_), top_index_(other.top_index_) {
        for (size_t i = 0; i < top_index_; ++i) {
            data_[i] = other.data_[i];
        }
    }

    ArrayStack& operator=(const ArrayStack& other) {
        if (this == &other) {
            return *this;
        }
        T* fresh = new T[other.capacity_];
        for (size_t i = 0; i < other.top_index_; ++i) {
            fresh[i] = other.data_[i];
        }
        delete[] data_;
        data_ = fresh;
        capacity_ = other.capacity_;
        top_index_ = other.top_index_;
        return *this;
    }

    /// Pushes value onto stack. Throws std::overflow_error if full. O(1).
    void push(const T& value) {
        if (full()) {
            throw std::overflow_error("ArrayStack overflow");
        }
        data_[top_index_++] = value;
    }

    void push(T&& value) {
        if (full()) {
            throw std::overflow_error("ArrayStack overflow");
        }
        data_[top_index_++] = std::move(value);
    }

    /// Pops and returns top element. Throws std::underflow_error if empty. O(1).
    T pop() {
        if (empty()) {
            throw std::underflow_error("ArrayStack underflow");
        }
        return std::move(data_[--top_index_]);
    }

    const T& peek() const {
        if (empty()) {
            throw std::underflow_error("ArrayStack peek on empty stack");
        }
        return data_[top_index_ - 1];
    }

    bool empty() const noexcept { return top_index_ == 0; }
    bool full() const noexcept { return top_index_ == capacity_; }
    size_t size() const noexcept { return top_index_; }
    size_t capacity() const noexcept { return capacity_; }

    void clear() noexcept { top_index_ = 0; }

private:
    T* data_;
    size_t capacity_;
    size_t top_index_;
};

}  // namespace xclone::dsa

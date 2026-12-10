#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit V: Array-based Linear Queue ADT.
 *
 * Used for pending notification processing.
 * Note: Demonstrates classic linear queue where front_ advances on dequeue;
 * compacts when front_ > 0 and rear_ reaches capacity_ to reuse freed prefix.
 */
template <typename T>
class LinearQueue {
public:
    explicit LinearQueue(size_t capacity = 64)
        : data_(nullptr), capacity_(capacity > 0 ? capacity : 1), front_(0), rear_(0) {
        data_ = new T[capacity_];
    }

    ~LinearQueue() {
        delete[] data_;
        data_ = nullptr;
    }

    LinearQueue(const LinearQueue&) = delete;
    LinearQueue& operator=(const LinearQueue&) = delete;

    void enqueue(const T& value) {
        if (rear_ == capacity_) {
            if (front_ > 0) {
                compact();
            } else {
                throw std::overflow_error("LinearQueue overflow");
            }
        }
        data_[rear_++] = value;
    }

    T dequeue() {
        if (empty()) {
            throw std::underflow_error("LinearQueue underflow");
        }
        T val = std::move(data_[front_++]);
        if (front_ == rear_) {
            front_ = 0;
            rear_ = 0;
        }
        return val;
    }

    const T& peek() const {
        if (empty()) {
            throw std::underflow_error("LinearQueue peek on empty queue");
        }
        return data_[front_];
    }

    bool empty() const noexcept { return front_ == rear_; }
    size_t size() const noexcept { return rear_ - front_; }
    size_t capacity() const noexcept { return capacity_; }

    void clear() noexcept {
        front_ = 0;
        rear_ = 0;
    }

private:
    T* data_;
    size_t capacity_;
    size_t front_;
    size_t rear_;

    void compact() {
        const size_t count = size();
        for (size_t i = 0; i < count; ++i) {
            data_[i] = std::move(data_[front_ + i]);
        }
        front_ = 0;
        rear_ = count;
    }
};

}  // namespace xclone::dsa

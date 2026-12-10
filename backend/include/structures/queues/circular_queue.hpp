#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace xclone::dsa {

/**
 * @brief Unit V: Fixed-Capacity Circular Queue (Ring Buffer) ADT.
 *
 * Supports wraparound indexing `(idx + 1) % capacity_` and configurable
 * full-buffer policy: OverwriteOldest (for bounded event/activity buffers)
 * or RejectOnFull (throws std::overflow_error).
 */
template <typename T>
class CircularQueue {
public:
    enum class FullPolicy { OverwriteOldest, RejectOnFull };

    explicit CircularQueue(size_t capacity = 128, FullPolicy policy = FullPolicy::OverwriteOldest)
        : data_(nullptr),
          capacity_(capacity > 0 ? capacity : 1),
          head_(0),
          tail_(0),
          count_(0),
          policy_(policy) {
        data_ = new T[capacity_];
    }

    ~CircularQueue() {
        delete[] data_;
        data_ = nullptr;
    }

    CircularQueue(const CircularQueue&) = delete;
    CircularQueue& operator=(const CircularQueue&) = delete;

    /// Returns true if an older item was overwritten.
    bool enqueue(const T& value) {
        bool overwrote = false;
        if (full()) {
            if (policy_ == FullPolicy::RejectOnFull) {
                throw std::overflow_error("CircularQueue overflow");
            }
            head_ = (head_ + 1) % capacity_;
            --count_;
            overwrote = true;
        }
        data_[tail_] = value;
        tail_ = (tail_ + 1) % capacity_;
        ++count_;
        return overwrote;
    }

    T dequeue() {
        if (empty()) {
            throw std::underflow_error("CircularQueue underflow");
        }
        T val = std::move(data_[head_]);
        head_ = (head_ + 1) % capacity_;
        --count_;
        return val;
    }

    const T& peek() const {
        if (empty()) {
            throw std::underflow_error("CircularQueue peek on empty queue");
        }
        return data_[head_];
    }

    std::vector<T> snapshot() const {
        std::vector<T> out;
        out.reserve(count_);
        for (size_t i = 0; i < count_; ++i) {
            out.push_back(data_[(head_ + i) % capacity_]);
        }
        return out;
    }

    void clear() noexcept {
        head_ = 0;
        tail_ = 0;
        count_ = 0;
    }

    bool empty() const noexcept { return count_ == 0; }
    bool full() const noexcept { return count_ == capacity_; }
    size_t size() const noexcept { return count_; }
    size_t capacity() const noexcept { return capacity_; }
    size_t head_index() const noexcept { return head_; }
    size_t tail_index() const noexcept { return tail_; }

private:
    T* data_;
    size_t capacity_;
    size_t head_;
    size_t tail_;
    size_t count_;
    FullPolicy policy_;
};

}  // namespace xclone::dsa

#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit I: Custom 1D Dynamic Array ADT.
 *
 * Manages contiguous heap memory manually (new[] / delete[]), supporting
 * dynamic capacity doubling, bounds-checked access, insertion, deletion,
 * linear search, and traversal.
 */
template <typename T>
class DynamicArray {
public:
    explicit DynamicArray(size_t initial_capacity = 8)
        : data_(nullptr), size_(0), capacity_(initial_capacity > 0 ? initial_capacity : 1) {
        data_ = new T[capacity_];
    }

    ~DynamicArray() {
        delete[] data_;
        data_ = nullptr;
    }

    DynamicArray(const DynamicArray& other)
        : data_(new T[other.capacity_]), size_(other.size_), capacity_(other.capacity_) {
        for (size_t i = 0; i < size_; ++i) {
            data_[i] = other.data_[i];
        }
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this == &other) {
            return *this;
        }
        T* fresh = new T[other.capacity_];
        for (size_t i = 0; i < other.size_; ++i) {
            fresh[i] = other.data_[i];
        }
        delete[] data_;
        data_ = fresh;
        size_ = other.size_;
        capacity_ = other.capacity_;
        return *this;
    }

    DynamicArray(DynamicArray&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    DynamicArray& operator=(DynamicArray&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        delete[] data_;
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
        return *this;
    }

    /// Appends an element at the end. Amortized O(1), worst-case O(n) on resize.
    void push_back(const T& value) {
        ensure_capacity(size_ + 1);
        data_[size_++] = value;
    }

    void push_back(T&& value) {
        ensure_capacity(size_ + 1);
        data_[size_++] = std::move(value);
    }

    /// Inserts an element at index [0..size_], shifting right. O(n).
    void insert_at(size_t index, const T& value) {
        if (index > size_) {
            throw std::out_of_range("DynamicArray::insert_at index out of bounds");
        }
        ensure_capacity(size_ + 1);
        for (size_t i = size_; i > index; --i) {
            data_[i] = std::move(data_[i - 1]);
        }
        data_[index] = value;
        ++size_;
    }

    /// Removes the element at index [0..size_-1], shifting left. O(n).
    void remove_at(size_t index) {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray::remove_at index out of bounds");
        }
        for (size_t i = index; i + 1 < size_; ++i) {
            data_[i] = std::move(data_[i + 1]);
        }
        --size_;
    }

    void pop_back() {
        if (size_ == 0) {
            throw std::underflow_error("DynamicArray::pop_back on empty array");
        }
        --size_;
    }

    /// Bounds-checked element access. O(1).
    T& at(size_t index) {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray::at index out of bounds");
        }
        return data_[index];
    }

    const T& at(size_t index) const {
        if (index >= size_) {
            throw std::out_of_range("DynamicArray::at index out of bounds");
        }
        return data_[index];
    }

    T& operator[](size_t index) { return at(index); }
    const T& operator[](size_t index) const { return at(index); }

    /// Linear search returning index or npos (-1 equivalent via size_t max). O(n).
    template <typename Predicate>
    size_t find_index_if(Predicate&& pred) const {
        for (size_t i = 0; i < size_; ++i) {
            if (pred(data_[i])) {
                return i;
            }
        }
        return npos;
    }

    template <typename Visitor>
    void traverse(Visitor&& visitor) const {
        for (size_t i = 0; i < size_; ++i) {
            visitor(data_[i]);
        }
    }

    void clear() noexcept { size_ = 0; }

    size_t size() const noexcept { return size_; }
    size_t capacity() const noexcept { return capacity_; }
    bool empty() const noexcept { return size_ == 0; }

    T* raw_data() noexcept { return data_; }
    const T* raw_data() const noexcept { return data_; }

    static constexpr size_t npos = static_cast<size_t>(-1);

private:
    T* data_;
    size_t size_;
    size_t capacity_;

    void ensure_capacity(size_t min_capacity) {
        if (min_capacity <= capacity_) {
            return;
        }
        size_t new_cap = capacity_ == 0 ? 4 : capacity_ * 2;
        if (new_cap < min_capacity) {
            new_cap = min_capacity;
        }
        T* fresh = new T[new_cap];
        for (size_t i = 0; i < size_; ++i) {
            fresh[i] = std::move(data_[i]);
        }
        delete[] data_;
        data_ = fresh;
        capacity_ = new_cap;
    }
};

}  // namespace xclone::dsa

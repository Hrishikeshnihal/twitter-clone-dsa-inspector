#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace xclone::dsa {

/**
 * @brief Unit V: Double-Ended Queue (Deque) ADT using a doubly linked node chain.
 *
 * Used for recent search history, supporting O(1) insertion and deletion at both ends.
 */
template <typename T>
class Deque {
private:
    struct Node {
        T data;
        Node* prev = nullptr;
        Node* next = nullptr;

        explicit Node(T val) : data(std::move(val)), prev(nullptr), next(nullptr) {}
    };

public:
    Deque() = default;
    ~Deque() { clear(); }

    Deque(const Deque&) = delete;
    Deque& operator=(const Deque&) = delete;

    void push_front(const T& value) {
        Node* node = new Node(value);
        node->next = front_;
        if (front_ != nullptr) {
            front_->prev = node;
        } else {
            back_ = node;
        }
        front_ = node;
        ++size_;
    }

    void push_back(const T& value) {
        Node* node = new Node(value);
        node->prev = back_;
        if (back_ != nullptr) {
            back_->next = node;
        } else {
            front_ = node;
        }
        back_ = node;
        ++size_;
    }

    T pop_front() {
        if (empty()) {
            throw std::underflow_error("Deque::pop_front underflow");
        }
        Node* victim = front_;
        T val = std::move(victim->data);
        front_ = victim->next;
        if (front_ != nullptr) {
            front_->prev = nullptr;
        } else {
            back_ = nullptr;
        }
        delete victim;
        --size_;
        return val;
    }

    T pop_back() {
        if (empty()) {
            throw std::underflow_error("Deque::pop_back underflow");
        }
        Node* victim = back_;
        T val = std::move(victim->data);
        back_ = victim->prev;
        if (back_ != nullptr) {
            back_->next = nullptr;
        } else {
            front_ = nullptr;
        }
        delete victim;
        --size_;
        return val;
    }

    const T& peek_front() const {
        if (empty()) {
            throw std::underflow_error("Deque::peek_front on empty deque");
        }
        return front_->data;
    }

    const T& peek_back() const {
        if (empty()) {
            throw std::underflow_error("Deque::peek_back on empty deque");
        }
        return back_->data;
    }

    template <typename Predicate>
    bool remove_first_if(Predicate&& pred) {
        Node* curr = front_;
        while (curr != nullptr) {
            if (pred(curr->data)) {
                if (curr->prev != nullptr) {
                    curr->prev->next = curr->next;
                } else {
                    front_ = curr->next;
                }
                if (curr->next != nullptr) {
                    curr->next->prev = curr->prev;
                } else {
                    back_ = curr->prev;
                }
                delete curr;
                --size_;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    std::vector<T> to_vector() const {
        std::vector<T> out;
        out.reserve(size_);
        Node* curr = front_;
        while (curr != nullptr) {
            out.push_back(curr->data);
            curr = curr->next;
        }
        return out;
    }

    void clear() noexcept {
        Node* curr = front_;
        while (curr != nullptr) {
            Node* next = curr->next;
            delete curr;
            curr = next;
        }
        front_ = nullptr;
        back_ = nullptr;
        size_ = 0;
    }

    bool empty() const noexcept { return size_ == 0; }
    size_t size() const noexcept { return size_; }

private:
    Node* front_ = nullptr;
    Node* back_ = nullptr;
    size_t size_ = 0;
};

}  // namespace xclone::dsa

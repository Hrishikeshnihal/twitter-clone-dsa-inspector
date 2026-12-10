#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit V: Linked-List-Based FIFO Queue ADT.
 *
 * Used for pending direct-message delivery events (decoupled from conversation history).
 */
template <typename T>
class LinkedQueue {
private:
    struct Node {
        T data;
        Node* next = nullptr;

        explicit Node(T val) : data(std::move(val)), next(nullptr) {}
    };

public:
    LinkedQueue() = default;
    ~LinkedQueue() { clear(); }

    LinkedQueue(const LinkedQueue&) = delete;
    LinkedQueue& operator=(const LinkedQueue&) = delete;

    void enqueue(const T& value) {
        Node* node = new Node(value);
        if (rear_ == nullptr) {
            front_ = node;
            rear_ = node;
        } else {
            rear_->next = node;
            rear_ = node;
        }
        ++size_;
    }

    T dequeue() {
        if (empty()) {
            throw std::underflow_error("LinkedQueue underflow");
        }
        Node* victim = front_;
        T val = std::move(victim->data);
        front_ = victim->next;
        if (front_ == nullptr) {
            rear_ = nullptr;
        }
        delete victim;
        --size_;
        return val;
    }

    const T& peek() const {
        if (empty()) {
            throw std::underflow_error("LinkedQueue peek on empty queue");
        }
        return front_->data;
    }

    void clear() noexcept {
        Node* curr = front_;
        while (curr != nullptr) {
            Node* next = curr->next;
            delete curr;
            curr = next;
        }
        front_ = nullptr;
        rear_ = nullptr;
        size_ = 0;
    }

    bool empty() const noexcept { return size_ == 0; }
    size_t size() const noexcept { return size_; }

private:
    Node* front_ = nullptr;
    Node* rear_ = nullptr;
    size_t size_ = 0;
};

}  // namespace xclone::dsa

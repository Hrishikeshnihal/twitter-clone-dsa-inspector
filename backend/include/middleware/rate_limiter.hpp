#pragma once

#include "../structures/hashing/hash_table_chaining.hpp"
#include "../structures/queues/circular_queue.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>

namespace xclone::middleware {

/**
 * @brief Thread-safe per-key sliding-window rate limiter backed by custom HashTableChaining & CircularQueue.
 */
class RateLimiter {
public:
    RateLimiter(size_t max_requests, int64_t window_seconds)
        : max_requests_(max_requests), window_ms_(window_seconds * 1000LL) {}

    ~RateLimiter() {
        buckets_.for_each([](const std::string&, dsa::CircularQueue<int64_t>* q) { delete q; });
    }

    bool allow(const std::string& key) {
        std::lock_guard<std::mutex> lk(mutex_);
        const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count();
        dsa::CircularQueue<int64_t>** q_ptr = buckets_.find(key);
        dsa::CircularQueue<int64_t>* q = nullptr;
        if (q_ptr == nullptr || *q_ptr == nullptr) {
            q = new dsa::CircularQueue<int64_t>(
                max_requests_, dsa::CircularQueue<int64_t>::FullPolicy::OverwriteOldest);
            buckets_.insert_or_assign(key, q);
        } else {
            q = *q_ptr;
        }

        while (!q->empty() && (now_ms - q->peek()) > window_ms_) {
            (void)q->dequeue();
        }
        if (q->size() >= max_requests_) {
            return false;
        }
        q->enqueue(now_ms);
        return true;
    }

private:
    size_t max_requests_;
    int64_t window_ms_;
    std::mutex mutex_;
    dsa::HashTableChaining<std::string, dsa::CircularQueue<int64_t>*> buckets_;
};

}  // namespace xclone::middleware

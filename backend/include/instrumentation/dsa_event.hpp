#pragma once

#include "../structures/queues/circular_queue.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace xclone::instrumentation {

inline std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

struct DsaEvent {
    uint64_t seq = 0;
    std::string syllabus_unit;
    std::string structure_name;
    std::string operation;
    std::string algorithm;
    size_t nodes_visited = 0;
    size_t comparisons = 0;
    size_t swaps = 0;
    size_t pointer_changes = 0;
    size_t hash_collisions = 0;
    size_t queue_position = 0;
    size_t stack_size = 0;
    std::string tree_traversal_order;
    size_t structure_size = 0;
    int64_t duration_ns = 0;
    std::string time_complexity;
    std::string space_complexity;
    std::string snapshot_before;
    std::string snapshot_after;
    std::string summary;
    uint64_t operation_id = 0;
    std::string user_action;
    std::string sanitized_input;
    std::string steps_json;
    std::string state_before_json;
    std::string state_after_json;
    std::string result_summary;
    std::string plain_explanation;
    bool is_interactive = true;
    std::string actor_handle;
};

/**
 * @brief Thread-safe bounded instrumentation hub backed by a custom CircularQueue.
 *
 * Never fabricates timings or counts; uses std::chrono::steady_clock.
 */
class InstrumentationRecorder {
public:
    using EventCallback = std::function<void(const DsaEvent&)>;

    explicit InstrumentationRecorder(size_t capacity = 256)
        : buffer_(capacity, dsa::CircularQueue<DsaEvent>::FullPolicy::OverwriteOldest) {}

    void set_on_record(EventCallback cb) {
        std::lock_guard<std::mutex> lk(mutex_);
        on_record_ = std::move(cb);
    }

    static void set_thread_actor_handle(const std::string& handle) {
        tls_actor_handle() = handle;
    }

    static void clear_thread_actor_handle() {
        tls_actor_handle().clear();
    }

    void begin_tx() {
        auto& stack = tls_tx_buffer();
        stack.active = true;
        stack.events.clear();
        stack.pending_op_id = 0;
    }

    void commit_tx() {
        auto& stack = tls_tx_buffer();
        if (!stack.active) return;
        std::vector<DsaEvent> to_publish = std::move(stack.events);
        stack.events.clear();
        stack.active = false;
        stack.pending_op_id = 0;
        for (auto& ev : to_publish) {
            publish_immediate(std::move(ev));
        }
    }

    void rollback_tx() {
        auto& stack = tls_tx_buffer();
        stack.events.clear();
        stack.active = false;
        stack.pending_op_id = 0;
    }

    uint64_t record(DsaEvent ev) {
        if (ev.actor_handle.empty() && !tls_actor_handle().empty()) {
            ev.actor_handle = tls_actor_handle();
        }
        auto& stack = tls_tx_buffer();
        if (stack.active) {
            if (ev.operation_id == 0) {
                if (stack.pending_op_id == 0) {
                    std::lock_guard<std::mutex> lk(mutex_);
                    stack.pending_op_id = ++next_op_id_;
                }
                ev.operation_id = stack.pending_op_id;
            }
            const uint64_t op_id = ev.operation_id;
            stack.events.push_back(std::move(ev));
            return op_id;
        }
        return publish_immediate(std::move(ev));
    }

    std::vector<DsaEvent> recent_events() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return buffer_.snapshot();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return buffer_.size();
    }

    size_t capacity() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return buffer_.capacity();
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mutex_);
        buffer_.clear();
    }

private:
    struct ThreadTxBuffer {
        bool active = false;
        uint64_t pending_op_id = 0;
        std::vector<DsaEvent> events;
    };

    static ThreadTxBuffer& tls_tx_buffer() {
        thread_local ThreadTxBuffer buf;
        return buf;
    }

    static std::string& tls_actor_handle() {
        thread_local std::string handle;
        return handle;
    }

    uint64_t publish_immediate(DsaEvent ev) {
        EventCallback cb;
        {
            std::lock_guard<std::mutex> lk(mutex_);
            ev.seq = ++seq_;
            if (ev.operation_id == 0) {
                ev.operation_id = ++next_op_id_;
            }
            buffer_.enqueue(ev);
            cb = on_record_;
        }
        if (cb) {
            cb(ev);
        }
        return ev.operation_id;
    }

    mutable std::mutex mutex_;
    dsa::CircularQueue<DsaEvent> buffer_;
    uint64_t seq_ = 0;
    uint64_t next_op_id_ = 0;
    EventCallback on_record_;
};

class ScopedNanoTimer {
public:
    ScopedNanoTimer() : start_(std::chrono::steady_clock::now()) {}

    int64_t elapsed_ns() const {
        const auto end = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(end - start_).count();
    }

private:
    std::chrono::steady_clock::time_point start_;
};

}  // namespace xclone::instrumentation

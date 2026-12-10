#pragma once

#include "hash_table_chaining.hpp"

#include <cstddef>
#include <utility>

namespace xclone::dsa {

/**
 * @brief Unit II: Custom Hash Table using Open Addressing (Linear Probing).
 *
 * Uses explicit SlotState::Empty, SlotState::Occupied, and SlotState::Deleted
 * (tombstone) markers so probe chains remain valid after deletions.
 */
template <typename K, typename V>
class HashTableLinearProbing {
public:
    enum class SlotState { Empty, Occupied, Deleted };

private:
    struct Slot {
        K key{};
        V value{};
        SlotState state = SlotState::Empty;
    };

public:
    explicit HashTableLinearProbing(size_t initial_capacity = 16)
        : capacity_(initial_capacity > 0 ? initial_capacity : 16), size_(0), tombstones_(0) {
        slots_ = new Slot[capacity_];
    }

    ~HashTableLinearProbing() {
        delete[] slots_;
        slots_ = nullptr;
    }

    HashTableLinearProbing(const HashTableLinearProbing&) = delete;
    HashTableLinearProbing& operator=(const HashTableLinearProbing&) = delete;

    bool insert_or_assign(const K& key, const V& value, HashStats* stats = nullptr) {
        if (static_cast<double>(size_ + tombstones_ + 1) / static_cast<double>(capacity_) >= kMaxLoadFactor) {
            rehash(capacity_ * 2, stats);
        }

        const size_t start = CustomHash::hash_key(key) % capacity_;
        size_t first_deleted = kNpos;

        for (size_t step = 0; step < capacity_; ++step) {
            const size_t idx = (start + step) % capacity_;
            if (stats != nullptr) {
                ++stats->probes;
            }
            Slot& s = slots_[idx];
            if (s.state == SlotState::Occupied) {
                if (s.key == key) {
                    s.value = value;
                    return false;
                }
                if (step == 0 && stats != nullptr) {
                    ++stats->collisions;
                }
            } else if (s.state == SlotState::Deleted) {
                if (first_deleted == kNpos) {
                    first_deleted = idx;
                }
            } else {
                const size_t target = (first_deleted != kNpos) ? first_deleted : idx;
                if (slots_[target].state == SlotState::Deleted) {
                    --tombstones_;
                }
                slots_[target].key = key;
                slots_[target].value = value;
                slots_[target].state = SlotState::Occupied;
                ++size_;
                return true;
            }
        }

        if (first_deleted != kNpos) {
            --tombstones_;
            slots_[first_deleted].key = key;
            slots_[first_deleted].value = value;
            slots_[first_deleted].state = SlotState::Occupied;
            ++size_;
            return true;
        }
        return false;
    }

    V* find(const K& key, HashStats* stats = nullptr) {
        const size_t start = CustomHash::hash_key(key) % capacity_;
        for (size_t step = 0; step < capacity_; ++step) {
            const size_t idx = (start + step) % capacity_;
            if (stats != nullptr) {
                ++stats->probes;
            }
            Slot& s = slots_[idx];
            if (s.state == SlotState::Empty) {
                return nullptr;
            }
            if (s.state == SlotState::Occupied && s.key == key) {
                return &s.value;
            }
        }
        return nullptr;
    }

    const V* find(const K& key, HashStats* stats = nullptr) const {
        const size_t start = CustomHash::hash_key(key) % capacity_;
        for (size_t step = 0; step < capacity_; ++step) {
            const size_t idx = (start + step) % capacity_;
            if (stats != nullptr) {
                ++stats->probes;
            }
            const Slot& s = slots_[idx];
            if (s.state == SlotState::Empty) {
                return nullptr;
            }
            if (s.state == SlotState::Occupied && s.key == key) {
                return &s.value;
            }
        }
        return nullptr;
    }

    bool remove(const K& key, HashStats* stats = nullptr) {
        const size_t start = CustomHash::hash_key(key) % capacity_;
        for (size_t step = 0; step < capacity_; ++step) {
            const size_t idx = (start + step) % capacity_;
            if (stats != nullptr) {
                ++stats->probes;
            }
            Slot& s = slots_[idx];
            if (s.state == SlotState::Empty) {
                return false;
            }
            if (s.state == SlotState::Occupied && s.key == key) {
                s.state = SlotState::Deleted;
                s.key = K{};
                s.value = V{};
                --size_;
                ++tombstones_;
                return true;
            }
        }
        return false;
    }

    double load_factor() const noexcept {
        return capacity_ == 0 ? 0.0 : static_cast<double>(size_) / static_cast<double>(capacity_);
    }

    size_t size() const noexcept { return size_; }
    size_t capacity() const noexcept { return capacity_; }
    size_t tombstones() const noexcept { return tombstones_; }
    bool empty() const noexcept { return size_ == 0; }

private:
    static constexpr double kMaxLoadFactor = 0.65;
    static constexpr size_t kNpos = static_cast<size_t>(-1);

    Slot* slots_;
    size_t capacity_;
    size_t size_;
    size_t tombstones_;

    void rehash(size_t new_capacity, HashStats* stats) {
        Slot* old_slots = slots_;
        const size_t old_cap = capacity_;

        slots_ = new Slot[new_capacity];
        capacity_ = new_capacity;
        size_ = 0;
        tombstones_ = 0;

        for (size_t i = 0; i < old_cap; ++i) {
            if (old_slots[i].state == SlotState::Occupied) {
                insert_or_assign(old_slots[i].key, old_slots[i].value, nullptr);
            }
        }
        delete[] old_slots;
        if (stats != nullptr) {
            ++stats->rehashes;
        }
    }
};

}  // namespace xclone::dsa

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace xclone::dsa {

/// Custom FNV-1a / polynomial hash helpers (no std::hash / std::unordered_map).
struct CustomHash {
    static size_t hash_key(const std::string& s) noexcept {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return static_cast<size_t>(h);
    }

    static size_t hash_key(int64_t v) noexcept {
        uint64_t x = static_cast<uint64_t>(v);
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        x = x ^ (x >> 31);
        return static_cast<size_t>(x);
    }

    static size_t hash_key(uint64_t x) noexcept {
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        x = x ^ (x >> 31);
        return static_cast<size_t>(x);
    }
};

struct HashStats {
    size_t collisions = 0;
    size_t probes = 0;
    size_t rehashes = 0;
};

struct BucketInspectInfo {
    size_t bucket_index = 0;
    size_t bucket_count = 0;
    size_t chain_length = 0;
    bool found = false;
    std::vector<std::string> chain_keys;
};

/**
 * @brief Unit II: Custom Hash Table using Separate Chaining.
 *
 * Supports insert, search, update, delete, load-factor monitoring,
 * and automatic rehashing when load_factor > 0.75.
 */
template <typename K, typename V>
class HashTableChaining {
private:
    struct EntryNode {
        K key;
        V value;
        EntryNode* next = nullptr;

        EntryNode(K k, V v, EntryNode* n)
            : key(std::move(k)), value(std::move(v)), next(n) {}
    };

public:
    explicit HashTableChaining(size_t initial_buckets = 16)
        : bucket_count_(initial_buckets > 0 ? initial_buckets : 16), size_(0) {
        buckets_ = new EntryNode*[bucket_count_]();
    }

    ~HashTableChaining() {
        clear();
        delete[] buckets_;
        buckets_ = nullptr;
    }

    HashTableChaining(const HashTableChaining&) = delete;
    HashTableChaining& operator=(const HashTableChaining&) = delete;

    /// Inserts or updates a key-value pair. Returns true if newly inserted, false if updated.
    bool insert_or_assign(const K& key, const V& value, HashStats* stats = nullptr) {
        if (load_factor() >= kMaxLoadFactor) {
            rehash(bucket_count_ * 2, stats);
        }
        const size_t idx = bucket_index(key, bucket_count_);
        EntryNode* curr = buckets_[idx];
        if (curr != nullptr && stats != nullptr) {
            ++stats->collisions;
        }
        while (curr != nullptr) {
            if (stats != nullptr) {
                ++stats->probes;
            }
            if (curr->key == key) {
                curr->value = value;
                return false;
            }
            curr = curr->next;
        }
        buckets_[idx] = new EntryNode(key, value, buckets_[idx]);
        ++size_;
        return true;
    }

    /// Inserts only if key is absent. Returns false on duplicate key.
    bool insert_unique(const K& key, const V& value, HashStats* stats = nullptr) {
        if (contains(key, stats)) {
            return false;
        }
        return insert_or_assign(key, value, stats);
    }

    V* find(const K& key, HashStats* stats = nullptr) {
        const size_t idx = bucket_index(key, bucket_count_);
        EntryNode* curr = buckets_[idx];
        while (curr != nullptr) {
            if (stats != nullptr) {
                ++stats->probes;
            }
            if (curr->key == key) {
                return &curr->value;
            }
            curr = curr->next;
        }
        return nullptr;
    }

    const V* find(const K& key, HashStats* stats = nullptr) const {
        const size_t idx = bucket_index(key, bucket_count_);
        EntryNode* curr = buckets_[idx];
        while (curr != nullptr) {
            if (stats != nullptr) {
                ++stats->probes;
            }
            if (curr->key == key) {
                return &curr->value;
            }
            curr = curr->next;
        }
        return nullptr;
    }

    bool contains(const K& key, HashStats* stats = nullptr) const {
        return find(key, stats) != nullptr;
    }

    bool remove(const K& key, HashStats* stats = nullptr) {
        const size_t idx = bucket_index(key, bucket_count_);
        EntryNode* curr = buckets_[idx];
        EntryNode* prev = nullptr;
        while (curr != nullptr) {
            if (stats != nullptr) {
                ++stats->probes;
            }
            if (curr->key == key) {
                if (prev == nullptr) {
                    buckets_[idx] = curr->next;
                } else {
                    prev->next = curr->next;
                }
                delete curr;
                --size_;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    void clear() noexcept {
        for (size_t i = 0; i < bucket_count_; ++i) {
            EntryNode* curr = buckets_[i];
            while (curr != nullptr) {
                EntryNode* next = curr->next;
                delete curr;
                curr = next;
            }
            buckets_[i] = nullptr;
        }
        size_ = 0;
    }

    template <typename Visitor>
    void for_each(Visitor&& visitor) const {
        for (size_t i = 0; i < bucket_count_; ++i) {
            EntryNode* curr = buckets_[i];
            while (curr != nullptr) {
                visitor(curr->key, curr->value);
                curr = curr->next;
            }
        }
    }

    double load_factor() const noexcept {
        return bucket_count_ == 0 ? 0.0 : static_cast<double>(size_) / static_cast<double>(bucket_count_);
    }

    size_t size() const noexcept { return size_; }
    size_t bucket_count() const noexcept { return bucket_count_; }
    bool empty() const noexcept { return size_ == 0; }

    BucketInspectInfo inspect_bucket(const K& key, size_t max_chain = 6) const {
        BucketInspectInfo info;
        info.bucket_count = bucket_count_;
        info.bucket_index = bucket_index(key, bucket_count_);
        const EntryNode* curr = buckets_[info.bucket_index];
        while (curr != nullptr) {
            ++info.chain_length;
            if (curr->key == key) {
                info.found = true;
            }
            if (info.chain_keys.size() < max_chain) {
                if constexpr (std::is_same_v<K, std::string>) {
                    info.chain_keys.push_back(curr->key);
                } else {
                    info.chain_keys.push_back(std::to_string(curr->key));
                }
            }
            curr = curr->next;
        }
        return info;
    }

private:
    static constexpr double kMaxLoadFactor = 0.75;

    EntryNode** buckets_;
    size_t bucket_count_;
    size_t size_;

    static size_t bucket_index(const K& key, size_t mod) noexcept {
        return CustomHash::hash_key(key) % mod;
    }

    void rehash(size_t new_bucket_count, HashStats* stats) {
        EntryNode** new_buckets = new EntryNode*[new_bucket_count]();
        for (size_t i = 0; i < bucket_count_; ++i) {
            EntryNode* curr = buckets_[i];
            while (curr != nullptr) {
                EntryNode* next = curr->next;
                const size_t new_idx = bucket_index(curr->key, new_bucket_count);
                curr->next = new_buckets[new_idx];
                new_buckets[new_idx] = curr;
                curr = next;
            }
        }
        delete[] buckets_;
        buckets_ = new_buckets;
        bucket_count_ = new_bucket_count;
        if (stats != nullptr) {
            ++stats->rehashes;
        }
    }
};

}  // namespace xclone::dsa

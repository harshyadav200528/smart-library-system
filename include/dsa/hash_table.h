#pragma once
// Hash Table — separate chaining with dynamic rehashing.
// Used by the library to map ISBN -> book index for O(1) average-case search.
// insert/find/erase: O(1) average, O(n) worst case (degenerate hashing).

#include <functional>
#include <list>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename K, typename V>
class HashTable {
public:
    explicit HashTable(size_t initialBuckets = 64) : buckets_(initialBuckets) {}

    void insert(const K& key, const V& value) {
        if (loadFactor() > 0.75) rehash(buckets_.size() * 2);
        auto& bucket = buckets_[bucketIndex(key)];
        for (auto& kv : bucket) {
            if (kv.first == key) {
                kv.second = value;  // replace
                return;
            }
        }
        bucket.emplace_back(key, value);
        ++size_;
    }

    bool find(const K& key, V& out) const {
        const auto& bucket = buckets_[bucketIndex(key)];
        for (const auto& kv : bucket) {
            if (kv.first == key) {
                out = kv.second;
                return true;
            }
        }
        return false;
    }

    bool contains(const K& key) const {
        V tmp;
        return find(key, tmp);
    }

    bool erase(const K& key) {
        auto& bucket = buckets_[bucketIndex(key)];
        for (auto it = bucket.begin(); it != bucket.end(); ++it) {
            if (it->first == key) {
                bucket.erase(it);
                --size_;
                return true;
            }
        }
        return false;
    }

    std::vector<std::pair<K, V>> entries() const {
        std::vector<std::pair<K, V>> out;
        out.reserve(size_);
        for (const auto& bucket : buckets_)
            for (const auto& kv : bucket) out.push_back(kv);
        return out;
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    double loadFactor() const {
        return buckets_.empty() ? 0.0
                                : static_cast<double>(size_) / buckets_.size();
    }

    void clear() {
        buckets_.clear();
        buckets_.resize(64);
        size_ = 0;
    }

private:
    std::vector<std::list<std::pair<K, V>>> buckets_;
    size_t size_ = 0;

    size_t bucketIndex(const K& key) const {
        return std::hash<K>{}(key) % buckets_.size();
    }

    void rehash(size_t newBucketCount) {
        std::vector<std::list<std::pair<K, V>>> next(newBucketCount);
        for (auto& bucket : buckets_) {
            for (auto& kv : bucket) {
                size_t idx = std::hash<K>{}(kv.first) % newBucketCount;
                next[idx].push_back(std::move(kv));
            }
        }
        buckets_.swap(next);
    }
};

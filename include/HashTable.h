// HashTable.h
//
// Contributors:
//   Project 4: Long Huynh (Addition 4: patient history hash table)
//
// A hash table with separate chaining, written for Project 4 to hold every
// patient's visit history. History lookups are always exact ("find this
// person"), never "everyone between A and B", so we do not need the sorted
// order a B-Tree keeps; a hash table finds a key in O(1) expected time.
//
// How it works:
//   - buckets_ is a vector of buckets; each bucket is a small vector (the
//     "chain") of key/value slots whose keys hashed to that bucket.
//   - find/insert/erase hash the key, pick bucket hash % bucketCount, and
//     compare keys only inside that one chain.
//   - When size / bucketCount would go over kMaxLoadFactor (0.75), the bucket
//     array doubles and every slot is moved to its new bucket (rehash), so the
//     chains stay short as the table grows.
//
// References and pointers returned by find/getOrInsert stay valid until the
// next insert (a rehash moves the slots), the same rule as std::unordered_map
// iterators.
#pragma once

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

template <typename Key, typename Value, typename Hash = std::hash<Key>>
class HashTable {
public:
    static constexpr double kMaxLoadFactor = 0.75;
    static constexpr std::size_t kInitialBuckets = 16;

    explicit HashTable(std::size_t buckets = kInitialBuckets, Hash hash = Hash())
        : buckets_(buckets < 1 ? 1 : buckets), hash_(std::move(hash)) {}

    // Returns the value stored under key, or nullptr. If compared is given it
    // receives how many keys were compared (the length of the chain searched,
    // up to the match), which the GUI shows next to a lookup.
    Value* find(const Key& key, int* compared = nullptr) {
        return const_cast<Value*>(static_cast<const HashTable*>(this)->find(key, compared));
    }
    const Value* find(const Key& key, int* compared = nullptr) const {
        int n = 0;
        for (const Slot& s : buckets_[indexFor(key)]) {
            ++n;
            if (s.key == key) {
                if (compared) *compared = n;
                return &s.value;
            }
        }
        if (compared) *compared = n;
        return nullptr;
    }

    bool contains(const Key& key) const { return find(key) != nullptr; }

    // Adds key -> value. Returns false (and leaves the old value) if the key exists.
    bool insert(const Key& key, Value value) {
        if (contains(key)) return false;
        growIfNeeded();
        buckets_[indexFor(key)].push_back(Slot{key, std::move(value)});
        ++size_;
        return true;
    }

    // Returns the value for key, adding a default-constructed one first if
    // the key is new (like std::unordered_map::operator[]).
    Value& getOrInsert(const Key& key) {
        if (Value* v = find(key)) return *v;
        growIfNeeded();
        auto& chain = buckets_[indexFor(key)];
        chain.push_back(Slot{key, Value()});
        ++size_;
        return chain.back().value;
    }

    // The key as it is stored in the table, for a key that compares equal to
    // it (nullptr if absent). Equal keys can still differ in fields that ==
    // ignores, such as a person's age.
    const Key* storedKey(const Key& key) const {
        for (const Slot& s : buckets_[indexFor(key)])
            if (s.key == key) return &s.key;
        return nullptr;
    }

    // Replaces the stored key with an equal key that has newer details (for
    // example the same person a year older). Equal keys hash the same, so the
    // entry stays in its bucket. Returns false if the key is not there.
    bool refreshKey(const Key& key) {
        for (Slot& s : buckets_[indexFor(key)])
            if (s.key == key) {
                s.key = key;
                return true;
            }
        return false;
    }

    // Removes key. Returns false if it was not there.
    bool erase(const Key& key) {
        auto& chain = buckets_[indexFor(key)];
        for (std::size_t i = 0; i < chain.size(); ++i) {
            if (chain[i].key == key) {
                // Order inside a chain does not matter: swap with the last slot and drop it.
                if (i + 1 != chain.size()) chain[i] = std::move(chain.back());
                chain.pop_back();
                --size_;
                return true;
            }
        }
        return false;
    }

    // Calls fn(key, value) for every entry, in no particular order.
    template <typename Fn>
    void forEach(Fn&& fn) const {
        for (const auto& chain : buckets_)
            for (const Slot& s : chain) fn(s.key, s.value);
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    std::size_t bucketCount() const { return buckets_.size(); }
    double loadFactor() const { return static_cast<double>(size_) / static_cast<double>(buckets_.size()); }

    // Statistics for the GUI and the tests.
    std::size_t longestChain() const {
        std::size_t m = 0;
        for (const auto& chain : buckets_) m = chain.size() > m ? chain.size() : m;
        return m;
    }
    std::size_t usedBuckets() const {
        std::size_t n = 0;
        for (const auto& chain : buckets_) n += chain.empty() ? 0 : 1;
        return n;
    }
    std::size_t rehashCount() const { return rehashes_; }

private:
    struct Slot {
        Key key;
        Value value;
    };

    std::size_t indexFor(const Key& key) const { return hash_(key) % buckets_.size(); }

    void growIfNeeded() {
        if (static_cast<double>(size_ + 1) > kMaxLoadFactor * static_cast<double>(buckets_.size()))
            rehash(buckets_.size() * 2);
    }

    void rehash(std::size_t newCount) {
        std::vector<std::vector<Slot>> old(newCount);
        old.swap(buckets_);   // buckets_ is now the new, empty array
        for (auto& chain : old)
            for (Slot& s : chain) buckets_[indexFor(s.key)].push_back(std::move(s));
        ++rehashes_;
    }

    std::vector<std::vector<Slot>> buckets_;
    Hash hash_;
    std::size_t size_ = 0;
    std::size_t rehashes_ = 0;
};

#pragma once

#include <cstddef>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <list>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>

template <typename K, typename V>
class bimap {
    // Ensure K and V are distinct types so function overloads don't collide
    static_assert(!std::is_same_v<K, V>,
                  "Key and Value types must be distinct for overloaded lookups.");

  private:
    using PairType = std::pair<K, V>;
    using StorageType = std::list<PairType>;
    using Iterator = typename StorageType::iterator;

    // Custom hash and equality functors to hash/compare through pointers
    template <typename T>
    struct PtrHash {
        std::size_t operator()(const T* ptr) const { return std::hash<T>{}(*ptr); }
    };

    template <typename T>
    struct PtrEqual {
        bool operator()(const T* a, const T* b) const { return *a == *b; }
    };

    StorageType                                                     data_;
    std::unordered_map<const K*, Iterator, PtrHash<K>, PtrEqual<K>> left_map_;
    std::unordered_map<const V*, Iterator, PtrHash<V>, PtrEqual<V>> right_map_;

  public:
    // the lookup maps hold pointers into data_'s nodes, so copying would leave them dangling
    bimap(const bimap&) = delete;
    bimap& operator=(const bimap&) = delete;

    bimap(std::initializer_list<std::pair<K, V>> init) {
        // Pre-allocate hash buckets to avoid rehashing during bulk insert
        left_map_.reserve(init.size());
        right_map_.reserve(init.size());

        for (const auto& [k, v] : init) insert(k, v);
    }

  private:
    // --- Insertion ---
    void insert(const K& k, const V& v) {
        // Enforce 1-to-1 invariant
        if (left_map_.contains(&k) || right_map_.contains(&v)) return;
        data_.emplace_back(k, v);
        auto it = std::prev(data_.end());
        left_map_[&it->first] = it;
        right_map_[&it->second] = it;
    }

  public:
    // --- Overloaded Lookups (at) ---
    const V& at(const K& k) const {
        auto it = left_map_.find(&k);
        if (it == left_map_.end()) throw std::out_of_range("Bimap::at: key not found");
        return it->second->second;
    }

    const K& at(const V& v) const {
        auto it = right_map_.find(&v);
        if (it == right_map_.end()) throw std::out_of_range("Bimap::at: value not found");
        return it->second->first;
    }

    // --- Queries ---
    [[nodiscard]] bool contains(const K& k) const { return left_map_.contains(&k); }
};

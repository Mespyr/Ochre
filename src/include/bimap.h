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
    bimap() = default;
    // the lookup maps hold pointers into data_'s nodes, so copying would leave them dangling
    bimap(const bimap&) = delete;
    bimap& operator=(const bimap&) = delete;

    bimap(std::initializer_list<std::pair<K, V>> init) {
        // Pre-allocate hash buckets to avoid rehashing during bulk insert
        left_map_.reserve(init.size());
        right_map_.reserve(init.size());

        for (const auto& [k, v] : init) insert(k, v);
    }

    // --- Insertion ---
    bool insert(const K& k, const V& v) {
        if (contains(k) || contains(v)) return false;  // Enforce 1-to-1 invariant
        data_.emplace_back(k, v);
        auto it = std::prev(data_.end());
        left_map_[&it->first] = it;
        right_map_[&it->second] = it;
        return true;
    }

    // --- Overloaded Lookups (at) ---
    V& at(const K& k) {
        auto it = left_map_.find(&k);
        if (it == left_map_.end()) throw std::out_of_range("Bimap::at: key not found");
        return it->second->second;
    }

    const V& at(const K& k) const {
        auto it = left_map_.find(&k);
        if (it == left_map_.end()) throw std::out_of_range("Bimap::at: key not found");
        return it->second->second;
    }

    K& at(const V& v) {
        auto it = right_map_.find(&v);
        if (it == right_map_.end()) throw std::out_of_range("Bimap::at: value not found");
        return it->second->first;
    }

    const K& at(const V& v) const {
        auto it = right_map_.find(&v);
        if (it == right_map_.end()) throw std::out_of_range("Bimap::at: value not found");
        return it->second->first;
    }

    // --- Overloaded operator[] (Insert-if-missing, just like std::unordered_map) ---
    V& operator[](const K& k) {
        auto it = left_map_.find(&k);
        if (it != left_map_.end()) { return it->second->second; }
        // Insert with default-constructed V
        data_.emplace_back(k, V{});
        auto list_it = std::prev(data_.end());
        left_map_[&list_it->first] = list_it;
        right_map_[&list_it->second] = list_it;
        return list_it->second;
    }

    K& operator[](const V& v) {
        auto it = right_map_.find(&v);
        if (it != right_map_.end()) { return it->second->first; }
        // Insert with default-constructed K
        data_.emplace_back(K{}, v);
        auto list_it = std::prev(data_.end());
        left_map_[&list_it->first] = list_it;
        right_map_[&list_it->second] = list_it;
        return list_it->first;
    }

    // --- Overloaded Queries ---
    [[nodiscard]] bool contains(const K& k) const { return left_map_.contains(&k); }
    [[nodiscard]] bool contains(const V& v) const { return right_map_.contains(&v); }

    // --- Overloaded Erasure ---
    std::size_t erase(const K& k) {
        auto it = left_map_.find(&k);
        if (it == left_map_.end()) return 0;
        auto list_it = it->second;
        right_map_.erase(&list_it->second);
        left_map_.erase(it);
        data_.erase(list_it);
        return 1;
    }

    std::size_t erase(const V& v) {
        auto it = right_map_.find(&v);
        if (it == right_map_.end()) return 0;
        auto list_it = it->second;
        left_map_.erase(&list_it->first);
        right_map_.erase(it);
        data_.erase(list_it);
        return 1;
    }

    // --- Standard Container Helpers ---
    [[nodiscard]] std::size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return data_.empty(); }
    void                      clear() noexcept {
        left_map_.clear();
        right_map_.clear();
        data_.clear();
    }

    auto begin() { return data_.begin(); }
    auto end() { return data_.end(); }
    auto begin() const { return data_.begin(); }
    auto end() const { return data_.end(); }
};

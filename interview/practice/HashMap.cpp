#include <cstddef>
#include <functional>
#include <list>
#include <vector>
#include <cassert> 

template <typename K, typename V>
class HashMap {
    struct Entry {
        K key; 
        V value; 
    };

    std::vector<std::list<Entry>> buckets_; 
    std::size_t size_{0};
    
    static constexpr double MAX_LOAD_FACTOR = 1.0; 
    static constexpr std::size_t INITIAL_CAPACITY = 8; 

public: 
    HashMap(): buckets_(INITIAL_CAPACITY) {} 

    bool insert(const K& key, const V& value) {
        if(find(key)) return false; 

        if(((double)size_ + 1) / buckets_.size() > MAX_LOAD_FACTOR) {
            rehash(buckets_.size() * 2);
        }

        buckets_[index_for(buckets_.size(), key)].push_back(Entry{key, value}); 
        size_++; 
        return true; 
    }

    V* find(const K& key) {
        for(auto& entry : buckets_[index_for(buckets_.size(), key)]) {
            if(entry.key == key) return &entry.value; 
        }
        return nullptr; 
    }

    bool contains(const K& key) {
        return find(key) != nullptr; 
    }

    bool erase(const K& key) {
        std::list<Entry>& bucket = buckets_[index_for(buckets_.size(), key)]; 
        for(auto it = bucket.begin(); it != bucket.end(); ++it) {
            if(it->key == key) {
                bucket.erase(it);
                size_--;  
                return true; 
            }; 
        }
        return false; 
    }

    std::size_t size() const noexcept {
        return size_; 
    }

    [[nodiscard]] bool empty() const noexcept{
        return size_ == 0; 
    }

private: 
    std::size_t index_for(std::size_t new_capacity, const K& key) const {
        assert((new_capacity & (new_capacity - 1)) == 0); //requieres capacity power of two
        return (std::hash<K>{}(key) & (new_capacity - 1)); 
    }

    void rehash(std::size_t new_bucket_count) {
        std::vector<std::list<Entry>> new_buckets(new_bucket_count); 

        for(auto& bucket : buckets_) {
            for(auto& entry : bucket) {
                new_buckets[index_for(new_bucket_count, entry.key)].push_back(std::move(entry)); 
            }
        }

        buckets_ = std::move(new_buckets); 
    }
};
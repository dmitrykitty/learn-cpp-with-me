#include <atomic>
#include <bits/stdc++.h>
#include <exception>
#include <optional>

namespace before {
class PriceCache {

    std::unordered_map<std::string, double> prices_;
    std::mutex mtx_;
    char* scratch_;
    std::size_t scratch_size_;
    std::thread worker_;
    bool running_ = true;

public:
    explicit PriceCache(std::size_t n): scratch_(new char[n]), scratch_size_(n) {
        worker_ = std::thread([this] { poll_loop(); });
    }

    PriceCache(PriceCache&& o): prices_(std::move(o.prices_)), scratch_(o.scratch_), scratch_size_(o.scratch_size_) {}

    ~PriceCache() { running_ = false; delete scratch_; }

    double price(const std::string& sym) {          // called for every incoming order
        std::lock_guard<std::mutex>{mtx_};
        return prices_.at(sym);
    }

    void update(std::string sym, double px) {
        std::lock_guard<std::mutex> lk(mtx_);
        prices_[sym] = px;
    }

private:
    void poll_loop() {
        while (running_) {
            std::size_t n = read_feed(scratch_, scratch_size_);   // throws on disconnect
            apply(scratch_, n);                                   // calls update() per price
        }
    }

    std::size_t read_feed(char* buf, std::size_t cap);

    void apply(const char* buf, std::size_t n);
};

} //before


namespace after{
    class PriceCache {

    std::unordered_map<std::string, long> prices_;
    mutable std::mutex mtx_;
    std::vector<char> scratch_; 
    std::atomic<bool> running_ = true;
    std::thread worker_; //or use jthread from C++20 - no need of running flag -> 
    //std::stop_toket passed to poll_loop -> while !st.stop_requested()

public:
    explicit PriceCache(std::size_t n): scratch_(n) {
        worker_ = std::thread([this] { poll_loop(); });
    }

    //why not move? 
    //if someone has reference to this (in our case worker, callback), not-movable members(mutex, atomic, cond var)
    PriceCache(const PriceCache&) = delete; 
    PriceCache& operator=(const PriceCache&) = delete; //by deleting copy -> move won't be generated


    ~PriceCache() { 
        running_ = false; 
        worker_.join(); 
    }

    std::optional<long> price(const std::string& sym) const {
        std::lock_guard lk(mtx_);
        auto it = prices_.find(sym);
        if (it == prices_.end()) return std::nullopt;
        return it->second;
    }

    void update(std::string sym, long px) {
        std::lock_guard<std::mutex> lk(mtx_);
        prices_[std::move(sym)] = px; //string already our copy, so to avoid one more copy use move
    }

private:
    void poll_loop() {
        while (running_.load(std::memory_order_acquire)) {
            try {
                std::size_t n = read_feed(scratch_.data(), scratch_.size());   // throws on disconnect
                apply(scratch_.data(), n);                                   // calls update() per price
            } catch (const std::exception& e) {
                //log, reconnect, mark price stale 
            }
        }
    }

    std::size_t read_feed(char* buf, std::size_t cap);

    void apply(const char* buf, std::size_t n);
};


}//after
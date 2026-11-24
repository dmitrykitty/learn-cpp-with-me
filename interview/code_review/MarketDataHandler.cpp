#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <optional>

struct Quote {
    double bid; //long long 
    double ask; //long long 
    uint64_t timestamp_ns;
};

class MarketDataHandler {
public:
    MarketDataHandler() {
        worker_ = std::thread([&] { run(); });
    }
    ~MarketDataHandler() { 
        running_ = false; 
        //join missed
    }

    // Called by the feed thread for every incoming packet.
    void on_packet(const std::string& packet) {
        std::string_view symbol = parse_symbol(packet);
        Quote q = parse_quote(packet);
        //lock guard is needed
        book_mutex_.lock();
        if (q.bid > q.ask) {            // crossed quote, ignore
            return;
        }
        latest_[std::string(symbol)] = q;
        book_mutex_.unlock();
        pending_.push_back(std::string(symbol));
        //unlock should be here 
    }

    // Called by strategy threads before every decision.

    //return long long
    double mid(std::string_view symbol) {
        std::lock_guard lock(book_mutex_);
        //find and if 
        const Quote& q = latest_[std::string(symbol)];
        return (q.bid + q.ask) / 2;
    }

    // Called by strategy threads; now_ns comes from the strategy's own clock.
    bool is_stale(std::string_view symbol, uint64_t now_ns) {
        std::lock_guard lock(book_mutex_);
        //find + if 
        //now_ns - latest -> veryb big number 
        return now_ns - latest_[std::string(symbol)].timestamp_ns > 1'000'000;
    }

private:
    void run() {
        //running_.load(std::memory_rder_relaxed)
        //problem with deadlock
        //or two mutexes taken one by one or one mutex 
        while (running_) {
            std::lock_guard lock(pending_mutex_);
            for (size_t i = 0; i < pending_.size(); ++i) {
                publish(pending_[i]);
            }
            pending_.clear();
        }
    }

    void publish(const std::string& symbol) {
        std::lock_guard lock(book_mutex_);
        // ... send latest_[symbol] to all subscribers over TCP
    }

    //no string view!
    std::string_view parse_symbol(const std::string& packet) {
        return std::string(packet.substr(0, 8));
    }

    Quote parse_quote(const std::string& packet);   // assume this one is correct

    std::map<std::string, Quote> latest_;
    std::mutex book_mutex_;
    std::vector<std::string> pending_;
    std::mutex pending_mutex_;
    bool running_ = true; //atomic
    std::thread worker_;
};



class MarketDataHandlerFixed {
public:
    MarketDataHandlerFixed() {
        worker_ = std::thread([&] { run(); });
    }
    ~MarketDataHandlerFixed() { 
        running_ = false; 
        worker_.join(); 
        //join missed
    }

    // Called by the feed thread for every incoming packet.
    void on_packet(const std::string& packet) {
        std::string symbol = parse_symbol(packet);
        Quote q = parse_quote(packet);
        //lock guard is needed
        {
            std::lock_guard lock(latest_mutex_);
            if (q.bid > q.ask) {            // crossed quote, ignore
                return;
            }

            latest_[std::string(symbol)] = q;
        }
        {   
            std::lock_guard lock(pending_mutex_); 
            pending_.push_back(std::string(symbol));
        }
        //unlock should be here 
    }

    // Called by strategy threads before every decision.

    //return long long
    std::optional<long long> mid(std::string_view symbol) const {
        long long bid = 0, ask = 0; 
        {
            std::lock_guard lock(latest_mutex_);
            //find and if 
            auto it = latest_.find(std::string(symbol)); 
            if(it == latest_.end()) {
                return std::nullopt; 
            }
            const auto& q = it->second; 
            bid = q.bid; 
            ask = q.ask; 
        }

        return (bid + ask) / 2;
    }

    // Called by strategy threads; now_ns comes from the strategy's own clock.
    bool is_stale(std::string_view symbol, uint64_t now_ns) const {
        uint64_t then_ns = 0; 
        {
            std::lock_guard lock(latest_mutex_);
            auto it = latest_.find(std::string(symbol)); 
            if(it == latest_.end()) {
                return true; 
            }
            then_ns = it->second.timestamp_ns; 
        }
        return now_ns < then_ns || now_ns - then_ns > 1'000'000;
    }

private:
    void run() {
        //running_.load(std::memory_rder_relaxed)
        //problem with deadlock
        //or two mutexes taken one by one or one mutex 
        while (running_.load(std::memory_order_relaxed)) {
            std::vector<std::pair<std::string, Quote>> batch;

            {
                std::lock_guard lock(pending_mutex_);
                for (size_t i = 0; i < pending_.size(); ++i) {
                    batch.push_back({pending_[i], Quote{}});
                }
                pending_.clear();
            }
            {
                std::lock_guard lock(latest_mutex_); 
                for(auto& [symbol, q] : batch) {
                    q = latest_[symbol]; 
                }
            }

            for(const auto& [s, q] : batch) {
                publish(s, q); 
            }
        }
    }

    void publish(const std::string& symbol, const Quote& q) {
        // ... send q to all subscribers over TCP
    }

    //no string view!
    std::string parse_symbol(const std::string& packet) {
        return std::string(packet.substr(0, 8));
    }

    Quote parse_quote(const std::string& packet);   // assume this one is correct

    std::map<std::string, Quote> latest_;
    mutable std::mutex latest_mutex_;
    std::vector<std::string> pending_;
    std::mutex pending_mutex_;
    std::atomic<bool> running_ = true; //atomic
    std::thread worker_;
};
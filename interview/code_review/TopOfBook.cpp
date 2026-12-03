#include <atomic>
#include <bits/stdc++.h>
#include <mutex>
#include <optional>

namespace before {


struct Quote {
    std::int64_t  bid;       // best bid price, in ticks
    std::int64_t  ask;       // best ask price, in ticks
    std::uint32_t bid_qty;
    std::uint32_t ask_qty;
};

using Listener = std::function<void(const std::string&, const Quote&)>;

class TopOfBook {
    std::unordered_map<std::string, Quote> quotes_;
    std::vector<Listener> listeners_;
    std::mutex mtx_;
    std::uint64_t last_seq_ = 0;

public:
    // Called by strategy threads.
    void subscribe(Listener cb) {
        listeners_.push_back(cb);
    }

    // Called by the feed thread for every market-data message.
    void on_update(std::uint64_t seq, const std::string& sym, Quote q) {
        if (seq <= last_seq_) return;                 // duplicate
        if (seq != last_seq_ + 1) {
            std::cerr << "gap before " << seq << "\n";
        }
        last_seq_ = seq;
        if (q.bid >= q.ask) return;                   // crossed book, ignore

        std::lock_guard lk(mtx_);
        quotes_[sym] = q;
        for (auto& cb : listeners_) cb(sym, quotes_[sym]);
    }

    // Called by strategy threads on every trading decision.
    double mid(const std::string& sym) {
        std::lock_guard lk(mtx_);
        Quote q = quotes_[sym];
        return (q.bid + q.ask) / 2.0;
    }

    // Called by strategy threads: spread in basis points (1 bp = 0.01%).
    double spread_bps(const std::string& sym) {
        Quote q = quotes_.at(sym);
        return (q.ask - q.bid) / mid(sym) * 10000;
    }
};


} //before 


namespace after {
    struct Quote {
    std::int64_t  bid;       // best bid price, in ticks
    std::int64_t  ask;       // best ask price, in ticks
    std::uint32_t bid_qty;
    std::uint32_t ask_qty;
};

using Listener = std::function<void(const std::string&, const Quote&)>;

class TopOfBook {
    std::unordered_map<std::string, Quote> quotes_;
    std::vector<Listener> listeners_;
    std::mutex mtx_;
    std::atomic<bool> stale = false; 
    std::uint64_t last_seq_ = 0;

public:
    // Called by strategy threads.
    void subscribe(Listener cb) {
        std::lock_guard lock(mtx_); 
        listeners_.push_back(std::move(cb));
    }

    // Called by the feed thread for every market-data message.
    void on_update(std::uint64_t seq, const std::string& sym, const Quote& q) {
        if (seq <= last_seq_) {
            //log reason
            return;                 // duplicate
        }
        if (seq != last_seq_ + 1) {
            stale.store(true, std::memory_order_release); 
            std::cerr << "gap before " << seq << "\n";

            //ask for snapshot or retranmissition
        }

        last_seq_ = seq;
        if (q.bid >= q.ask) {
            //log reason
            return;                   // crossed book, ignore
        }

        std::vector<Listener> batch; 

        {
        std::lock_guard lk(mtx_);
        quotes_[sym] = q;
        batch = listeners_; //copy
        }

        //call without lock 
        for (auto& cb : batch) cb(sym, q);
    }

    // Called by strategy threads on every trading decision.
    std::optional<double> mid(const std::string& sym) {
        auto q = get_quote(sym);
        if(!q) return std::nullopt; 
        return (q->bid + q->ask) / 2.0;
    }

    // Called by strategy threads: spread in basis points (1 bp = 0.01%).
    std::optional<double> spread_bps(const std::string& sym) {
        auto q = get_quote(sym);
        if(!q) return std::nullopt; 
        auto md = (q->bid + q->ask) / 2.0;
        return (q->ask - q->bid) / md * 10000;
    }

private: 
    std::optional<Quote> get_quote(const std::string& sym) {
        if(stale.load(std::memory_order_acquire)) {
            //log
            return std::nullopt; 
        }
        std::lock_guard lk(mtx_);
        auto it = quotes_.find(sym); 

        if(it == quotes_.end()) return std::nullopt; 
        return it->second; 
    }
};


} //after
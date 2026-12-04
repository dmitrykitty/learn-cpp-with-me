#include <bits/stdc++.h>
#include <deque>
#include <mutex>
#include <optional>
#include <ranges>

namespace before {

struct Order {
    std::uint64_t id;
    std::string   symbol;
    bool          is_buy;
    std::int64_t  price;      // in ticks
    std::int64_t  qty;        // remaining quantity, > 0
};

class OrderManager {
    std::unordered_map<std::uint64_t, Order> open_;     // live orders by id
    std::mutex mtx_;
    std::uint64_t next_id_ = 1;
    int sent_this_second_ = 0;
    std::int64_t window_start_ns_ = 0;
    static constexpr int kMaxPerSecond = 100;            // exchange limit
public:
    // Called by strategy threads. Returns the order id, or 0 if throttled.
    std::uint64_t send(const std::string& sym, bool is_buy, std::int64_t price, std::int64_t qty) {
        std::int64_t now = now_ns();
        if (now - window_start_ns_ > 1'000'000'000) {
            window_start_ns_ = now;
            sent_this_second_ = 0;
        }
        if (sent_this_second_ > kMaxPerSecond) return 0;

        std::uint64_t id = next_id_++;
        Order o{id, sym, is_buy, price, qty};
        {
            std::lock_guard lk(mtx_);
            open_[id] = o;
        }
        gateway_send(o);
        sent_this_second_++;
        return id;
    }

    // Called by the gateway thread for every fill reported by the exchange.
    void on_fill(std::uint64_t id, std::int64_t fill_qty) {
        std::lock_guard lk(mtx_);
        Order& o = open_[id];
        o.qty -= fill_qty;
        if (o.qty == 0) open_.erase(id);
    }

    // Called by strategy threads.
    void cancel(std::uint64_t id) {
        std::lock_guard lk(mtx_);
        gateway_cancel(id);
        open_.erase(id);
    }

    // Called by the risk thread: total value of all live orders.
    std::int64_t open_notional() {
        std::int64_t total = 0;
        for (auto [id, o] : open_)
            total += o.price * o.qty;
        return total;
    }

private:
    std::int64_t now_ns();
    void gateway_send(const Order& o);          // throws if the connection is down
    void gateway_cancel(std::uint64_t id);      // throws if the connection is down
};

}


namespace after {

struct Order {
    std::uint64_t id;
    std::string   symbol;
    bool          is_buy;
    std::int64_t  price;      // in ticks
    std::int64_t  qty;        // remaining quantity, > 0
    bool pending_delete; 
};

class OrderManager {
    std::unordered_map<std::uint64_t, Order> open_;     // live orders by id
    std::deque<std::int64_t> tms; 
    std::mutex mtx_;
    std::uint64_t next_id_ = 1;
    static constexpr int kMaxPerSecond = 100;            // exchange limit
    static constexpr int mlsInSecond = 1'000'000'000;
public:
    // Called by strategy threads. Returns the order id, or 0 if throttled.
    std::uint64_t send(const std::string& sym, bool is_buy, std::int64_t price, std::int64_t qty) {
        Order o; 
        {
            std::lock_guard lock(mtx_); 
            std::int64_t now = now_ns();
            if(!allow_send(now)) return 0; 

            o = Order{next_id_++, sym, is_buy, price, qty}; 
            open_[o.id] = o; 
        }

        try {
            gateway_send(o); 
        } catch(...) {
            std:std::lock_guard lock(mtx_); 
            open_.erase(o.id); 
            throw; 
        }

        return o.id;
    }

    // Called by the gateway thread for every fill reported by the exchange.
    void on_fill(std::uint64_t id, std::int64_t fill_qty) {
        std::lock_guard lk(mtx_);
        auto o = get_order(id); 
        if(!o) {
            //log
            return; 
        }

        o->qty -= fill_qty;

        if(o->qty <= 0) {
            if(o->qty < 0) {
                //logggggggg
            }
            open_.erase(o->id); 
        }
    }

    // Called by strategy threads.
    void cancel(std::uint64_t id) {
        {
            std::lock_guard lk(mtx_);
            auto order = get_order(id); 
            if(!order) {
                //log
                return; 
            }

            if(order->pending_delete) {
                //log
                return;
            }

            order->pending_delete = true; 
        }

        gateway_cancel(id);
        //after getting response shoukld be deleted from the map 
    }

    // Called by the risk thread: total value of all live orders.
    std::int64_t open_notional() {
        std::lock_guard lock(mtx_); 
        std::int64_t total = 0;
        for (const auto& [_, o] : open_)
            total += o.price * o.qty;
        return total;
    }

private:
    std::int64_t now_ns();
    void gateway_send(const Order& o);          // throws if the connection is down
    void gateway_cancel(std::uint64_t id);      // throws if the connection is down

    bool allow_send(std::int64_t now) {
        while (!tms.empty() && now - tms.front() >= mlsInSecond) {
            tms.pop_front(); 
        }
        if(tms.size() >= kMaxPerSecond) return false; 
        tms.push_back(now); 
        return true; 
    }

   Order* get_order(std::int64_t id) {
        auto it = open_.find(id); 
        if(it == open_.end()) {
            return nullptr; 
        }
        return &open_[id];
    }
};

}


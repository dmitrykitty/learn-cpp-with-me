#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <memory>


namespace before {
struct Order {
    long id;
    double price;
    int qty;
};

class OrderGateway {
public:
    explicit OrderGateway(const char* log_path) {
        log_ = std::fopen(log_path, "a");
    }

    ~OrderGateway() {
        flush();                                   // writes pending lines, throws on I/O error
        std::fclose(log_);
    }

    void submit(long id, double price, int qty) {
        mtx_.lock();
        if (orders_.count(id)) {
            return;                                // duplicate id, ignore
        }
        Order* o = new Order{id, price, qty};
        open_qty_ += qty;
        orders_[id] = o;
        send_to_exchange(*o);                      // may throw on network error
        pending_.push_back(id);
        mtx_.unlock();
    }

    void cancel(long id) {
        std::lock_guard<std::mutex> lk(mtx_);
        Order* o = orders_[id];
        open_qty_ -= o->qty;
        orders_.erase(id);
        delete o;
    }

    void flush() {
        for (long id : pending_) {
            if (std::fprintf(log_, "sent %ld\n", id) < 0)
                throw std::runtime_error("log write failed");
        }
        pending_.clear();
    }

private:
    void send_to_exchange(const Order& o);

    std::FILE* log_;
    std::mutex mtx_;
    std::unordered_map<long, Order*> orders_;
    std::vector<long> pending_;
    long open_qty_ = 0;
};
} //before

//=========================================================================

namespace after {

struct Order {
    long id;
    long price_ticks;     // integer ticks: no floating-point rounding in prices
    int qty;
};

class OrderGateway {
    //custom Deleter
    struct FileCloser {
        void operator()(std::FILE* f) const noexcept { std::fclose(f); }
    };

    std::unique_ptr<std::FILE, FileCloser> log_;   // RAII: the file is closed on every path
    std::mutex mtx_;                               // guards orders_, pending_, open_qty_
    std::unordered_map<long, Order> orders_;       // by value: no new/delete at all
    std::vector<long> pending_;
    long open_qty_ = 0;                            // invariant: sum of qty in orders_

public:
    explicit OrderGateway(const char* log_path)
        : log_(std::fopen(log_path, "a")) {
        if (!log_) throw std::runtime_error("cannot open order log");   // no gateway without a log
    }

    ~OrderGateway() {
        // assumes the background flush thread has already been stopped
        try {
            flush();
        } catch (...) {
            // report to stderr / monitoring; an exception must never leave a destructor
        }
    }   // log_ closes the file here

    bool submit(long id, long price_ticks, int qty) {
        std::lock_guard lk(mtx_);                  // unlocked on every return and every throw

        auto [it, inserted] = orders_.try_emplace(id, Order{id, price_ticks, qty});
        if (!inserted) return false;               // duplicate id

        try {
            pending_.reserve(pending_.size() + 1); // fallible local work first (only allocate memory)
            send_to_exchange(it->second);          // the irreversible step
        } catch (...) {
            //if something throw
            orders_.erase(it);                     // roll back (erase cannot throw)
            throw;
        }

        open_qty_ += qty;                          // non-throwing commit
        pending_.push_back(id);                    // capacity reserved: cannot throw
        return true;
    }

    bool cancel(long id) {
        std::lock_guard lk(mtx_);
        auto it = orders_.find(id);                // no operator[]: never inserts, no nullptr
        if (it == orders_.end()) return false;
        open_qty_ -= it->second.qty;
        orders_.erase(it);                         // erase by iterator: no second lookup
        return true;
    }

    void flush() {
        std::vector<long> batch;
        {
            std::lock_guard lk(mtx_);
            batch.swap(pending_);                  // O(1): take everything, release the lock
        }                                          // file I/O below runs without the lock

        std::size_t written = 0;
        while (written < batch.size() && std::fprintf(log_.get(), "sent %ld\n", batch[written]) >= 0) {
            ++written;
        }

        if (written < batch.size()) {              // partial failure: keep the unwritten ids
            std::lock_guard lk(mtx_);
            pending_.insert(pending_.begin(), batch.begin() + written, batch.end());
            throw std::runtime_error("log write failed");
        }
    }

private:
    void send_to_exchange(const Order& o);
};
} //after
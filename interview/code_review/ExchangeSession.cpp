#include <bits/stdc++.h>
#include <cstdlib>
#include <exception>
#include <mutex>
#include <optional>
#include <stop_token>
#include <unistd.h>
#include <cassert>
#include <unordered_map>
#include <sys/socket.h>   // send, recv, shutdown, SHUT_RDWR
#include <unistd.h>       // close
#include <cerrno>         // errno, EINTR

namespace before {

struct Fill {
    std::string  symbol;
    bool         is_buy;
    std::int64_t qty;        // always > 0
    std::int64_t price;      // in ticks
    std::int64_t ts_ns;      // exchange timestamp
};

//no check if we have 5 fields 
//stoll instead of stoint with try catch needed
Fill parse_fill(const std::string& line) {
    std::vector<std::string> f;
    std::stringstream ss(line);
    for (std::string part; std::getline(ss, part, ','); ) 
        f.push_back(part);
    return Fill{f[0], f[1] == "B", std::stoi(f[2]), std::stoi(f[3]), std::stoi(f[4])};
}

class PositionKeeper {
    std::vector<Fill> fills_;                                   // all our fills today, in arrival order
    std::unordered_map<std::string, std::int64_t> position_;    // + long, - short
    std::unordered_map<std::string, double> avg_price_;         // average entry price of the open position
    std::unordered_map<std::string, double> realized_pnl_;      // in ticks
    std::mutex mtx_;
public:
    // Called by the reader thread for every fill.
    void on_fill(const Fill& f) {
        std::lock_guard lk(mtx_);
        fills_.push_back(f);
        std::int64_t pos = position_[f.symbol];
        if (pos == 0 || (pos > 0) == f.is_buy) {
            // opening or increasing the position
            avg_price_[f.symbol] =(avg_price_[f.symbol] * pos + f.price * f.qty) / (pos + f.qty); //division by zero
        } else {
            // reducing the position: realize PnL on the closed quantity
            std::int64_t closed = std::min(std::abs(pos), f.qty); //update position[symbol] = pos - 
            realized_pnl_[f.symbol] += closed * (f.price - avg_price_[f.symbol]);
        }
        position_[f.symbol] = pos + (f.is_buy ? f.qty : -f.qty);
    }

    // Called by strategy threads before every order.
    std::int64_t position(const std::string& sym) {
        return position_[sym];
    }

    // average price of trades
    // VWAP of our fills in `sym` over the last `window_ns`. Called by strategy threads.
    double vwap(std::string sym, std::int64_t now_ns, std::int64_t window_ns) {
        std::lock_guard lk(mtx_);
        double notional = 0;
        std::int64_t volume = 0;
        for (int i = fills_.size() - 1; i > 0; --i) {
            Fill f = fills_[i];
            if (f.ts_ns < now_ns - window_ns) break;
            if (f.symbol == sym) {
                notional += f.price * f.qty;
                volume += f.qty;
            }
        }
        return notional / volume;
    }
};

class ExchangeSession {
    int fd_;                                 // connected TCP socket to the exchange
    PositionKeeper& keeper_; //value not reference
    std::int64_t max_position_;
    std::thread reader_;
    std::string pending_;                    // received bytes not yet parsed
public:
    ExchangeSession(int fd, PositionKeeper& keeper, std::int64_t max_pos)
        : fd_(fd), keeper_(keeper), max_position_(max_pos),
          reader_([this] { read_loop(); }) {

          }

    ~ExchangeSession() {
        reader_.detach();
        ::close(fd_);
    }

    // Called by strategy threads. Returns false if the risk check rejects the order.
    bool send_order(const std::string& sym, bool is_buy, std::int64_t qty, std::int64_t price) {
        std::int64_t pos = keeper_.position(sym);
        if (std::abs(pos + qty) > max_position_) return false;
        char msg[32];
        int n = std::snprintf(msg, sizeof msg, "%s,%c,%ld,%ld\n",
                              sym.c_str(), is_buy ? 'B' : 'S', qty, price);
        ::send(fd_, msg, n, 0);
        return true;
    }

private:
    void read_loop() {
        char buf[4096];
        while (true) {
            ssize_t n = ::recv(fd_, buf, sizeof buf, 0);
            if (n <= 0) break;
            pending_.append(buf, n);
            std::size_t pos;
            while ((pos = pending_.find('\n')) != std::string::npos) {
                keeper_.on_fill(parse_fill(pending_.substr(0, pos)));
                pending_.erase(0, pos);
            }
        }
    }
};
}

namespace after {


struct Fill {
    std::string  symbol;
    bool         is_buy;
    std::int64_t qty;        // always > 0
    std::int64_t price;      // in ticks
    std::int64_t ts_ns;      // exchange timestamp
};

//no check if we have 5 fields 
//stoll instead of stoint with try catch needed
std::optional<Fill> parse_fill(const std::string& line) {
    std::vector<std::string> f;
    std::stringstream ss(line);
    for (std::string part; std::getline(ss, part, ','); ) { 
        f.push_back(part);
    }

    if(f.size() != 5) return std::nullopt;
    if(f[1] != "B" && f[1] != "S") return std::nullopt; 

    try {
        Fill fill{f[0], f[1] == "B", std::stoll(f[2]), std::stoll(f[3]), std::stoll(f[4])}; 
        if(fill.qty <= 0) return std::nullopt; 
        return fill; 
    } catch(const std::exception& e){
        return std::nullopt; 
    }
}

struct SymbolState {
    std::int64_t position = 0; // + long, - short
    double avg_price = 0; // average entry price of the open position
    double realized_pnl = 0; 
};

class PositionKeeper {
    std::vector<Fill> fills_; // all our fills today, in arrival order    
    std::unordered_map<std::string, SymbolState> state_;                        
    std::mutex mtx_;
public:
    // Called by the reader thread for every fill.
    void on_fill(const Fill& f) {
        assert(f.qty > 0); 

        std::lock_guard lk(mtx_);
        fills_.push_back(f);
        auto& state = state_[f.symbol]; 
        std::int64_t abs_pos = std::abs(state.position); 
        //increasing when sell for negative pos and buy for positive
        if (state.position == 0 || (state.position > 0) == f.is_buy) {
            // opening or increasing the position
            state.avg_price = 1.0 * (state.avg_price * abs_pos + f.price * f.qty) / (abs_pos + f.qty); //division by zero solved
        } else {
            std::int64_t closed = std::min(abs_pos, f.qty);
            state.realized_pnl += 
                closed * 
                ( state.position > 0 ? 
                    (f.price - state.avg_price) : //long 
                    (state.avg_price - f.price) //short
                ); 
            
            //flip
            if(abs_pos < f.qty) {
                state.avg_price = f.price; 
            }
        }
        state.position = state.position + (f.is_buy ? f.qty : -f.qty);
    }

    // Called by strategy threads before every order.
    std::int64_t position(const std::string& sym) {
        std::lock_guard lock(mtx_); 
        auto it = state_.find(sym); 
        if(it == state_.end()) return 0;
        return it->second.position;
    }

    // average price of trades
    // VWAP of our fills in `sym` over the last `window_ns`. Called by strategy threads.
    std::optional<double> vwap(std::string sym, std::int64_t now_ns, std::int64_t window_ns) {
        std::lock_guard lk(mtx_);
        double notional = 0;
        std::int64_t volume = 0;
        for (auto it = fills_.rbegin(); it != fills_.rend(); ++it) {
            const Fill& f = *it;
            //assuming fills are ordered by timestamp 
            if (f.ts_ns < now_ns - window_ns) break;
            if (f.symbol == sym) {
                notional += f.price * f.qty;
                volume += f.qty;
            }
        }
        if(volume == 0) return std::nullopt;
        return notional / volume;
    }
};

//RAII wrapper for fd
struct Socket {
    int fd;
    explicit Socket(int f) : fd(f) {}
    ~Socket() { if (fd >= 0) ::close(fd); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
};

class ExchangeSession {
    Socket sock_; //should be closed as last one 
    PositionKeeper& keeper_; //value not reference
    std::int64_t max_position_;
    std::mutex send_mtx_;
    std::string pending_;  // received bytes not yet parsed
    std::jthread reader_; //destroyed first one
public:
    ExchangeSession(int fd, PositionKeeper& keeper, std::int64_t max_pos): 
        sock_(fd), 
        keeper_(keeper), 
        max_position_(max_pos),
        reader_([this](std::stop_token st) { read_loop(st); }) 
        {}

    // Called by strategy threads. Returns false if the risk check rejects the order.
    bool send_order(const std::string& sym, bool is_buy, std::int64_t qty, std::int64_t price) {
        std::int64_t pos = keeper_.position(sym);
        std::int64_t next = pos + (is_buy ? qty : -qty); 

        if (std::abs(next) > max_position_) return false;

        char msg[128];
        int n = std::snprintf(
            msg, sizeof(msg), 
            "%s,%c,%ld,%ld\n", 
            sym.c_str(), 
            is_buy ? 'B' : 'S', 
            qty, 
            price
        );
        if (n < 0 || n >= static_cast<int>(sizeof msg)) return false;

        {
            std::lock_guard lock(send_mtx_); 
            if(!send_all(sock_.fd, msg, n)) return false; 
        }

        return true;
    }

private:
    void read_loop(std::stop_token  st) {
        std::stop_callback wake(st, [this]{ ::shutdown(sock_.fd, SHUT_RDWR); }); //will be called when request stop
        char buf[4096];

        while (!st.stop_requested()) {
            ssize_t n = ::recv(sock_.fd, buf, sizeof buf, 0);
            
            if(n < 0 && errno == EINTR) continue; // interrupted by signal
            if (n <= 0) break; //closed ot wakeup by shutdown 

            pending_.append(buf, n);
            std::size_t pos;
            while ((pos = pending_.find('\n')) != std::string::npos) {
                auto fill = parse_fill(pending_.substr(0, pos)); 
                if(fill) {
                    keeper_.on_fill(*fill);
                } else {
                    //log + alert
                }
                pending_.erase(0, pos + 1);
            }
        }

        if(!st.stop_requested()) {
            //logg error 
        }
    }

    bool send_all(int fd, char* msg, int n) {
        //loop
        return true; 
    }
};


} //after
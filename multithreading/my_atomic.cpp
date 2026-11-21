#include <atomic>
#include <thread>
#include <mutex>

//,ake operations for selected type atomic 
std::atomic<int> a; 



template <typename T>
class MyAtomic {
    T value_; 
    mutable std::atomic_flag lock_ = ATOMIC_FLAG_INIT; 

    void lock() const{
        while(lock_.test_and_set()) {
        }
    }

    void unlock() const {
        lock_.clear(); 
    }

public: 
    T load() const {
        lock(); T v = value_; unlock(); 
        return v; 
    }

    void store(T value) {
        lock(); value_ = value; unlock(); 
    }

    bool compare_exchange_strong(T& expected, T desired) {
        lock();
        bool ok = expected == value_;
        if(ok) {
            value_ = desired; 
        } else {
            expected = value_; 
        }
        unlock();
        return ok; 
    }

};

struct Counter {
    int a{}; 
    int b{}; 
}; 

std::atomic<Counter> counter{{0, 0}}; 
void increment() {
    Counter old_value = counter.load(), new_value; 
    do {
        new_value = {old_value.a + 1, old_value.b}; 
    } while(!counter.compare_exchange_weak(old_value, new_value)); //compiled to lock cmpxchg instraction
}


/*
Level	            Guarantee	                                        What can still go wrong
Blocking	        none:one thread holding a lock can stop everyone	the holder is preempted or crashes → all others wait
Obstruction-free	a thread finishes if it runs alone for long enough	threads keep undoing each other’s work: livelock
Lock-free	        some thread always makes progress	one particular  thread can retry forever (starvation)
Wait-free	        every thread finishes in a bounded number of its own steps	    nothing; but it’s the hardest to build
*/

// blocking
int count{0};
std::mutex m; 
void inc() { std::lock_guard l(m); ++count; }


// lock free
void update_max(std::atomic<long>& best, long price) {
    long cur = best.load();
    while (price > cur && !best.compare_exchange_weak(cur, price)) {}
}


// wait free 
//SPSC buffer

int main() {
    counter.is_lock_free(); //to check what will be used or
    bool lock_free = std::atomic<Counter>::is_always_lock_free; 
}
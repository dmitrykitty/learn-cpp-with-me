#include <atomic> 
#include <utility>

template <typename T> 
class SharedPtr {
    T* ptr_{nullptr}; 
    std::atomic<long>* counter_{nullptr};
    
public: 
    SharedPtr() noexcept = default; 
    //possibly leak if new throw 
    explicit SharedPtr(T* ptr): ptr_(ptr), counter_(ptr ? new std::atomic<long>(1) : nullptr) {}
    SharedPtr(const SharedPtr<T>& o) noexcept: ptr_(o.ptr_), counter_(o.counter_) {
        if(counter_) counter_->fetch_add(1, std::memory_order_relaxed); 
    }

    SharedPtr& operator=(const SharedPtr<T>& o) noexcept {
        T* new_ptr = o.ptr_;                  // copy o's fields BEFORE o can die
        auto* new_cnt = o.counter_;

        if(new_cnt) new_cnt->fetch_add(1, std::memory_order_relaxed);
        drop_ref(); //delete if empty

        ptr_ = new_ptr; 
        counter_ = new_cnt; 
        return *this; 
    }

    //reference counter remains the same 
    SharedPtr(SharedPtr<T>&& o) noexcept: 
        ptr_(std::exchange(o.ptr_, nullptr)), 
        counter_(std::exchange(o.counter_, nullptr)) {}

    SharedPtr& operator=(SharedPtr<T>&& o) noexcept {
        SharedPtr tmp(std::move(o));   // take o's pointers first
        swap(tmp);                     // old ones go into tmp, released in ~tmp
        return *this;
    }


    //or copy and swap idiom for simplicity
    SharedPtr operator=(SharedPtr<T> o) noexcept {
        swap(o);
        return *this; 
    }

    ~SharedPtr() {
        drop_ref(); 
    }

    void reset(T* p=nullptr) {
        *this = SharedPtr<T>(p); //constructor may throw
    }

    void swap(SharedPtr<T>& o) noexcept {
        std::swap(ptr_, o.ptr_); 
        std::swap(counter_, o.counter_); 
    }

    T* get() const noexcept {
        return ptr_; 
    }

    T& operator*() const noexcept {
        return *ptr_; 
    }

    T* operator->() const noexcept {
        return ptr_; 
    }

    explicit operator bool() const noexcept {
        return ptr_ != nullptr; 
    }

    long use_count() const noexcept {
        return counter_ ? counter_->load(std::memory_order_relaxed) : 0; 
    }

private:
    void drop_ref() noexcept {
        if(!counter_) return; 
        if(counter_->fetch_sub(1, std::memory_order_acq_rel) == 1) {
            delete counter_; 
            delete ptr_; 
        }
    }
};
#include <cstddef>
#include <utility>


template <typename T>
struct DefaultDeleter {
    void operator()(T* ptr) const noexcept {
        delete ptr; 
    }
};

template <typename T>
struct DefaultDeleter<T[]> {
    void operator()(T* ptr) const noexcept {
        delete[] ptr; 
    }
};



template <typename T, typename D = DefaultDeleter<T>> 
class UniquePtr {
    T* ptr_ {nullptr}; 
    [[no_unique_address]] D deleter_; 

public: 
    UniquePtr() noexcept = default; 
    UniquePtr(std::nullptr_t) noexcept {}

    explicit UniquePtr(T* p) noexcept: ptr_(p) {}
    UniquePtr(T* p, D d) noexcept: ptr_(p), deleter_(std::move(d)) {}

    UniquePtr(const UniquePtr&) = delete; 
    UniquePtr& operator=(const UniquePtr&) = delete; 

    UniquePtr(UniquePtr&& o) noexcept: 
        ptr_(std::exchange(o.ptr_, nullptr)), 
        deleter_(std::move(o.deleter_)) {}
    UniquePtr& operator=(UniquePtr&& o) noexcept {
        if(this != &o) {
            reset(o.release());
            deleter_ = std::move(o.deleter_);   
        }
        return *this; 
    }

    ~UniquePtr() {
        if(ptr_) deleter_(ptr_); 
    }

    T* get() const noexcept {
        return ptr_; 
    }

    const D& get_deleter() const noexcept { return deleter_; }
    D& get_deleter() noexcept { return deleter_; }

    T& operator*() const {
        return *ptr_; 
    }

    T* operator->() const noexcept{
        return ptr_; 
    }

    explicit operator bool() const noexcept {
        return ptr_ != nullptr; 
    }

    T* release() noexcept {
        return std::exchange(ptr_, nullptr); 
    }

    //should be in valid state before delete 
    void reset(T* p=nullptr) noexcept {
        T* old = std::exchange(ptr_, p); 
        if(old) deleter_(old); 
    }

    void swap(UniquePtr& o) noexcept {
        std::swap(ptr_, o.ptr_);
        std::swap(deleter_, o.deleter_); 
    }
};

template <typename T, typename D>
void swap(UniquePtr<T, D>& a, UniquePtr<T, D>& b) noexcept {
    a.swap(b);
}

template <typename T, typename... Args>
UniquePtr<T> make_unique(Args&&... args) {
    //for each arg in args -> std::forward(arg1), std::forward(arg2), ...
    return UniquePtr<T>(new T(std::forward<Args>(args)...)); 
}
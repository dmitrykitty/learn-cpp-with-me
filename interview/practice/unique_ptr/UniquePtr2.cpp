#include <utility>
#include <cassert>

template<typename T>
struct default_delete {
    void operator()(T* ptr_) const noexcept{
        delete ptr_; 
    }
}; 

template <typename T, typename Deleter = default_delete<T>>
class UniquePtr {
    T* ptr_{nullptr}; 
    [[no_unique_address]] Deleter del_; 

public:
    UniquePtr(T* p, Deleter del) noexcept : ptr_(p), del_(std::move(del)) {}
    explicit UniquePtr(T* p=nullptr) noexcept: ptr_(p) {}
    ~UniquePtr() {
        if(ptr_) del_(ptr_); //after deleter needed
    }

    UniquePtr(const UniquePtr&) = delete; 
    UniquePtr& operator=(const UniquePtr&) = delete; 

    UniquePtr(UniquePtr&& o) noexcept: 
        ptr_(std::exchange(o.ptr_, nullptr)),
        del_(std::move(o.del_)) {}

    UniquePtr& operator=(UniquePtr&& o) noexcept {
        if(this != &o) {
            reset(o.release());
            del_ = std::move(o.del_); 
        }
        return *this;  
    }

    T* get() const noexcept {
        return ptr_; 
    }

    [[nodiscard]] T* release() noexcept {
        return std::exchange(ptr_, nullptr); 
    }

    void reset(T* p=nullptr) noexcept {
        T* old = std::exchange(ptr_, p); 
        if(old) del_(old); 
    }

    T& operator*() const noexcept {
        return *ptr_; 
    }

    T* operator->() const noexcept {
        return ptr_; 
    }

    explicit operator bool() const noexcept{
        return ptr_ != nullptr; 
    }

    void swap(UniquePtr& o) noexcept {
        std::swap(ptr_, o.ptr_); 
        std::swap(del_, o.del_); 
    }
};

template <typename T, typename... Args>
UniquePtr<T> make_unique(Args&&... args) {
    return UniquePtr<T>(new T(std::forward<Args>(args)...)); 
}

int main() {
    int deleted = 0;
    auto counting = [&](int* p) { ++deleted; delete p; };
    { UniquePtr<int, decltype(counting)> p(new int(5), counting); }
    assert(deleted == 1);
    static_assert(sizeof(UniquePtr<int>) == sizeof(int*));
}
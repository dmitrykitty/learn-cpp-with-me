#include <cstddef>
#include <new>
#include <utility>
#include <cassert>

template <typename T>
class Vector {
    std::size_t size_{0};
    std::size_t capacity_{0}; 
    T* data_{nullptr}; 
    
public: 
    struct Iterator {
        T* p_{nullptr};

        T& operator*() const {
            return *p_; 
        }

        T* operator->() const {
            return p_; 
        }

        Iterator& operator++() {
            ++p_;
            return *this;  
        }

        Iterator operator++(int) {
            Iterator old = *this; 
            ++p_; 
            return old; 
        }

        bool operator==(const Iterator& o) const {
            return p_ == o.p_; 
        }
    }; 

    Vector() noexcept = default; 
    explicit Vector(std::size_t n): 
        size_(n), 
        capacity_(n), 
        data_(static_cast<T*>(::operator new(n * sizeof(T)))) 
    {
        for(std::size_t i = 0; i < size_; ++i) {
            new(data_ + i) T();
        }
    }

    Vector(std::size_t n, const T& value): 
        size_(n), 
        capacity_(n), 
        data_(static_cast<T*>(::operator new(n * sizeof(T)))) 
    {
        for(std::size_t i = 0; i < size_; ++i) {
            new(data_ + i) T(value);
        }
    }

    Vector(const Vector& o): 
        size_(o.size_), 
        capacity_(o.size_), 
        data_(static_cast<T*>(::operator new(o.size_ * sizeof(T)))) 
    {
        for(std::size_t i = 0; i < size_; ++i) {
            new(data_ + i) T(o.data_[i]); 
        }
    }

    Vector(Vector&& o) noexcept: 
        size_(std::exchange(o.size_, 0)), 
        capacity_(std::exchange(o.capacity_, 0)), 
        data_(std::exchange(o.data_, nullptr)) {}

    ~Vector() {
        //destroy objects before free memory
        for(std::size_t i = 0; i < size_; ++i) data_[i].~T(); 
        ::operator delete(data_);  
    }

    //copy and swap idiom
    Vector& operator=(Vector o) {
        swap(o); 
        return *this; 
    }

    void reserve(std::size_t new_capacity) {
        if(new_capacity > capacity_) {
            T* new_data = static_cast<T*>(::operator new(new_capacity * sizeof(T))); 
            for(std::size_t i = 0; i < size_; ++i) {
                new(new_data + i) T(std::move(data_[i])); 
                data_[i].~T(); 
            }
            
            ::operator delete(data_); 
            data_ = new_data; 
            capacity_ = new_capacity; 
        }
    }
    void push_back(const T& value) {
        emplace_back(value); 
    }

    void push_back(T&& value) {
        emplace_back(std::move(value)); 
    }

    template <typename... Args>
    void emplace_back(Args&&... args) {
        //if reallocation -> value could be invalidated
        if(size_ == capacity_) {
            T new_value = T(std::forward<Args>(args)...); 
            reserve(next_capacity()); 
            new(data_ + size_) T(std::move(new_value)); 
        } else {
            new(data_ + size_) T(std::forward<Args>(args)...); 
        }
        size_++; 
    }

    void pop_back() {
        assert(size_ > 0); 
        data_[size_ - 1].~T(); 
        size_--; 
    }

    T& operator[](std::size_t i) {
        assert(i < size_); 
        return data_[i]; 
    }

    const T& operator[](std::size_t i) const {
        assert(i < size_); 
        return data_[i]; 
    }

    std::size_t size() const noexcept {
        return size_; 
    }

    std::size_t capacity() const noexcept {
        return capacity_; 
    }

    [[nodiscard]] bool empty() const noexcept {
        return size_ == 0; 
    }

    Iterator begin() {
        return Iterator{data_}; 
    }

    Iterator end() {
        return Iterator{data_ + size_}; 
    }

private:
    std::size_t next_capacity() {
        return capacity_ ? capacity_ * 2 : 8; 
    }

    void swap(Vector& o) {
        std::swap(data_, o.data_); 
        std::swap(size_, o.size_); 
        std::swap(capacity_, o.capacity_); 
    }
};
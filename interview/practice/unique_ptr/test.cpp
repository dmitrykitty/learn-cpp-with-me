// g++ -std=c++20 -Wall -Wextra -fsanitize=address,undefined test.cpp && ./a.out
#include "UniquePtr.hpp"
#include <cassert>
#include <type_traits>
#include <cstdio>

struct Tracked {
    static inline int alive = 0;
    int v;
    explicit Tracked(int x) : v(x) { ++alive; }
    ~Tracked() { --alive; }
};

static_assert(!std::is_copy_constructible_v<UniquePtr<int>>);
static_assert(!std::is_copy_assignable_v<UniquePtr<int>>);
static_assert(std::is_nothrow_move_constructible_v<UniquePtr<int>>);
static_assert(std::is_nothrow_move_assignable_v<UniquePtr<int>>);
static_assert(!std::is_convertible_v<int*, UniquePtr<int>>);   // ctor from T* is explicit

int main() {
    { UniquePtr<Tracked> p(new Tracked(1)); assert(Tracked::alive == 1); }
    assert(Tracked::alive == 0);                                   // destructor deletes

    {
        UniquePtr<Tracked> a(new Tracked(1));
        UniquePtr<Tracked> b(std::move(a));
        assert(!a && b && b->v == 1 && Tracked::alive == 1);       // move ctor
    }
    assert(Tracked::alive == 0);

    {
        UniquePtr<Tracked> a(new Tracked(1)), b(new Tracked(2));
        a = std::move(b);
        assert(a->v == 2 && !b && Tracked::alive == 1);            // move assign deletes old
        a = std::move(a);
        assert(a && a->v == 2 && Tracked::alive == 1);             // self-move is safe
    }
    assert(Tracked::alive == 0);

    {
        UniquePtr<Tracked> a(new Tracked(1));
        Tracked* raw = a.release();
        assert(!a && Tracked::alive == 1);                         // release doesn't delete
        delete raw;
    }
    {
        UniquePtr<Tracked> a(new Tracked(1));
        a.reset(new Tracked(2));
        assert(a->v == 2 && Tracked::alive == 1);                  // reset deletes old
        a.reset();
        assert(!a && Tracked::alive == 0);
    }
    {
        UniquePtr<Tracked> a(new Tracked(1)), b(new Tracked(2));
        swap(a, b);
        assert(a->v == 2 && b->v == 1);                            // free swap (catches the recursion)
    }
    {
        try {
            UniquePtr<Tracked> a(new Tracked(1));
            throw 42;
        } catch (int) {}
        assert(Tracked::alive == 0);                               // deleted during unwinding
    }
    std::puts("Stage 1: all tests passed");
}
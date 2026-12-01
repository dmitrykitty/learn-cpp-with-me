// g++ -O2 -std=c++20 bench.cpp && ./a.out
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

template <class F> 
double ms(F f) {
    auto t0 = std::chrono::steady_clock::now();
    volatile auto r = f(); 
    (void)r;                       // keep the result so the loop isn't removed
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    constexpr int N = 4096;
    std::vector<double> m(size_t(N) * N, 1.0);           // row-major N x N
    std::printf("rows: %.1f ms\n", ms([&] { 
        double s = 0; 
        for (int i = 0; i < N; ++i) 
            for (int j = 0; j < N; ++j) 
                s += m[size_t(i) * N + j]; 
        return s; 
    }));

    std::printf("cols: %.1f ms\n", ms([&]{ 
        double s = 0; 
        for (int j = 0; j < N; ++j) 
            for (int i = 0; i < N; ++i) 
                s += m[size_t(i) * N + j]; 
        return s; 
    }));

    constexpr int M = 5'000'000;
    struct Order { long id, px; int qty, side; };
    std::vector<Order> a(M, Order{1, 2, 3, 4});
    std::vector<std::unique_ptr<Order>> b;

    for (int i = 0; i < M; ++i) 
        b.push_back(std::make_unique<Order>(Order{1, 2, 3, 4}));

    std::printf("values:   %.1f ms\n", ms([&] { 
        long t = 0; 
        for (auto& o : a) 
            t += o.qty; return t; 
    }));

    std::shuffle(b.begin(), b.end(), std::mt19937{42}); 
    std::printf("pointers: %.1f ms\n", ms([&] { 
        long t = 0; 
        for (auto& p : b) 
            t += p->qty; 
        return t; 
    }));
}
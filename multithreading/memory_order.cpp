#include <atomic>

int main() {
    int a = 0;
    std::atomic<bool> flag{false}; 

    a = 42;
    flag.store(true, std::memory_order_release); //a=42 happens before this store 

    //it happend after store. released synch with acqiare 
    if(flag.load(std::memory_order_acquire)) {
        //use a
    }
}

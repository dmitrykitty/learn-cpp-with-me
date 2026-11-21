#include <mutex>
#include <thread>

int* xptr = nullptr; 
std::mutex mtx; 

//works but to restrictive, each time blocking 
int f1() {
    {
        std::lock_guard lk(mtx); 
        if(!xptr) {
            xptr = new int{}; 
        }
    }
    return *xptr * *xptr;
}

//pattern double checked locking 
//it works, but it is UB - data race 
int f2() {
    if(!xptr) { //<---- T1
        std::lock_guard lk(mtx); 
        if(!xptr) {
            xptr = new int{}; //<---- T2
        }
    }
    return *xptr * *xptr;
}

//pattern double checked locking with atomoc, data race fixed
//it works, but we slow down our hot path 
std::atomic<int*> xptrr = nullptr; 
int f3() {
    if(!xptrr) { //<---- T1
        std::lock_guard lk(mtx); 
        if(!xptr) {
            xptr = new int{}; //<---- T2
        }
    }
    return *xptrr.load(); //use
}

//pattern double checked locking with atomoc, data race fixed
//it works, but we slow down our hot path  
//no data race 
int dcl_lavavejs() {
    int* p = xptrr.load(); //not atomic, but local 
    if(!p) { //<---- T1
        std::lock_guard lk(mtx); 
        p = xptrr.load(); 
        if(!p) {
            xptrr = p = new int{}; //<---- T2
        }
    }
    //no ub because T1 read local, and T2 read global 
    return *xptrr.load(); //use
}

//------------------------------------------
//Meyer's singleton
int* get_resource() {
    static int* res = new int{}; //compiler add atomix / mutex
    return res; 
}

int no_locked_read() {
    int* res = get_resource(); 
    return *res * *res; //use
}

//------------------------------------------
//no data race 
std::once_flag res_flag; 
int f4() {
    std::call_once(res_flag, []{ xptr = new int{}; }); 
    return *xptr * *xptr; 
}



int main() {

}
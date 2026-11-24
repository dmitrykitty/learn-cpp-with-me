#include <mutex>
#include <thread> 
#include <unordered_map>


//we can write own simple thread local using Meyers sigleton

using resourse = long long; 


resourse* get_res_thread_local() {
    static std::mutex m; 
    static std::unordered_map<std::thread::id, resourse*> resourse_map; 
    auto id = std::this_thread::get_id();
    
    std::unique_lock lock(m); 
    auto it = resourse_map.find(id);
    if(it != resourse_map.end()) {
        return it->second; 
    }
    auto* new_res = new resourse{}; 
    resourse_map.insert({id, new_res}); 
    return new_res; 
}

//in C++11 was introduced thread local - one resourse per thread 
//thread local - thread life time annotation 
//variables saved in thread local storage - map by thread id supported by os 
resourse* get_res_per_thread() {
    thread_local resourse* res = new resourse{}; 
    return res; 
}


int main() {

}
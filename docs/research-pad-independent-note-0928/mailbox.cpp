#include "PinnedMediaMailbox.h"
#include <thread>
#include <chrono>
#include <iostream>
#include <vector>
#include <cstdint>
#include <array>
#include <atomic>
struct Asset {
    uint64_t generation;
    std::array<uint64_t,512> words;
    static uint64_t word(uint64_t g,uint64_t i){return (g*0x9e3779b97f4a7c15ull)^(i*0x85ebca6bull);}
    explicit Asset(uint64_t g):generation(g){for(size_t i=0;i<words.size();++i)words[i]=word(g,i);}
    bool valid(uint64_t expected)const{
        if(generation!=expected)return false;
        for(size_t i=0;i<words.size();++i)if(words[i]!=word(expected,i))return false;
        return true;
    }
};
int main(){
    using Mail=infinity::PinnedMediaMailbox<Asset>;
    Mail m(std::make_unique<Asset>(0));
    std::atomic<bool> done{false},ok{true};
    std::atomic<int> deferred{0},reads{0};
    // Only a single publisher creates and destroys snapshots.
    std::thread publisher([&]{for(uint64_t i=1;i<=200000;++i){if(!m.publish(std::make_unique<Asset>(i)))++deferred;if(i%64==0)std::this_thread::yield();}
        while(!done.load(std::memory_order_acquire)){m.flush();std::this_thread::yield();}
        m.flush();
    });
    struct Slot {std::atomic<unsigned> state{0};Mail::Lease lease{};uint64_t expected=0;};
    std::array<Slot,6> slots;
    // Each worker reads only its published lease; releases it after a possible
    // delayed task. Main never modifies the lease while state==1.
    std::vector<std::thread> workers;
    for(int j=0;j<6;++j)workers.emplace_back([&,j]{auto& slot=slots[j];int n=0;
        for(;;){
            if(slot.state.load(std::memory_order_acquire)==1){
                if(++n%17==0)std::this_thread::sleep_for(std::chrono::microseconds(100));
                if(!slot.lease.value->valid(slot.expected))ok=false;
                m.release(slot.lease);++reads;slot.state.store(0,std::memory_order_release);
            }else if(done.load(std::memory_order_acquire))break;
            else std::this_thread::yield();
        }
    });
    uint64_t previous=0;int skipped=0,local=0;
    for(int n=0;n<300000;++n){
        auto lease=m.acquire();uint64_t g=lease.value->generation;
        if(g<previous||!lease.value->valid(g))ok=false;
        previous=g;++local;
        auto& slot=slots[n%6];
        if(slot.state.load(std::memory_order_acquire)==0){
            slot.lease=lease;slot.expected=g;slot.state.store(1,std::memory_order_release);
            lease={}; // transfer pin ownership, no release here
        }else{m.release(lease);++skipped;}
    }
    done.store(true,std::memory_order_release);
    for(auto& t:workers)t.join();publisher.join();
    std::cout<<"OK="<<ok<<" local="<<local<<" worker="<<reads<<" skipped_busy="<<skipped<<" deferred_publications="<<deferred<<" last_seen="<<previous<<'\n';
    return ok?0:3;
}

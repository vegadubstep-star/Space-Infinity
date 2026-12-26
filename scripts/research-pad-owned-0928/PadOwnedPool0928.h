#pragma once
// CI-only bounded independent tile executor. Audio caller publishes only
// trivially owned storage, runs unclaimed jobs, and duplicates unfinished
// jobs from its canonical input. It never waits for workers or accepts a
// partial/stale result. Workers touch no processor or host objects.
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <thread>
#include <type_traits>
#include <tuple>
#include <utility>
#include <algorithm>
#include <cfenv>
#include <immintrin.h>

namespace padowned0928 {
constexpr size_t jobs=24, slots=3, capacity=1024*1024;
enum State : uint8_t { idle, ready, running, done, cancelled, retired };
using Status=std::atomic<uint8_t>;
template<class T,size_t... I> constexpr bool trivialTupleFields(std::index_sequence<I...>) noexcept {
    return (std::is_trivially_copyable_v<std::tuple_element_t<I,T>> && ...);
}
using Probe=void(*)(void(*)(void*) noexcept,void*,uint64_t*) noexcept;
class Pool {
public:
    struct Slot {
        alignas(64) std::array<std::byte,capacity> bytes;
        std::array<Status,jobs> state;
        void (*run)(void*,size_t,const Status*) noexcept=nullptr;
        unsigned mxcsr=0;
        int round=FE_TONEAREST;
        Slot(){for(auto& s:state)s.store(idle,std::memory_order_relaxed);}
        Slot(const Slot&)=delete;
        Slot& operator=(const Slot&)=delete;
        bool reusable() const noexcept {
            for(const auto& s:state){const auto x=s.load(std::memory_order_acquire);if(x==ready||x==running||x==cancelled)return false;}
            return true;
        }
        template<class T,class... Args> T& construct(Args&&... args) noexcept {
            static_assert(sizeof(T)<=capacity && alignof(T)<=64);
            static_assert(std::is_trivially_destructible_v<T> && std::is_nothrow_constructible_v<T,Args...>);
            for(auto& s:state)s.store(idle,std::memory_order_relaxed);
            auto* p=::new(static_cast<void*>(bytes.data())) T(std::forward<Args>(args)...);
            run=[](void* address,size_t job,const Status* cancel) noexcept {
                std::launder(reinterpret_cast<T*>(address))->execute(job,cancel);
            };
            mxcsr=_mm_getcsr();round=std::fegetround();
            return *p;
        }
        void publish(size_t n) noexcept {
            for(size_t j=0;j<n;++j)state[j].store(ready,std::memory_order_release);
        }
        bool claim(size_t j) noexcept {
            uint8_t wanted=ready;
            return state[j].compare_exchange_strong(wanted,running,std::memory_order_acq_rel,std::memory_order_acquire);
        }
        void finish(size_t j) noexcept {
            uint8_t wanted=running;
            if(!state[j].compare_exchange_strong(wanted,done,std::memory_order_release,std::memory_order_relaxed))
                state[j].store(retired,std::memory_order_release); // only the owner can finish
        }
        // Caller attempts this once. A concurrently published complete
        // result is usable; cancelled or running is never read by caller.
        bool completeOrCancel(size_t j) noexcept {
            uint8_t wanted=running;
            if(state[j].compare_exchange_strong(wanted,cancelled,std::memory_order_acq_rel,std::memory_order_acquire))return false;
            return wanted==done;
        }
    };
    explicit Pool(unsigned count,Probe probe=nullptr):probe_(probe),threadCount_(std::min(count,5u)) {
        try {
            for(unsigned n=0;n<threadCount_;++n)workers_[n]=std::thread([this]{work();});
        }catch(...){stop();throw;}
    }
    ~Pool(){stop();}
    Pool(const Pool&)=delete;Pool& operator=(const Pool&)=delete;
    void stop() noexcept {stopping_.store(true,std::memory_order_release);for(auto& w:workers_)if(w.joinable())w.join();}
    Slot* acquire() noexcept {
        for(auto& s:storage_)if(s.reusable())return &s;
        return nullptr;
    }
    unsigned threadCount() const noexcept {return threadCount_;}
    std::array<uint64_t,5> workerStats() const noexcept {
        return {completed_.load(),cancelled_.load(),allocations_.load(),bytes_.load(),deallocations_.load()};
    }
private:
    struct Invocation {Slot* slot;size_t job;};
    static void invoke(void* data) noexcept {
        auto& x=*static_cast<Invocation*>(data);
        x.slot->run(x.slot->bytes.data(),x.job,&x.slot->state[x.job]);
    }
    void work() noexcept {
        unsigned idlePasses=0;
        while(!stopping_.load(std::memory_order_acquire)){
            bool found=false;
            for(auto& s:storage_){
                for(size_t j=0;j<jobs;++j){
                    if(s.state[j].load(std::memory_order_relaxed)!=ready||!s.claim(j))continue;
                    found=true;
                    const auto oldCsr=_mm_getcsr();const auto oldRound=std::fegetround();
                    std::fesetround(s.round);_mm_setcsr(s.mxcsr);
                    Invocation call{&s,j};uint64_t counts[3]{};
                    if(probe_)probe_(&invoke,&call,counts);else invoke(&call);
                    _mm_setcsr(oldCsr);std::fesetround(oldRound);
                    allocations_.fetch_add(counts[0],std::memory_order_relaxed);
                    bytes_.fetch_add(counts[1],std::memory_order_relaxed);
                    deallocations_.fetch_add(counts[2],std::memory_order_relaxed);
                    // Publish only after the worker no longer reads payload.
                    uint8_t wanted=running;
                    if(s.state[j].compare_exchange_strong(wanted,done,std::memory_order_release,std::memory_order_relaxed))
                        completed_.fetch_add(1,std::memory_order_relaxed);
                    else {s.state[j].store(retired,std::memory_order_release);cancelled_.fetch_add(1,std::memory_order_relaxed);}
                }
            }
            if(found){idlePasses=0;continue;}
            // Bounded short yield window, then sleeping worker only. No
            // callback-side signal, wait, mutex, or spin-for-completion.
            if(idlePasses<8){++idlePasses;std::this_thread::yield();}
            else std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    }
    std::array<Slot,slots> storage_;
    std::array<std::thread,5> workers_{};
    const Probe probe_;
    const unsigned threadCount_;
    std::atomic<bool> stopping_{false};
    std::atomic<uint64_t> completed_{0},cancelled_{0},allocations_{0},bytes_{0},deallocations_{0};
};
}

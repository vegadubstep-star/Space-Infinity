#pragma once
// CI-only wide speculative worker pool. The old 64-frame pool is unchanged.
// A caller publishes one completed immutable control tape per segment; no
// callback lock, wait, spin, allocation or reclamation of live worker input.
// Native notification is experimentally measured, not a RT guarantee.
#include "PadOwnedPool0928.h"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(_MSC_VER)
#pragma comment(lib,"Synchronization.lib")
#endif
#endif
#if defined(__linux__)
#include <sys/syscall.h>
#include <linux/futex.h>
#include <unistd.h>
#endif
namespace padwide0928 {
using namespace padowned0928;
constexpr size_t capacity=8*1024*1024;
constexpr size_t frameCapacity=1024;
class Pool {
public:
    struct Slot {
        alignas(64) std::array<std::byte,capacity> bytes;
        std::array<Status,jobs> state;
        void (*run)(void*,size_t,const Status*) noexcept=nullptr;
        unsigned mxcsr=0;
        int round=FE_TONEAREST;
        Slot(){for(auto& s:state)s.store(idle,std::memory_order_relaxed);}
        Slot(const Slot&)=delete;Slot& operator=(const Slot&)=delete;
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
                state[j].store(retired,std::memory_order_release);
        }
        bool completeOrCancel(size_t j) noexcept {
            uint8_t wanted=running;
            if(state[j].compare_exchange_strong(wanted,cancelled,std::memory_order_acq_rel,std::memory_order_acquire))return false;
            return wanted==done;
        }
    };
    explicit Pool(unsigned count,Probe probe=nullptr,bool wake=false):probe_(probe),threadCount_(std::min(count,5u)),wake_(wake) {
        try {for(unsigned n=0;n<threadCount_;++n)workers_[n]=std::thread([this]{work();});}catch(...){stop();throw;}
    }
    ~Pool(){stop();}
    Pool(const Pool&)=delete;Pool& operator=(const Pool&)=delete;
    void stop() noexcept {
        stopping_.store(true,std::memory_order_release);
        signal(false);
        for(auto& w:workers_)if(w.joinable())w.join();
    }
    Slot* acquire() noexcept {
        for(auto& s:storage_)if(s.reusable())return &s;
        return nullptr;
    }
    void publish(Slot& slot,size_t count) noexcept {
        slot.publish(count);
        if(wake_)signal(true);
    }
    unsigned threadCount() const noexcept {return threadCount_;}
    std::array<uint64_t,5> workerStats() const noexcept {
        return {completed_.load(),cancelled_.load(),allocations_.load(),bytes_.load(),deallocations_.load()};
    }
    std::array<uint64_t,4> wakeStats() const noexcept {
        return {signals_.load(),waits_.load(),waitNonSuccess_.load(),cpu100ns_.load()};
    }
private:
    // Address-based wait is worker-only, and worker always rechecks
    // generation and job state. Publication cannot lose a wake: a
    // generation change between scan and wait causes immediate return.
    static_assert(sizeof(std::atomic<uint32_t>)==4&&std::atomic<uint32_t>::is_always_lock_free);
    alignas(4) std::atomic<uint32_t> epoch_{0};
    void signal(bool count) noexcept {
        epoch_.fetch_add(1,std::memory_order_release);
        if(count)signals_.fetch_add(1,std::memory_order_relaxed);
#if defined(_WIN32)
        WakeByAddressAll(reinterpret_cast<void*>(&epoch_));
#elif defined(__linux__)
        syscall(SYS_futex,reinterpret_cast<uint32_t*>(&epoch_),FUTEX_WAKE_PRIVATE,INT32_MAX,nullptr,nullptr,0);
#endif
    }
    void wait(uint32_t e) noexcept {
        if(epoch_.load(std::memory_order_acquire)!=e||stopping_.load(std::memory_order_acquire))return;
        waits_.fetch_add(1,std::memory_order_relaxed);
#if defined(_WIN32)
        if(!WaitOnAddress(reinterpret_cast<volatile void*>(&epoch_),&e,sizeof(e),4))
            waitNonSuccess_.fetch_add(1,std::memory_order_relaxed);
#elif defined(__linux__)
        const timespec timeout{0,4000000};
        if(syscall(SYS_futex,reinterpret_cast<uint32_t*>(&epoch_),FUTEX_WAIT_PRIVATE,e,&timeout,nullptr,0)!=0)
            waitNonSuccess_.fetch_add(1,std::memory_order_relaxed);
#else
        std::this_thread::sleep_for(std::chrono::microseconds(100));
#endif
    }
    static uint64_t threadCpu() noexcept {
#if defined(_WIN32)
        FILETIME c{},e{},k{},u{};
        if(!GetThreadTimes(GetCurrentThread(),&c,&e,&k,&u))return 0;
        ULARGE_INTEGER a{},b{};a.LowPart=k.dwLowDateTime;a.HighPart=k.dwHighDateTime;b.LowPart=u.dwLowDateTime;b.HighPart=u.dwHighDateTime;
        return a.QuadPart+b.QuadPart;
#elif defined(__linux__)
        timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t))return 0;
        return uint64_t(t.tv_sec)*10000000+uint64_t(t.tv_nsec)/100;
#else
        return 0;
#endif
    }
    struct Invocation {Slot* slot;size_t job;};
    static void invoke(void* data) noexcept {
        auto& x=*static_cast<Invocation*>(data);
        x.slot->run(x.slot->bytes.data(),x.job,&x.slot->state[x.job]);
    }
    void work() noexcept {
        const uint64_t cpuStart=threadCpu();
        unsigned idlePasses=0;
        while(!stopping_.load(std::memory_order_acquire)){
            const uint32_t expected=epoch_.load(std::memory_order_acquire);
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
                    uint8_t wanted=running;
                    if(s.state[j].compare_exchange_strong(wanted,done,std::memory_order_release,std::memory_order_relaxed))
                        completed_.fetch_add(1,std::memory_order_relaxed);
                    else {s.state[j].store(retired,std::memory_order_release);cancelled_.fetch_add(1,std::memory_order_relaxed);}
                }
            }
            if(found){idlePasses=0;continue;}
            if(wake_)wait(expected);
            else if(idlePasses<8){++idlePasses;std::this_thread::yield();}
            else std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        const auto end=threadCpu();if(end>=cpuStart)cpu100ns_.fetch_add(end-cpuStart,std::memory_order_relaxed);
    }
    std::array<Slot,slots> storage_;
    std::array<std::thread,5> workers_{};
    const Probe probe_;
    const unsigned threadCount_;
    const bool wake_;
    std::atomic<bool> stopping_{false};
    std::atomic<uint64_t> completed_{0},cancelled_{0},allocations_{0},bytes_{0},deallocations_{0};
    std::atomic<uint64_t> signals_{0},waits_{0},waitNonSuccess_{0},cpu100ns_{0};
};
}

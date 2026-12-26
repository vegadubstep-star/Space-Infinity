// No DSP headers in this TU. Windows compatibility macros stay private.
#include <atomic>
#include <cstdint>
#include <chrono>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(_MSC_VER)
#pragma comment(lib,"Synchronization.lib")
#endif
#elif defined(__linux__)
#include <sys/syscall.h>
#include <linux/futex.h>
#include <unistd.h>
#include <time.h>
#endif

namespace padwide0928 {
void signalAddress(std::atomic<uint32_t>& epoch) noexcept {
#if defined(_WIN32)
    WakeByAddressAll(reinterpret_cast<void*>(&epoch));
#elif defined(__linux__)
    syscall(SYS_futex,reinterpret_cast<uint32_t*>(&epoch),FUTEX_WAKE_PRIVATE,INT32_MAX,nullptr,nullptr,0);
#else
    (void)epoch;
#endif
}
bool waitAddress(std::atomic<uint32_t>& epoch,uint32_t expected) noexcept {
#if defined(_WIN32)
    return WaitOnAddress(reinterpret_cast<volatile void*>(&epoch),&expected,sizeof(expected),4)!=0;
#elif defined(__linux__)
    const timespec timeout{0,4000000};
    return syscall(SYS_futex,reinterpret_cast<uint32_t*>(&epoch),FUTEX_WAIT_PRIVATE,expected,&timeout,nullptr,0)==0;
#else
    (void)epoch;(void)expected;
    std::this_thread::sleep_for(std::chrono::microseconds(100));return true;
#endif
}
uint64_t threadCpu100ns() noexcept {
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
}

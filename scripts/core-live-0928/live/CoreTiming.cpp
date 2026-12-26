#include "CoreTiming.h"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
static double millis(FILETIME x) noexcept {
    ULARGE_INTEGER u{};u.LowPart=x.dwLowDateTime;u.HighPart=x.dwHighDateTime;return double(u.QuadPart)*.0001;
}
CpuTimes coreCpuTimes() noexcept {
    FILETIME create{},exit{},kernel{},user{};CpuTimes t{-1,-1};
    if(GetProcessTimes(GetCurrentProcess(),&create,&exit,&kernel,&user))t.processMs=millis(kernel)+millis(user);
    if(GetThreadTimes(GetCurrentThread(),&create,&exit,&kernel,&user))t.callerMs=millis(kernel)+millis(user);
    return t;
}
#else
#include <time.h>
static double millis(clockid_t kind) noexcept {timespec t{};if(clock_gettime(kind,&t)!=0)return -1;return double(t.tv_sec)*1000.+double(t.tv_nsec)*1e-6;}
CpuTimes coreCpuTimes() noexcept {return {millis(CLOCK_PROCESS_CPUTIME_ID),millis(CLOCK_THREAD_CPUTIME_ID)};}
#endif

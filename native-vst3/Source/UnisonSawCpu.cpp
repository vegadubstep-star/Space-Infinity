#include "UnisonSawAvx2.h"
#if defined(_M_X64) && defined(_MSC_VER)
#include <intrin.h>
#endif
namespace infinity {
bool sawAvx2Available() noexcept {
#if defined(_M_X64) && defined(_MSC_VER)
    int regs[4]{};
    __cpuid(regs,0);
    if(regs[0]<7)return false;
    __cpuid(regs,1);
    if((regs[2]&((1<<27)|(1<<28)))!=((1<<27)|(1<<28)))return false;
    // AVX instructions require the OS to save and restore both XMM and YMM.
    if((_xgetbv(0)&6)!=6)return false;
    __cpuidex(regs,7,0);
    return (regs[1]&(1<<5))!=0;
#elif defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    return __builtin_cpu_supports("avx2");
#else
    return false;
#endif
}
}

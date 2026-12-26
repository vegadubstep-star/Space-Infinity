#pragma once
#include "GinActualMath0928.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::gin0928::math {
#if defined(_MSC_VER)
#define GIN_INLINE __forceinline
#else
#define GIN_INLINE inline __attribute__((target("avx2"),always_inline))
#endif
GIN_INLINE __m256 tanh8(__m256 x,const TanhTable& table) noexcept {
    const auto sign=_mm256_set1_ps(-0.f),mag=_mm256_andnot_ps(sign,x);
    const auto at=_mm256_mul_ps(_mm256_min_ps(mag,_mm256_set1_ps(4)),_mm256_set1_ps(4096));
    const auto idx=_mm256_min_epi32(_mm256_cvttps_epi32(at),_mm256_set1_epi32(tanhSize-1));
    const auto frac=_mm256_sub_ps(at,_mm256_cvtepi32_ps(idx));
    const auto p=_mm256_i32gather_ps(table.values.data(),idx,4);
    const auto q=_mm256_i32gather_ps(table.values.data(),_mm256_add_epi32(idx,_mm256_set1_epi32(1)),4);
    auto y=_mm256_or_ps(_mm256_add_ps(p,_mm256_mul_ps(_mm256_sub_ps(q,p),frac)),_mm256_and_ps(sign,x));
    const auto outside=_mm256_movemask_ps(_mm256_cmp_ps(mag,_mm256_set1_ps(4),_CMP_NLE_UQ));
    if(outside){alignas(32) float in[8],out[8];_mm256_store_ps(in,x);_mm256_store_ps(out,y);
        for(int j=0;j<8;++j)if(outside&(1<<j))out[j]=std::tanh(in[j]);y=_mm256_load_ps(out);}
    return y;
}
#undef GIN_INLINE
}
#endif

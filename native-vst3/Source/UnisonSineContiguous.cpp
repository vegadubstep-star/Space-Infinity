#include "UnisonSineContiguous.h"
#include "UnisonSineAvx2.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 concat8(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m128 sineFour(__m256d wrapped) noexcept {
        constexpr double pi=3.1415926535897932384626433832795;
        const auto angle=_mm256_cvtps_pd(_mm256_cvtpd_ps(_mm256_mul_pd(wrapped,_mm256_set1_pd(2*pi))));
        const auto reflect=_mm256_sub_pd(_mm256_set1_pd(pi),angle);
        const auto last=_mm256_sub_pd(angle,_mm256_set1_pd(2*pi));
        auto x=_mm256_blendv_pd(angle,reflect,_mm256_cmp_pd(angle,_mm256_set1_pd(.5*pi),_CMP_GT_OQ));
        x=_mm256_blendv_pd(x,last,_mm256_cmp_pd(angle,_mm256_set1_pd(1.5*pi),_CMP_GT_OQ));
        const auto z=_mm256_mul_pd(x,x);
        auto polynomial=_mm256_set1_pd(1./355687428096000.);
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./1307674368000.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./6227020800.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./39916800.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./362880.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./5040.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./120.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./6.),_mm256_mul_pd(z,polynomial));
        return _mm256_cvtpd_ps(_mm256_mul_pd(x,_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(z,polynomial))));
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderSineContiguous(double* phases,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double pitch,double offset,
                   float level,float width,bool clean,float& raw,float& rawSide) noexcept {
    // Only full eight-lane groups are handled here. All other layouts keep
    // the verified candidate5 four-lane renderer, preserving exact tap order.
    if(total<8||total%8||(reinterpret_cast<std::uintptr_t>(phases)&31u)){renderSineAvx2(phases[0],phases+1,rates,spread,weights,stereo,total,pitch,offset,level,width,clean,raw,rawSide);return;}
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),lo=_mm256_set1_pd(-1.),hi=_mm256_set1_pd(2.);
    const auto pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(offset);
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width);
    const auto sign=_mm256_set1_pd(-0.0);
    for(int i=0;i<total;i+=8){
        double* p=phases+i;
        double* q=p+4;
        auto stepA=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        auto stepB=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4));
        if(offset!=0.){
            stepA=_mm256_mul_pd(stepA,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i))));
            stepB=_mm256_mul_pd(stepB,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i+4))));
        }
        auto a=_mm256_add_pd(_mm256_load_pd(p),stepA),b=_mm256_add_pd(_mm256_load_pd(q),stepB);
        const auto okA=_mm256_and_pd(_mm256_cmp_pd(a,lo,_CMP_GE_OQ),_mm256_cmp_pd(a,hi,_CMP_LT_OQ));
        const auto okB=_mm256_and_pd(_mm256_cmp_pd(b,lo,_CMP_GE_OQ),_mm256_cmp_pd(b,hi,_CMP_LT_OQ));
        if(_mm256_movemask_pd(_mm256_and_pd(okA,okB))!=15){
            // Finish the remaining taps in original order. For i>0 the
            // current p points at the first remaining extra phase.
            if(i==0)renderSineAvx2(phases[0],phases+1,rates,spread,weights,stereo,total,pitch,offset,level,width,clean,raw,rawSide);
            else renderSineAvx2(*p,p+1,rates+i,spread+i,weights+i,stereo+i,total-i,pitch,offset,level,width,clean,raw,rawSide);
            return;
        }
        a=_mm256_add_pd(_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(a,zero,_CMP_LT_OQ),one));
        b=_mm256_add_pd(_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(b,zero,_CMP_LT_OQ),one));
        _mm256_store_pd(p,a);_mm256_store_pd(q,b);
        const auto wave=concat8(sineFour(a),sineFour(b));
        const auto absA=_mm256_andnot_pd(sign,stepA),absB=_mm256_andnot_pd(sign,stepB);
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i));
        const auto mid=_mm256_mul_ps(wave,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],r[8];_mm256_store_ps(m,mid);_mm256_store_ps(r,sides);
        const int reject=(clean?(_mm256_movemask_pd(_mm256_cmp_pd(absA,_mm256_set1_pd(.5),_CMP_GE_OQ))|(_mm256_movemask_pd(_mm256_cmp_pd(absB,_mm256_set1_pd(.5),_CMP_GE_OQ))<<4)):0)
                    |_mm256_movemask_ps(_mm256_cmp_ps(gains,_mm256_setzero_ps(),_CMP_EQ_OQ));
        // Ordered float summation, not a different reduction tree.
        if(reject==0){for(int j=0;j<8;++j)raw+=m[j];if(width>0)for(int j=0;j<8;++j)rawSide+=r[j];}
        else for(int j=0;j<8;++j)if(!(reject&(1<<j))){raw+=m[j];if(width>0)rawSide+=r[j];}
    }
}
}
#endif

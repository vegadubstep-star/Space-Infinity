#include "UnisonPulseContiguous.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 concat8(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 blep8(__m256 position,__m256 w) noexcept {
    const auto one=_mm256_set1_ps(1.f);
    const auto rising=_mm256_cmp_ps(position,w,_CMP_LT_OQ),falling=_mm256_cmp_ps(position,_mm256_sub_ps(one,w),_CMP_GT_OQ);
    if(!_mm256_movemask_ps(_mm256_or_ps(rising,falling)))return _mm256_setzero_ps();
    const auto x=_mm256_div_ps(_mm256_sub_ps(position,_mm256_and_ps(falling,one)),w),sq=_mm256_mul_ps(x,x);
    const auto start=_mm256_sub_ps(_mm256_sub_ps(_mm256_add_ps(x,x),sq),one);
    const auto end=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(sq,x),x),one);
    return _mm256_or_ps(_mm256_and_ps(rising,start),_mm256_and_ps(falling,end));
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderPulseContiguous(double* phases,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double pitch,double offset,
                   float edge,float level,float width,bool clean,float& raw,float& rawSide) noexcept {
    // Only full eight-lane groups are handled here. All other layouts keep
    // the verified candidate4 four-lane renderer, preserving exact tap order.
    if(total<8||total%8||(reinterpret_cast<std::uintptr_t>(phases)&31u)!=0){renderPulseAvx2(phases[0],phases+1,rates,spread,weights,stereo,total,pitch,offset,edge,level,width,clean,raw,rawSide);return;}
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),lo=_mm256_set1_pd(-1.),hi=_mm256_set1_pd(2.);
    const auto pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(offset);
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),oneF=_mm256_set1_ps(1.f),edge8=_mm256_set1_ps(edge);
    const auto minWidth=_mm256_set1_ps(.0000001f),maxWidth=_mm256_set1_ps(.49f);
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
            if(i==0)renderPulseAvx2(phases[0],phases+1,rates,spread,weights,stereo,total,pitch,offset,edge,level,width,clean,raw,rawSide);
            else renderPulseAvx2(*p,p+1,rates+i,spread+i,weights+i,stereo+i,total-i,pitch,offset,edge,level,width,clean,raw,rawSide);
            return;
        }
        a=_mm256_add_pd(_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(a,zero,_CMP_LT_OQ),one));
        b=_mm256_add_pd(_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(b,zero,_CMP_LT_OQ),one));
        _mm256_store_pd(p,a);_mm256_store_pd(q,b);
        const int mask=_mm256_movemask_pd(_mm256_cmp_pd(a,_mm256_set1_pd(.48),_CMP_LT_OQ))
             |(_mm256_movemask_pd(_mm256_cmp_pd(b,_mm256_set1_pd(.48),_CMP_LT_OQ))<<4);
        auto wave=_mm256_setr_ps(mask&1?1.f:-1.f,mask&2?1.f:-1.f,mask&4?1.f:-1.f,mask&8?1.f:-1.f,
                       mask&16?1.f:-1.f,mask&32?1.f:-1.f,mask&64?1.f:-1.f,mask&128?1.f:-1.f);
        const auto absA=_mm256_andnot_pd(sign,stepA),absB=_mm256_andnot_pd(sign,stepB);
        if(edge>0.f){
            const auto shiftA=_mm256_sub_pd(a,_mm256_set1_pd(.48)),shiftB=_mm256_sub_pd(b,_mm256_set1_pd(.48));
            const auto secondA=_mm256_add_pd(shiftA,_mm256_and_pd(_mm256_cmp_pd(shiftA,zero,_CMP_LT_OQ),one));
            const auto secondB=_mm256_add_pd(shiftB,_mm256_and_pd(_mm256_cmp_pd(shiftB,zero,_CMP_LT_OQ),one));
            const auto w=_mm256_max_ps(minWidth,_mm256_min_ps(concat8(_mm256_cvtpd_ps(absA),_mm256_cvtpd_ps(absB)),maxWidth));
            const auto delta=_mm256_sub_ps(blep8(concat8(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b)),w),
                          blep8(concat8(_mm256_cvtpd_ps(secondA),_mm256_cvtpd_ps(secondB)),w));
            wave=_mm256_add_ps(wave,_mm256_mul_ps(edge8,delta));
        }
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

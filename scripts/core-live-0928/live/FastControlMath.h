#pragma once
#include <immintrin.h>
#include <cmath>
#include <cstdint>
#include <array>
#include <bit>
#include <algorithm>
#ifdef CORE_GIN_BOUNDED
#include "GinBoundedMath.h"
#endif
// Bounded double evaluation, rounded to the original float result. A
// conservative near-midpoint guard falls back to the same scalar library
// expression; cross-platform libm is not guaranteed correctly rounded.
// Candidate must pass native differential checks before use.
namespace fastcoremath {
using D=__m256d;
inline D d(double v){return _mm256_set1_pd(v);}
inline D add(D a,D b){return _mm256_add_pd(a,b);}
inline D sub(D a,D b){return _mm256_sub_pd(a,b);}
inline D mul(D a,D b){return _mm256_mul_pd(a,b);}
inline D abs(D a){return _mm256_andnot_pd(d(-0.),a);}
inline D sine(D x) {
    constexpr double pi=3.14159265358979323846;
    // Input [0,2*pi], direct symmetry. Negative zero is preserved by
    // scalar fallback at tiny magnitudes. Avoid use outside the guard.
    auto y=_mm256_blendv_pd(x,sub(x,d(2*pi)),_mm256_cmp_pd(x,d(pi),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,sub(d(pi),y),_mm256_cmp_pd(y,d(pi*.5),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,sub(d(-pi),y),_mm256_cmp_pd(y,d(-pi*.5),_CMP_LT_OQ));
    auto z=mul(y,y);
    auto p=d(-1./25852016738884976640000.); // -1/23!
    p=add(mul(p,z),d(1./51090942171709440000.));
    p=add(mul(p,z),d(-1./121645100408832000.));
    p=add(mul(p,z),d(1./355687428096000.));
    p=add(mul(p,z),d(-1./1307674368000.));
    p=add(mul(p,z),d(1./6227020800.));
    p=add(mul(p,z),d(-1./39916800.));
    p=add(mul(p,z),d(1./362880.));
    p=add(mul(p,z),d(-1./5040.));
    p=add(mul(p,z),d(1./120.));
    p=add(mul(p,z),d(-1./6.));
    return add(y,mul(mul(y,z),p));
}
inline D exp2(D x){
    auto n=_mm256_round_pd(x,_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC);
    auto r=mul(sub(x,n),d(.693147180559945309417232121458));
    auto p=d(1./6227020800.); // 1/13!
    p=add(mul(p,r),d(1./479001600.));p=add(mul(p,r),d(1./39916800.));
    p=add(mul(p,r),d(1./3628800.));p=add(mul(p,r),d(1./362880.));
    p=add(mul(p,r),d(1./40320.));p=add(mul(p,r),d(1./5040.));
    p=add(mul(p,r),d(1./720.));p=add(mul(p,r),d(1./120.));
    p=add(mul(p,r),d(1./24.));p=add(mul(p,r),d(1./6.));
    p=add(mul(p,r),d(.5));p=add(mul(p,r),d(1));p=add(mul(p,r),d(1));
    auto exponent=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(_mm256_cvttpd_epi32(n),_mm_set1_epi32(1023))),52);
    return mul(p,_mm256_castsi256_pd(exponent));
}
// Midpoint guard uses nearest representable positive floats. Guard 4% of
// adjacent float spacing (far larger than polynomial truncation/error).
// Abnormally tiny results fall back before relying on rounding.
inline int uncertainty(D y,__m128 f) {
    auto b=_mm_and_si128(_mm_castps_si128(f),_mm_set1_epi32(0x7fffffff));
    auto centre=_mm256_cvtps_pd(_mm_castsi128_ps(b));
    auto prev=_mm256_cvtps_pd(_mm_castsi128_ps(_mm_sub_epi32(b,_mm_set1_epi32(1))));
    auto next=_mm256_cvtps_pd(_mm_castsi128_ps(_mm_add_epi32(b,_mm_set1_epi32(1))));
    auto magnitude=abs(y),lo=sub(centre,prev),hi=sub(next,centre);
    auto nearLo=_mm256_cmp_pd(magnitude,sub(centre,mul(d(.46),lo)),_CMP_LT_OQ);
    auto nearHi=_mm256_cmp_pd(magnitude,add(centre,mul(d(.46),hi)),_CMP_GT_OQ);
    auto tiny=_mm256_cmp_pd(magnitude,d(1e-7),_CMP_LT_OQ);
    return _mm256_movemask_pd(_mm256_or_pd(_mm256_or_pd(nearLo,nearHi),tiny));
}
inline unsigned sine8(const double* x,float* out,double scale=1.){
#ifdef CORE_GIN_BOUNDED
    if(ginmath::useBounded)return ginmath::sine8(x,out,scale);
#endif
#ifdef CORE_ORIGINAL_LIBM_ONLY
    for(int i=0;i<8;++i)out[i]=float(scale*std::sin(x[i]));
    return 8;
#endif

    unsigned fallback=0;
    for(int i=0;i<8;i+=4){
        auto v=_mm256_loadu_pd(x+i);auto y=mul(sine(v),d(scale));auto f=_mm256_cvtpd_ps(y);_mm_storeu_ps(out+i,f);
        int mask=uncertainty(y,f)|_mm256_movemask_pd(_mm256_or_pd(_mm256_cmp_pd(v,d(0),_CMP_LT_OQ),_mm256_cmp_pd(v,d(6.2831853071795864769),_CMP_GT_OQ)));
        for(int k=0;k<4;++k)if(mask&(1<<k)){out[i+k]=float(scale*std::sin(x[i+k]));++fallback;}
    }return fallback;
}
inline unsigned exp2eight(const float* x,float* out){
#ifdef CORE_GIN_BOUNDED
    if(ginmath::useBounded)return ginmath::exp2eight(x,out);
#endif
#ifdef CORE_ORIGINAL_LIBM_ONLY
    for(int i=0;i<8;++i)out[i]=std::exp2(x[i]);
    return 8;
#endif

    unsigned fallback=0;
    for(int i=0;i<8;i+=4){
        auto v=_mm256_cvtps_pd(_mm_loadu_ps(x+i));auto y=exp2(v);auto f=_mm256_cvtpd_ps(y);_mm_storeu_ps(out+i,f);
        int mask=uncertainty(y,f)|_mm256_movemask_pd(_mm256_cmp_pd(abs(v),d(8),_CMP_GT_OQ));
        for(int k=0;k<4;++k)if(mask&(1<<k)){out[i+k]=std::exp2(x[i+k]);++fallback;}
    }return fallback;
}
}
namespace fastcoremath {
inline D reducedTanh(D x){
    auto z=mul(x,x);
    auto p=add(z,d(990.));p=add(mul(p,z),d(135135.));p=add(mul(p,z),d(4729725.));p=add(mul(p,z),d(34459425.));
    auto q=add(mul(d(45.),z),d(13860.));q=add(mul(q,z),d(945945.));q=add(mul(q,z),d(16216200.));q=add(mul(q,z),d(34459425.));
    return _mm256_div_pd(mul(x,p),q);
}
inline D tanhCandidate(D x){
    auto large=_mm256_cmp_pd(abs(x),d(1),_CMP_GT_OQ);
    if(!_mm256_movemask_pd(large))return reducedTanh(x);
    auto t=reducedTanh(mul(x,d(.25)));
    t=_mm256_div_pd(add(t,t),add(d(1),mul(t,t)));
    t=_mm256_div_pd(add(t,t),add(d(1),mul(t,t)));
    return t;
}
inline unsigned tanh8(const float* x,float* out) {
#ifdef CORE_GIN_BOUNDED
    if(ginmath::useBounded){
        const auto v=_mm256_loadu_ps(x);
        const int outside=_mm256_movemask_ps(_mm256_cmp_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),v),_mm256_set1_ps(4.f),_CMP_NLE_UQ));
        _mm256_storeu_ps(out,ginmath::tanh8(v));return std::popcount(unsigned(outside));
    }
#endif
#ifdef CORE_ORIGINAL_LIBM_ONLY
    for(int i=0;i<8;++i)out[i]=std::tanh(x[i]);
    return 8;
#endif

    unsigned fallback=0;
    for(int i=0;i<8;i+=4){
        auto v=_mm256_cvtps_pd(_mm_loadu_ps(x+i));auto y=tanhCandidate(v);auto f=_mm256_cvtpd_ps(y);_mm_storeu_ps(out+i,f);
        int mask=uncertainty(y,f)|_mm256_movemask_pd(_mm256_cmp_pd(abs(v),d(4),_CMP_GT_OQ));
        for(int k=0;k<4;++k)if(mask&(1<<k)){out[i+k]=std::tanh(x[i+k]);++fallback;}
    }return fallback;
}
}


#pragma once
#include "AnalogueCircuit.h"
#include <algorithm>
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace infinity {
inline float plainPulse(double wrappedPhase,double increment,float edgeAmount) noexcept {
    const float pulse=wrappedPhase<.48?1.f:-1.f;
    if(edgeAmount<=0.f)return pulse;
    return pulse+edgeAmount*(analoguePolyBlep(wrappedPhase,increment)-analoguePolyBlep(wrappedPhase-.48,increment));
}
#if defined(__SSE2__) || defined(_M_X64)
inline __m128 pulseBlepPair(__m128 position,__m128 width) noexcept {
    const auto one=_mm_set1_ps(1.f);
    const auto rising=_mm_cmplt_ps(position,width);
    const auto falling=_mm_cmpgt_ps(position,_mm_sub_ps(one,width));
    if((_mm_movemask_ps(_mm_or_ps(rising,falling))&3)==0)return _mm_setzero_ps();
    const auto x=_mm_div_ps(_mm_sub_ps(position,_mm_and_ps(falling,one)),width);
    const auto square=_mm_mul_ps(x,x);
    const auto start=_mm_sub_ps(_mm_sub_ps(_mm_add_ps(x,x),square),one);
    const auto end=_mm_add_ps(_mm_add_ps(_mm_add_ps(square,x),x),one);
    return _mm_or_ps(_mm_and_ps(rising,start),_mm_and_ps(falling,end));
}
// Two independent taps. Fall back without touching state for increments that
// cannot be wrapped with a single correction. Mixing remains scalar/ordered.
inline bool advancePulsePair(double* phases,const double* rates,const double* spread,
                             double rate,double detuneOffset,float edgeAmount,
                             double* increments,float* pulses) noexcept {
    const auto one=_mm_set1_pd(1.);
    const auto zero=_mm_setzero_pd();
    const auto detune=_mm_add_pd(one,_mm_mul_pd(_mm_set1_pd(detuneOffset),_mm_loadu_pd(spread)));
    const auto step=_mm_mul_pd(_mm_mul_pd(_mm_set1_pd(rate),_mm_loadu_pd(rates)),detune);
    const auto next=_mm_add_pd(_mm_loadu_pd(phases),step);
    if(_mm_movemask_pd(_mm_and_pd(_mm_cmpge_pd(next,_mm_set1_pd(-1.)),
                                 _mm_cmplt_pd(next,_mm_set1_pd(2.))))!=3)return false;
    const auto wrapped=_mm_add_pd(_mm_sub_pd(next,_mm_and_pd(_mm_cmpge_pd(next,one),one)),
                                  _mm_and_pd(_mm_cmplt_pd(next,zero),one));
    _mm_storeu_pd(phases,wrapped);
    _mm_storeu_pd(increments,step);
    const int mask=_mm_movemask_pd(_mm_cmplt_pd(wrapped,_mm_set1_pd(.48)));
    auto result=_mm_setr_ps(mask&1?1.f:-1.f,mask&2?1.f:-1.f,0.f,0.f);
    if(edgeAmount>0.f){
        const auto shift=_mm_sub_pd(wrapped,_mm_set1_pd(.48));
        const auto second=_mm_add_pd(shift,_mm_and_pd(_mm_cmplt_pd(shift,zero),one));
        const auto absoluteStep=_mm_andnot_pd(_mm_set1_pd(-0.),step);
        const auto width=_mm_max_ps(_mm_set1_ps(.0000001f),_mm_min_ps(_mm_cvtpd_ps(absoluteStep),_mm_set1_ps(.49f)));
        const auto delta=_mm_sub_ps(pulseBlepPair(_mm_cvtpd_ps(wrapped),width),
                                    pulseBlepPair(_mm_cvtpd_ps(second),width));
        result=_mm_add_ps(result,_mm_mul_ps(_mm_set1_ps(edgeAmount),delta));
    }
    _mm_storel_epi64(reinterpret_cast<__m128i*>(pulses),_mm_castps_si128(result));
    return true;
}
#endif
}

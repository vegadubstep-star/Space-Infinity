#pragma once
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
namespace infinity {
inline float plainSmoothWave(double phase,int shape) noexcept{
    if(shape==2)return std::sin(float(6.283185307179586476925286766559*phase));
    return float(4*std::abs(phase-.5)-1);
}
#if defined(__SSE2__) || defined(_M_X64)
// Keep the exact scalar sine/triangle transfer and phase accumulation.
// Only the two independent phase advances and wrapping are vectorised.
inline bool advanceSmoothPair(double* phases,const double* rates,const double* spread,
                              double rate,double detuneOffset,int shape,
                              double* increments,float* samples) noexcept{
    const auto one=_mm_set1_pd(1.),zero=_mm_setzero_pd();
    const auto detune=_mm_add_pd(one,_mm_mul_pd(_mm_set1_pd(detuneOffset),_mm_loadu_pd(spread)));
    const auto step=_mm_mul_pd(_mm_mul_pd(_mm_set1_pd(rate),_mm_loadu_pd(rates)),detune);
    const auto next=_mm_add_pd(_mm_loadu_pd(phases),step);
    if(_mm_movemask_pd(_mm_and_pd(_mm_cmpge_pd(next,_mm_set1_pd(-1.)),_mm_cmplt_pd(next,_mm_set1_pd(2.))))!=3)return false;
    const auto wrapped=_mm_add_pd(_mm_sub_pd(next,_mm_and_pd(_mm_cmpge_pd(next,one),one)),_mm_and_pd(_mm_cmplt_pd(next,zero),one));
    _mm_storeu_pd(phases,wrapped);_mm_storeu_pd(increments,step);
    samples[0]=plainSmoothWave(phases[0],shape);samples[1]=plainSmoothWave(phases[1],shape);
    return true;
}
#endif
}

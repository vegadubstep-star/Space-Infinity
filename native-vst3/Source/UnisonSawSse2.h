#pragma once
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
inline bool advanceSawPair(double* phases,const double* rates,const double* spread,
                           double rate,double detuneOffset,float edgeAmount,
                           double* increments,float* saws) noexcept {
    const auto one=_mm_set1_pd(1.0);
    const auto detune=_mm_add_pd(one,_mm_mul_pd(_mm_set1_pd(detuneOffset),_mm_loadu_pd(spread)));
    const auto step=_mm_mul_pd(_mm_mul_pd(_mm_set1_pd(rate),_mm_loadu_pd(rates)),detune);
    const auto next=_mm_add_pd(_mm_loadu_pd(phases),step);
    // One correction is sufficient in this range. Larger steps use the scalar phase wrap.
    if(_mm_movemask_pd(_mm_and_pd(_mm_cmpge_pd(next,_mm_set1_pd(-1.0)),
                                 _mm_cmplt_pd(next,_mm_set1_pd(2.0))))!=3)return false;
    const auto wrapped=_mm_add_pd(_mm_sub_pd(next,_mm_and_pd(_mm_cmpge_pd(next,one),one)),
                                  _mm_and_pd(_mm_cmplt_pd(next,_mm_setzero_pd()),one));
    _mm_storeu_pd(phases,wrapped);
    _mm_storeu_pd(increments,step);
    auto saw=_mm_cvtpd_ps(_mm_sub_pd(_mm_add_pd(wrapped,wrapped),one));
    if(edgeAmount!=0.f){
        const auto position=_mm_cvtpd_ps(wrapped);
        const auto oneFloat=_mm_set1_ps(1.f);
        const auto absoluteStep=_mm_andnot_pd(_mm_set1_pd(-0.0),step);
        const auto width=_mm_max_ps(_mm_set1_ps(.0000001f),_mm_min_ps(_mm_cvtpd_ps(absoluteStep),_mm_set1_ps(.49f)));
        const auto rising=_mm_cmplt_ps(position,width);
        const auto falling=_mm_cmpgt_ps(position,_mm_sub_ps(oneFloat,width));
        if((_mm_movemask_ps(_mm_or_ps(rising,falling))&3)!=0){
            const auto numerator=_mm_sub_ps(position,_mm_and_ps(falling,oneFloat));
            const auto x=_mm_div_ps(numerator,width);
            const auto square=_mm_mul_ps(x,x);
            const auto start=_mm_sub_ps(_mm_sub_ps(_mm_add_ps(x,x),square),oneFloat);
            const auto end=_mm_add_ps(_mm_add_ps(_mm_add_ps(square,x),x),oneFloat);
            const auto correction=_mm_or_ps(_mm_and_ps(rising,start),_mm_and_ps(falling,end));
            saw=_mm_sub_ps(saw,_mm_mul_ps(_mm_set1_ps(edgeAmount),correction));
        }
    }
    _mm_storel_epi64(reinterpret_cast<__m128i*>(saws),_mm_castps_si128(saw));
    return true;
}
#endif

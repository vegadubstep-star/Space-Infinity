#pragma once
#include "CircuitVoicing.h"
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#endif
namespace infinity {
inline std::array<float,2> circuitVoicingPair(CircuitVoicing& v,float l,float r,float signature,float density) noexcept {
    const double middle=-.18+.46*signature+.36*density,brilliance=.085-.11*signature-.055*density;
#if defined(__SSE2__) || defined(_M_X64)
    const auto x=_mm_setr_pd(double(l),double(r));
    auto previous=_mm_loadu_pd(v.dcIn.data()),out=_mm_loadu_pd(v.dcOut.data());
    const auto clean=_mm_add_pd(_mm_sub_pd(x,previous),_mm_mul_pd(_mm_set1_pd(v.dc),out));
    _mm_storeu_pd(v.dcIn.data(),x);_mm_storeu_pd(v.dcOut.data(),clean);
    auto advance=[&](std::array<double,2>& state,double pole){
        const auto z=_mm_loadu_pd(state.data());
        const auto next=_mm_add_pd(z,_mm_mul_pd(_mm_set1_pd(pole),_mm_sub_pd(clean,z)));
        _mm_storeu_pd(state.data(),next);return next;
    };
    auto bass=advance(v.bass,v.low),mud=advance(v.mud,v.mid),air=advance(v.air,v.high);
    auto signal=_mm_add_pd(clean,_mm_mul_pd(_mm_set1_pd(middle),_mm_sub_pd(mud,bass)));
    signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(brilliance),_mm_sub_pd(clean,air)));
    signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(.025),bass));
    alignas(16) float result[4];_mm_store_ps(result,_mm_cvtpd_ps(signal));return {result[0],result[1]};
#elif defined(__aarch64__) || defined(_M_ARM64)
    {
    #if defined(__clang__)
    #pragma clang fp contract(off)
    #endif
    double inputs[]{double(l),double(r)};
    const auto x=vld1q_f64(inputs);
    const auto clean=vaddq_f64(vsubq_f64(x,vld1q_f64(v.dcIn.data())),vmulq_n_f64(vld1q_f64(v.dcOut.data()),v.dc));
    vst1q_f64(v.dcIn.data(),x);vst1q_f64(v.dcOut.data(),clean);
    auto advance=[&](std::array<double,2>& state,double pole){
        const auto z=vld1q_f64(state.data());
        const auto next=vaddq_f64(z,vmulq_n_f64(vsubq_f64(clean,z),pole));
        vst1q_f64(state.data(),next);return next;
    };
    auto bass=advance(v.bass,v.low),mud=advance(v.mud,v.mid),air=advance(v.air,v.high);
    auto signal=vaddq_f64(clean,vmulq_n_f64(vsubq_f64(mud,bass),middle));
    signal=vaddq_f64(signal,vmulq_n_f64(vsubq_f64(clean,air),brilliance));
    signal=vaddq_f64(signal,vmulq_n_f64(bass,.025));
    std::array<float,2> result;vst1_f32(result.data(),vcvt_f32_f64(signal));return result;
    }
#else
    return {v.process(l,0,signature,density),v.process(r,1,signature,density)};
#endif
}
}

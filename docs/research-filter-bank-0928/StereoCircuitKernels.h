#pragma once
#include "AnalogueCircuit.h"
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#endif
namespace infinity {
// Original algebra, same double precision integrator state and exact
// operations, two independent stereo channels in vector lanes.
inline std::array<float,2> svfStereoPair(const PreparedAnalogueSvf& q,float m,float s,double* mid,double* side,int response) noexcept {
#if defined(__SSE2__) || defined(_M_X64)
    const auto a=_mm_loadu_pd(mid),b=_mm_loadu_pd(side);
    const auto z1=_mm_unpacklo_pd(a,b),z2=_mm_unpackhi_pd(a,b),x=_mm_setr_pd(double(m),double(s));
    const auto g=_mm_set1_pd(q.g);
    const auto band=_mm_mul_pd(_mm_add_pd(z1,_mm_mul_pd(g,_mm_sub_pd(x,z2))),_mm_set1_pd(q.reciprocal));
    const auto low=_mm_add_pd(z2,_mm_mul_pd(g,band));
    const auto next1=_mm_sub_pd(_mm_add_pd(band,band),z1),next2=_mm_sub_pd(_mm_add_pd(low,low),z2);
    _mm_storeu_pd(mid,_mm_unpacklo_pd(next1,next2));_mm_storeu_pd(side,_mm_unpackhi_pd(next1,next2));
    const auto result=response==0?low:response==1?_mm_sub_pd(_mm_sub_pd(x,_mm_mul_pd(_mm_set1_pd(q.damping),band)),low):band;
    alignas(16) float out[4];_mm_store_ps(out,_mm_cvtpd_ps(result));return {out[0],out[1]};
#elif defined(__aarch64__) || defined(_M_ARM64)
    const auto a=vld1q_f64(mid),b=vld1q_f64(side);
    const auto z1=vzip1q_f64(a,b),z2=vzip2q_f64(a,b);
    const double inputs[]{double(m),double(s)};const auto x=vld1q_f64(inputs);
    const auto g=vdupq_n_f64(q.g);
    const auto band=vmulq_f64(vaddq_f64(z1,vmulq_f64(g,vsubq_f64(x,z2))),vdupq_n_f64(q.reciprocal));
    const auto low=vaddq_f64(z2,vmulq_f64(g,band));
    const auto next1=vsubq_f64(vaddq_f64(band,band),z1),next2=vsubq_f64(vaddq_f64(low,low),z2);
    vst1q_f64(mid,vzip1q_f64(next1,next2));vst1q_f64(side,vzip2q_f64(next1,next2));
    const auto result=response==0?low:response==1?vsubq_f64(vsubq_f64(x,vmulq_n_f64(band,q.damping)),low):band;
    std::array<float,2> out;vst1_f32(out.data(),vcvt_f32_f64(result));return out;
#else
    return {q.process(m,mid)[size_t(response)],q.process(s,side)[size_t(response)]};
#endif
}

// Stereo pair remains two independent circuit histories. No mixed-channel
// feedback or change in coefficients. Alternative tanh only for measurement.
inline std::array<float,2> colourPair(AnalogueColour& v,const AnalogueColourSettings& s,float l,float r) noexcept {
    if(!s.active)return {l,r};
#if defined(__SSE2__) || defined(_M_X64)
    const auto load=[](const std::array<float,2>& x){return _mm_castsi128_ps(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(x.data())));};
    const auto store=[](std::array<float,2>& x,__m128 value){_mm_storel_epi64(reinterpret_cast<__m128i*>(x.data()),_mm_castps_si128(value));};
    const auto x=_mm_setr_ps(l,r,0,0),memory=_mm_set1_ps(s.memory);
    auto state=load(v.memory);
    state=_mm_add_ps(state,_mm_mul_ps(_mm_set1_ps(s.memorySlew),_mm_sub_ps(_mm_add_ps(x,_mm_mul_ps(memory,state)),state)));
    store(v.memory,state);
    const auto fed=_mm_mul_ps(_mm_add_ps(x,_mm_mul_ps(memory,state)),_mm_set1_ps(1-s.memory));
    auto shaped=fed;
    if(s.distort){
        const auto angle=_mm_mul_ps(_mm_add_ps(fed,_mm_set1_ps(s.bias)),_mm_set1_ps(s.gain));
        alignas(16) float args[4];_mm_store_ps(args,angle);
        const auto t=_mm_setr_ps(std::tanh(args[0]),std::tanh(args[1]),0,0);
        const auto sat=_mm_mul_ps(_mm_sub_ps(t,_mm_set1_ps(s.centre)),_mm_set1_ps(s.normalisation));
        shaped=s.shapeWet>=1?sat:_mm_add_ps(fed,_mm_mul_ps(_mm_set1_ps(s.shapeWet),_mm_sub_ps(sat,fed)));
    }
    const auto ac=_mm_add_ps(_mm_sub_ps(shaped,load(v.input)),_mm_mul_ps(_mm_set1_ps(s.dcCoefficient),load(v.output)));
    store(v.input,shaped);store(v.output,ac);
    const auto y=_mm_add_ps(shaped,_mm_mul_ps(_mm_set1_ps(s.wet),_mm_sub_ps(ac,shaped)));
    std::array<float,2> out;store(out,y);return out;
#elif defined(__aarch64__) || defined(_M_ARM64)
    const float in[]{l,r};const auto x=vld1_f32(in);
    auto state=vld1_f32(v.memory.data());
    state=vadd_f32(state,vmul_n_f32(vsub_f32(vadd_f32(x,vmul_n_f32(state,s.memory)),state),s.memorySlew));
    vst1_f32(v.memory.data(),state);
    const auto fed=vmul_n_f32(vadd_f32(x,vmul_n_f32(state,s.memory)),1-s.memory);
    auto shaped=fed;
    if(s.distort){
        const auto angle=vmul_n_f32(vadd_f32(fed,vdup_n_f32(s.bias)),s.gain);
        float arg[2];vst1_f32(arg,angle);
        const float satArgs[]{std::tanh(arg[0]),std::tanh(arg[1])};
        const auto sat=vmul_n_f32(vsub_f32(vld1_f32(satArgs),vdup_n_f32(s.centre)),s.normalisation);
        shaped=s.shapeWet>=1?sat:vadd_f32(fed,vmul_n_f32(vsub_f32(sat,fed),s.shapeWet));
    }
    const auto ac=vadd_f32(vsub_f32(shaped,vld1_f32(v.input.data())),vmul_n_f32(vld1_f32(v.output.data()),s.dcCoefficient));
    vst1_f32(v.input.data(),shaped);vst1_f32(v.output.data(),ac);
    std::array<float,2> out;vst1_f32(out.data(),vadd_f32(shaped,vmul_n_f32(vsub_f32(ac,shaped),s.wet)));return out;
#else
    return {v.process(l,s,0),v.process(r,s,1)};
#endif
}

}


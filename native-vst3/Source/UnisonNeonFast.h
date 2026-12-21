#pragma once
// Original ARM64 port of the existing two-tap phase and BLEP algorithm.
// Not a production change until tested in native macOS and measured.
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#include <cmath>
namespace infinity::neon {
inline bool advancePair(const double* phases,const double* rates,const double* spread,
                        double rate,double detuneOffset,float64x2_t& wrapped,float64x2_t& step) noexcept{
    const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.);
    const auto detune=vaddq_f64(one,vmulq_f64(vdupq_n_f64(detuneOffset),vld1q_f64(spread)));
    step=vmulq_f64(vmulq_f64(vdupq_n_f64(rate),vld1q_f64(rates)),detune);
    const auto next=vaddq_f64(vld1q_f64(phases),step);
    const auto valid=vandq_u64(vcgeq_f64(next,vdupq_n_f64(-1.)),vcltq_f64(next,vdupq_n_f64(2.)));
    if(!(vgetq_lane_u64(valid,0)&&vgetq_lane_u64(valid,1)))return false;
    wrapped=vaddq_f64(vsubq_f64(next,vbslq_f64(vcgeq_f64(next,one),one,zero)),
                      vbslq_f64(vcltq_f64(next,zero),one,zero));
    return true;
}
inline float32x2_t blep(float32x2_t phase,float32x2_t width) noexcept{
    const auto one=vdup_n_f32(1.f),zero=vdup_n_f32(0.f);
    const auto rising=vclt_f32(phase,width),falling=vcgt_f32(phase,vsub_f32(one,width));
    const auto edges=vorr_u32(rising,falling);
    if(!(vget_lane_u32(edges,0)||vget_lane_u32(edges,1)))return zero;
    const auto x=vdiv_f32(vsub_f32(phase,vbsl_f32(falling,one,zero)),width);
    const auto square=vmul_f32(x,x);
    const auto start=vsub_f32(vsub_f32(vadd_f32(x,x),square),one);
    const auto end=vadd_f32(vadd_f32(vadd_f32(square,x),x),one);
    return vbsl_f32(rising,start,vbsl_f32(falling,end,zero));
}
inline float32x2_t widths(float64x2_t step) noexcept{
    return vmax_f32(vdup_n_f32(.0000001f),vmin_f32(vcvt_f32_f64(vabsq_f64(step)),vdup_n_f32(.49f)));
}
inline bool saw(double* phases,const double* rates,const double* spread,double rate,
                double offset,float edge,double* increments,float* samples) noexcept{
    float64x2_t wrapped,step;
    if(!advancePair(phases,rates,spread,rate,offset,wrapped,step))return false;
    auto wave=vcvt_f32_f64(vsubq_f64(vaddq_f64(wrapped,wrapped),vdupq_n_f64(1.)));
    if(edge!=0.f)wave=vsub_f32(wave,vmul_n_f32(blep(vcvt_f32_f64(wrapped),widths(step)),edge));
    vst1q_f64(phases,wrapped);vst1q_f64(increments,step);vst1_f32(samples,wave);
    return true;
}
inline bool pulse(double* phases,const double* rates,const double* spread,double rate,
                  double offset,float edge,double* increments,float* samples) noexcept{
    float64x2_t wrapped,step;
    if(!advancePair(phases,rates,spread,rate,offset,wrapped,step))return false;
    const auto duty=vdupq_n_f64(.48),zero=vdupq_n_f64(0.),one=vdupq_n_f64(1.);
    auto wave=vcvt_f32_f64(vbslq_f64(vcltq_f64(wrapped,duty),one,vdupq_n_f64(-1.)));
    if(edge>0.f){
        const auto shift=vsubq_f64(wrapped,duty);
        const auto second=vaddq_f64(shift,vbslq_f64(vcltq_f64(shift,zero),one,zero));
        const auto w=widths(step);
        const auto correction=vsub_f32(blep(vcvt_f32_f64(wrapped),w),blep(vcvt_f32_f64(second),w));
        wave=vadd_f32(wave,vmul_n_f32(correction,edge));
    }
    vst1q_f64(phases,wrapped);vst1q_f64(increments,step);vst1_f32(samples,wave);
    return true;
}
inline bool smooth(double* phases,const double* rates,const double* spread,double rate,
                   double offset,int shape,double* increments,float* samples) noexcept{
    float64x2_t wrapped,step;
    if(!advancePair(phases,rates,spread,rate,offset,wrapped,step))return false;
    vst1q_f64(phases,wrapped);vst1q_f64(increments,step);
    if(shape==2){
        samples[0]=std::sin(float(6.283185307179586476925286766559*phases[0]));
        samples[1]=std::sin(float(6.283185307179586476925286766559*phases[1]));
    }else{
        const auto v=vsubq_f64(vmulq_n_f64(vabsq_f64(vsubq_f64(wrapped,vdupq_n_f64(.5))),4.),vdupq_n_f64(1.));
        vst1_f32(samples,vcvt_f32_f64(v));
    }
    return true;
}
}
#endif

#pragma once
#include "UnisonNeonFast.h"
// Original degree-17 double polynomial with existing float angle rounding.
// Native candidate 5 probe verified one million pairs against rounded double.
#if defined(__aarch64__) || defined(_M_ARM64)
namespace infinity::neon {
inline bool preciseSine(double* phases,const double* rates,const double* spread,double rate,
                 double offset,double* increments,float* samples) noexcept{
    #if defined(__clang__)
    #pragma clang fp contract(off)
#endif
    float64x2_t wrapped,step;
    if(!infinity::neon::advancePair(phases,rates,spread,rate,offset,wrapped,step))return false;
    constexpr double pi=3.1415926535897932384626433832795;
    const auto angle=vcvt_f64_f32(vcvt_f32_f64(vmulq_n_f64(wrapped,2*pi)));
    const auto reflect=vsubq_f64(vdupq_n_f64(pi),angle),last=vsubq_f64(angle,vdupq_n_f64(2*pi));
    auto x=vbslq_f64(vcgtq_f64(angle,vdupq_n_f64(.5*pi)),reflect,angle);
    x=vbslq_f64(vcgtq_f64(angle,vdupq_n_f64(1.5*pi)),last,x);
    auto z=vmulq_f64(x,x),p=vdupq_n_f64(1./355687428096000.);
    p=vaddq_f64(vdupq_n_f64(-1./1307674368000.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./6227020800.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./39916800.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./362880.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./5040.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./120.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./6.),vmulq_f64(z,p));
    auto wave=vcvt_f32_f64(vmulq_f64(x,vaddq_f64(vdupq_n_f64(1.),vmulq_f64(z,p))));
    vst1q_f64(phases,wrapped);vst1q_f64(increments,step);vst1_f32(samples,wave);return true;
}
}
#endif

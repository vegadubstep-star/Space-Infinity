#pragma once
#include "UnisonNeonContiguous.h"
namespace infinity::temporal {
#if defined(__aarch64__) || defined(_M_ARM64)
// Native ARM64 research draft: same double phase, original NEON BLEP4,
// separate floating-point operations and ordered accumulation. Native
// compilation, exact parity, timing and full scheduling are NOT verified.
inline float32x4_t sumTransposeNeon4(const float32x4_t* x,float32x4_t acc) noexcept {
 const auto a=vtrnq_f32(x[0],x[1]),b=vtrnq_f32(x[2],x[3]);
 acc=vaddq_f32(acc,vcombine_f32(vget_low_f32(a.val[0]),vget_low_f32(b.val[0])));
 acc=vaddq_f32(acc,vcombine_f32(vget_low_f32(a.val[1]),vget_low_f32(b.val[1])));
 acc=vaddq_f32(acc,vcombine_f32(vget_high_f32(a.val[0]),vget_high_f32(b.val[0])));
 acc=vaddq_f32(acc,vcombine_f32(vget_high_f32(a.val[1]),vget_high_f32(b.val[1])));
 return acc;
}
inline void transposeNeonSaw8(double* phases,const double* ratios,const float* weights,const float* stereo,
 const double* pitch,float edge,const float* level,const float* width,float* raw,float* side) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.);
 for(int i=0;i<16;i+=4){
    auto a=vld1q_f64(phases+i),b=vld1q_f64(phases+i+2);
    const auto ra=vld1q_f64(ratios+i),rb=vld1q_f64(ratios+i+2);
    const auto wgt=vld1q_f32(weights+i),st=vld1q_f32(stereo+i);
    for(int base=0;base<8;base+=4){
      float32x4_t m[4],s[4];
      for(int j=0;j<4;++j){
        const int t=base+j;
        const auto da=vmulq_n_f64(ra,pitch[t]),db=vmulq_n_f64(rb,pitch[t]);
        a=vaddq_f64(a,da);b=vaddq_f64(b,db);
        a=vsubq_f64(a,vbslq_f64(vcgeq_f64(a,one),one,zero));
        b=vsubq_f64(b,vbslq_f64(vcgeq_f64(b,one),one,zero));
        const auto p=vcombine_f32(vcvt_f32_f64(a),vcvt_f32_f64(b));
        auto wave=vcombine_f32(vcvt_f32_f64(vsubq_f64(vaddq_f64(a,a),one)),
                              vcvt_f32_f64(vsubq_f64(vaddq_f64(b,b),one)));
        if(edge!=0.f){
          const auto w=vmaxq_f32(vdupq_n_f32(.0000001f),vminq_f32(vcombine_f32(vcvt_f32_f64(da),vcvt_f32_f64(db)),vdupq_n_f32(.49f)));
          const auto c=contiguousneon::blep4(p,w);
          wave=vsubq_f32(wave,vmulq_n_f32(c,edge));
        }
        m[j]=vmulq_f32(wave,vmulq_n_f32(wgt,level[t]));
        s[j]=vmulq_f32(vmulq_n_f32(m[j],width[t]),st);
      }
      vst1q_f32(raw+base,sumTransposeNeon4(m,vld1q_f32(raw+base)));
      vst1q_f32(side+base,sumTransposeNeon4(s,vld1q_f32(side+base)));
    }
    vst1q_f64(phases+i,a);vst1q_f64(phases+i+2,b);
 }
}
#endif
}

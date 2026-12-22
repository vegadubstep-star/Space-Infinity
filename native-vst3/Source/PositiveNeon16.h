#pragma once
#include "UnisonNeonContiguous.h"
namespace infinity::positiveNeon {
#if defined(__aarch64__) || defined(_M_ARM64)
// Exact specialized common branch. Caller proves 8 or 16 taps, positive bound
// .5, normalized previous phases, no local detune offset, no zero gains,
// width>0; fallback remains original. No phase or anti-alias reduction.
template<bool Pulse,int Count=16> inline void render16(double* phase,const double* rate,
    const float* weights,const float* stereo,double pitch,float edge,float level,
    float width,float& raw,float& side) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 static_assert(Count==8||Count==16);
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.),duty=vdupq_n_f64(.48);
 for(int i=0;i<Count;i+=4){
  const auto sa=vmulq_n_f64(vld1q_f64(rate+i),pitch),sb=vmulq_n_f64(vld1q_f64(rate+i+2),pitch);
  auto a=vaddq_f64(vld1q_f64(phase+i),sa),b=vaddq_f64(vld1q_f64(phase+i+2),sb);
  a=vsubq_f64(a,vbslq_f64(vcgeq_f64(a,one),one,zero));
  b=vsubq_f64(b,vbslq_f64(vcgeq_f64(b,one),one,zero));
  vst1q_f64(phase+i,a);vst1q_f64(phase+i+2,b);
  const auto p=vcombine_f32(vcvt_f32_f64(a),vcvt_f32_f64(b));
  float32x4_t wave;
  if constexpr(Pulse){
   wave=vcombine_f32(vcvt_f32_f64(vbslq_f64(vcltq_f64(a,duty),one,vdupq_n_f64(-1.))),
                     vcvt_f32_f64(vbslq_f64(vcltq_f64(b,duty),one,vdupq_n_f64(-1.))));
  }else wave=vcombine_f32(vcvt_f32_f64(vsubq_f64(vaddq_f64(a,a),one)),
                          vcvt_f32_f64(vsubq_f64(vaddq_f64(b,b),one)));
  if(Pulse?edge>0.f:edge!=0.f){
   const auto w=vmaxq_f32(vdupq_n_f32(.0000001f),vminq_f32(vcombine_f32(vcvt_f32_f64(sa),vcvt_f32_f64(sb)),vdupq_n_f32(.49f)));
   const auto c=contiguousneon::blep4(p,w);
   if constexpr(Pulse){
    const auto aa=vsubq_f64(a,duty),bb=vsubq_f64(b,duty);
    const auto aw=vaddq_f64(aa,vbslq_f64(vcltq_f64(aa,zero),one,zero)),bw=vaddq_f64(bb,vbslq_f64(vcltq_f64(bb,zero),one,zero));
    wave=vaddq_f32(wave,vmulq_n_f32(vsubq_f32(c,contiguousneon::blep4(vcombine_f32(vcvt_f32_f64(aw),vcvt_f32_f64(bw)),w)),edge));
   }else wave=vsubq_f32(wave,vmulq_n_f32(c,edge));
  }
  const auto m=vmulq_f32(wave,vmulq_n_f32(vld1q_f32(weights+i),level));
  const auto s=vmulq_f32(vmulq_n_f32(m,width),vld1q_f32(stereo+i));
  float mm[4],ss[4];vst1q_f32(mm,m);vst1q_f32(ss,s);
  for(int j=0;j<4;++j)raw+=mm[j];
  for(int j=0;j<4;++j)side+=ss[j];
 }
}
#endif
}

#pragma once
#include "PositiveNeon16.h"
#include "PackedMip0.h"
// Research only; no production dispatch. Four independent MIDI notes on NEON
// lanes, all sixteen taps, original phase double precision and float ordered
// accumulations. Same canonical phase arrays are authoritative on return.
namespace infinity::positiveNeonNotePacket {
#if defined(__aarch64__) || defined(_M_ARM64)
struct alignas(16) Bank4 {double p[16][4];};
inline void transpose(const double* a,const double* b,const double* c,const double* d,
                      double* x,double* y) noexcept {
 const auto A=vld1q_f64(a),B=vld1q_f64(b),C=vld1q_f64(c),D=vld1q_f64(d);
 vst1q_f64(x,vzip1q_f64(A,B));vst1q_f64(y,vzip2q_f64(A,B));
 vst1q_f64(x+2,vzip1q_f64(C,D));vst1q_f64(y+2,vzip2q_f64(C,D));
}
inline void load(Bank4& b,double* const* phases) noexcept {
 for(int t=0;t<16;t+=2)transpose(phases[0]+t,phases[1]+t,phases[2]+t,phases[3]+t,b.p[t],b.p[t+1]);
}
inline void store(const Bank4& b,double* const* phases) noexcept {
 for(int t=0;t<16;t+=2){
  const auto a=vld1q_f64(b.p[t]),c=vld1q_f64(b.p[t]+2);
  const auto q=vld1q_f64(b.p[t+1]),d=vld1q_f64(b.p[t+1]+2);
  vst1q_f64(phases[0]+t,vzip1q_f64(a,q));vst1q_f64(phases[1]+t,vzip2q_f64(a,q));
  vst1q_f64(phases[2]+t,vzip1q_f64(c,d));vst1q_f64(phases[3]+t,vzip2q_f64(c,d));
 }
}
template<bool Pulse> inline void render(double* const phases[4],const double* ratios,
 const float* weight,const float* stereo,const double* pitch,float edge,const float* level,
 const float* width,float* raw,float* side) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 Bank4 bank;load(bank,phases);
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.),duty=vdupq_n_f64(.48);
 const auto pa=vld1q_f64(pitch),pb=vld1q_f64(pitch+2);
 const auto gain=vld1q_f32(level),widths=vld1q_f32(width);
 auto m=vld1q_f32(raw),s=vld1q_f32(side);
 for(int i=0;i<16;++i){
  const auto sa=vmulq_n_f64(pa,ratios[i]),sb=vmulq_n_f64(pb,ratios[i]);
  auto a=vaddq_f64(vld1q_f64(bank.p[i]),sa),b=vaddq_f64(vld1q_f64(bank.p[i]+2),sb);
  a=vsubq_f64(a,vbslq_f64(vcgeq_f64(a,one),one,zero));
  b=vsubq_f64(b,vbslq_f64(vcgeq_f64(b,one),one,zero));
  vst1q_f64(bank.p[i],a);vst1q_f64(bank.p[i]+2,b);
  const auto p=vcombine_f32(vcvt_f32_f64(a),vcvt_f32_f64(b));
  float32x4_t wave;
  if constexpr(Pulse){
   const auto minus=vdupq_n_f64(-1.);
   wave=vcombine_f32(vcvt_f32_f64(vbslq_f64(vcltq_f64(a,duty),one,minus)),
                     vcvt_f32_f64(vbslq_f64(vcltq_f64(b,duty),one,minus)));
  }else wave=vcombine_f32(vcvt_f32_f64(vsubq_f64(vaddq_f64(a,a),one)),vcvt_f32_f64(vsubq_f64(vaddq_f64(b,b),one)));
  if(Pulse?edge>0.f:edge!=0.f){
   const auto w=vmaxq_f32(vdupq_n_f32(.0000001f),vminq_f32(vcombine_f32(vcvt_f32_f64(sa),vcvt_f32_f64(sb)),vdupq_n_f32(.49f)));
   const auto c=contiguousneon::blep4(p,w);
   if constexpr(Pulse){
    const auto aa=vsubq_f64(a,duty),bb=vsubq_f64(b,duty);
    const auto aw=vaddq_f64(aa,vbslq_f64(vcltq_f64(aa,zero),one,zero)),bw=vaddq_f64(bb,vbslq_f64(vcltq_f64(bb,zero),one,zero));
    wave=vaddq_f32(wave,vmulq_n_f32(vsubq_f32(c,contiguousneon::blep4(vcombine_f32(vcvt_f32_f64(aw),vcvt_f32_f64(bw)),w)),edge));
   }else wave=vsubq_f32(wave,vmulq_n_f32(c,edge));
  }
  const auto tap=vmulq_f32(wave,vmulq_n_f32(gain,weight[i]));
  m=vaddq_f32(m,tap);s=vaddq_f32(s,vmulq_n_f32(vmulq_f32(tap,widths),stereo[i]));
 }
 store(bank,phases);vst1q_f32(raw,m);vst1q_f32(side,s);
}
// Test-only top-mip case. The existing scalar interpolation is deliberately
// called per lane to retain its native compiler contraction semantics.
// No assumption that NEON gather-free LUT reads are faster.
inline void renderMip0(double* const phases[4],const double* ratios,const float* weight,
 const float* stereo,const double* pitch,const PackedMip0Frame& first,const PackedMip0Frame& second,
 float mix,const float* level,const float* width,float* raw,float* side) noexcept {
 Bank4 bank;load(bank,phases);
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.);
 const auto pa=vld1q_f64(pitch),pb=vld1q_f64(pitch+2);
 // Use the same per-tap multiply/accumulate expression as PackedMip0's
 // default path, including any native FMA contraction. Deliberately don't
 // impose strict intrinsics on this mix until actual native proof.
 for(int i=0;i<16;++i){
  const auto sa=vmulq_n_f64(pa,ratios[i]),sb=vmulq_n_f64(pb,ratios[i]);
  auto a=vaddq_f64(vld1q_f64(bank.p[i]),sa),b=vaddq_f64(vld1q_f64(bank.p[i]+2),sb);
  a=vsubq_f64(a,vbslq_f64(vcgeq_f64(a,one),one,zero));
  b=vsubq_f64(b,vbslq_f64(vcgeq_f64(b,one),one,zero));
  vst1q_f64(bank.p[i],a);vst1q_f64(bank.p[i]+2,b);
  for(int k=0;k<4;++k){
   double x=bank.p[i][k]*512.;const int index=int(x),bin=index&511;
   const float frac=float(x-index),f=first.sample(bin,frac);
   const float value=mix==0.f?f:f+(second.sample(bin,frac)-f)*mix;
   const float mid=value*(level[k]*weight[i]);
   raw[k]+=mid;side[k]+=mid*width[k]*stereo[i];
  }
 }
 store(bank,phases);
}
#endif
}

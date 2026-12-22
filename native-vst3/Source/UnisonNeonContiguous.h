#pragma once
#include "UnisonNeonFast.h"
#include <algorithm>
#include <cmath>
namespace infinity::contiguousneon {
inline float edge(double phase,double increment) noexcept {
 const float t=float(phase-std::floor(phase)),w=std::clamp(float(std::abs(increment)),.0000001f,.49f);
 if(t<w){const float x=t/w;return x+x-x*x-1.f;}
 if(t>1.f-w){const float x=(t-1.f)/w;return x*x+x+x+1.f;}return 0.f;
}
template<bool Pulse> inline void scalarTap(double& phase,double ratio,double spread,double pitch,double offset,float e,
 float gain,float width,float stereo,bool clean,float& raw,float& side) noexcept{
 const double increment=pitch*ratio*(offset==0.?1.:1.+offset*spread);phase+=increment;
 if(phase<0||phase>=1)phase-=std::floor(phase);
 if(gain==0||(clean&&std::abs(increment)>=.5))return;
 const float start=Pulse?(phase<.48?1.f:-1.f):float(2*phase-1.);
 float value=start;
 if constexpr(Pulse){if(e>0)value+=e*(edge(phase,increment)-edge(phase-.48,increment));}
 else if(e!=0)value-=e*edge(phase,increment);
 raw+=value*gain;if(width>0)side+=value*gain*width*stereo;
}
// Reference = existing center and pair grouping, with scalar exceptional path.
template<bool Pulse> inline void prior(double* phase,const double* rate,const double* spread,const float* weights,const float* stereo,
 int n,double pitch,double offset,float e,float level,float width,bool clean,float& raw,float& side) noexcept {
 const auto scalar=[&](int i){scalarTap<Pulse>(phase[i],rate[i],spread[i],pitch,offset,e,level*weights[i],width,stereo[i],clean,raw,side);};
 int i=0;scalar(i++);
#if defined(__aarch64__) || defined(_M_ARM64)
 for(;i+1<n;i+=2){double steps[2];float value[2];
  const bool ok=Pulse?infinity::neon::pulse(phase+i,rate+i,spread+i,pitch,offset,e,steps,value)
     :infinity::neon::saw(phase+i,rate+i,spread+i,pitch,offset,e,steps,value);
  if(!ok){scalar(i);scalar(i+1);continue;}
  for(int j=0;j<2;++j){const float gain=level*weights[i+j];if(gain==0||(clean&&std::abs(steps[j])>=.5))continue;
   raw+=value[j]*gain;if(width>0)side+=value[j]*gain*width*stereo[i+j];}
 }
#endif
 for(;i<n;++i)scalar(i);
}
#if defined(__aarch64__) || defined(_M_ARM64)
inline float32x4_t blep4(float32x4_t phase,float32x4_t width) noexcept{
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 const auto one=vdupq_n_f32(1.f),zero=vdupq_n_f32(0.f);
 const auto rise=vcltq_f32(phase,width),fall=vcgtq_f32(phase,vsubq_f32(one,width));
 if(vmaxvq_u32(vorrq_u32(rise,fall))==0)return zero;
 const auto x=vdivq_f32(vsubq_f32(phase,vbslq_f32(fall,one,zero)),width);
 const auto sq=vmulq_f32(x,x);
 const auto start=vsubq_f32(vsubq_f32(vaddq_f32(x,x),sq),one);
 const auto end=vaddq_f32(vaddq_f32(vaddq_f32(sq,x),x),one);
 return vbslq_f32(rise,start,vbslq_f32(fall,end,zero));
}
inline bool advance(const double* p,const double* r,const double* spread,double pitch,double offset,
 float64x2_t& phase,float64x2_t& step) noexcept{
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.);
 step=vmulq_n_f64(vld1q_f64(r),pitch);
 if(offset!=0.)step=vmulq_f64(step,vaddq_f64(one,vmulq_n_f64(vld1q_f64(spread),offset)));
 const auto a=vaddq_f64(vld1q_f64(p),step);
 const auto valid=vandq_u64(vcgeq_f64(a,vdupq_n_f64(-1.)),vcltq_f64(a,vdupq_n_f64(2.)));
 if(!vgetq_lane_u64(valid,0)||!vgetq_lane_u64(valid,1))return false;
 phase=vaddq_f64(vsubq_f64(a,vbslq_f64(vcgeq_f64(a,one),one,zero)),vbslq_f64(vcltq_f64(a,zero),one,zero));
 return true;
}
#endif
// Four taps: same double phase arithmetic, float PolyBLEP and accumulation
// order. Full precision division, all 16 taps, rare large wrap fallback.
template<bool Pulse> inline void render(double* phase,const double* rate,const double* spread,const float* weights,const float* stereo,
 int n,double pitch,double offset,float e,float level,float width,bool clean,float& raw,float& side) noexcept{
#if defined(__aarch64__) || defined(_M_ARM64)
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 const auto one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.),duty=vdupq_n_f64(.48);
 int i=0;
 for(;i+3<n;i+=4){
  float64x2_t a,b,sa,sb;
  if(!advance(phase+i,rate+i,spread+i,pitch,offset,a,sa)||!advance(phase+i+2,rate+i+2,spread+i+2,pitch,offset,b,sb)){
   // Finish using the ordinary exact prior path; nothing touched at this group.
   prior<Pulse>(phase+i,rate+i,spread+i,weights+i,stereo+i,n-i,pitch,offset,e,level,width,clean,raw,side);return;
  }
  vst1q_f64(phase+i,a);vst1q_f64(phase+i+2,b);
  const auto f=vcvt_f32_f64(a),g=vcvt_f32_f64(b);
  const auto p=vcombine_f32(f,g);
  float32x4_t wave;
  if constexpr(Pulse){
   const auto ap=vbslq_f64(vcltq_f64(a,duty),one,vdupq_n_f64(-1.)),bp=vbslq_f64(vcltq_f64(b,duty),one,vdupq_n_f64(-1.));
   wave=vcombine_f32(vcvt_f32_f64(ap),vcvt_f32_f64(bp));
  }else wave=vcombine_f32(vcvt_f32_f64(vsubq_f64(vaddq_f64(a,a),one)),vcvt_f32_f64(vsubq_f64(vaddq_f64(b,b),one)));
  if(Pulse?e>0.f:e!=0.f){
   const auto absStep=vcombine_f32(vcvt_f32_f64(vabsq_f64(sa)),vcvt_f32_f64(vabsq_f64(sb)));
   const auto w=vmaxq_f32(vdupq_n_f32(.0000001f),vminq_f32(absStep,vdupq_n_f32(.49f)));
   const auto correction=blep4(p,w);
   if constexpr(Pulse){
    const auto aa=vsubq_f64(a,duty),bb=vsubq_f64(b,duty);
    const auto aw=vaddq_f64(aa,vbslq_f64(vcltq_f64(aa,zero),one,zero)),bw=vaddq_f64(bb,vbslq_f64(vcltq_f64(bb,zero),one,zero));
    const auto shifted=vcombine_f32(vcvt_f32_f64(aw),vcvt_f32_f64(bw));
    wave=vaddq_f32(wave,vmulq_n_f32(vsubq_f32(correction,blep4(shifted,w)),e));
   }else wave=vsubq_f32(wave,vmulq_n_f32(correction,e));
  }
  const auto gain=vmulq_n_f32(vld1q_f32(weights+i),level),mid=vmulq_f32(wave,gain);
  const auto sidePart=vmulq_f32(vmulq_n_f32(mid,width),vld1q_f32(stereo+i));
  float m[4],s[4],gains[4];double steps[4];vst1q_f32(m,mid);vst1q_f32(s,sidePart);vst1q_f32(gains,gain);vst1q_f64(steps,sa);vst1q_f64(steps+2,sb);
  for(int j=0;j<4;++j)if(gains[j]!=0&&(!clean||std::abs(steps[j])<.5)){raw+=m[j];if(width>0)side+=s[j];}
 }
 for(;i<n;++i)scalarTap<Pulse>(phase[i],rate[i],spread[i],pitch,offset,e,level*weights[i],width,stereo[i],clean,raw,side);
#else
 prior<Pulse>(phase,rate,spread,weights,stereo,n,pitch,offset,e,level,width,clean,raw,side);
#endif
}
}

#pragma once
#include "BuiltinFrameRead.h"
#include <cmath>
#include <algorithm>
#include <array>
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#endif
namespace infinity::tableprobe {
// Unchanged full-quality scalar path for comparison and fallback.
inline void scalar(double* phase,const double* rates,const double* logs,const float* weights,const float* stereo,
                   int n,double rate,double baseLod,bool top,const BuiltinFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
    for(int i=0;i<n;++i){
        const double step=rate*rates[i];phase[i]+=step;if(phase[i]<0||phase[i]>=1)phase[i]-=std::floor(phase[i]);
        const float gain=level*weights[i];
        if(gain==0||std::abs(step)>=.5)continue;
        const float sample=top?frame.sampleMip0Wrapped(phase[i]):frame.sampleWrapped(phase[i],std::clamp(float(baseLod+logs[i]),0.f,8.f));
        const float weighted=sample*gain;raw+=weighted;if(width>0)side+=weighted*width*stereo[i];
    }
}
#if defined(__aarch64__) || defined(_M_ARM64)
inline float32x4_t gather(const float* p,int32x4_t idx) noexcept {
    int indices[4];vst1q_s32(indices,idx);
    const float a[]{p[indices[0]],p[indices[1]],p[indices[2]],p[indices[3]]};return vld1q_f32(a);
}
inline float32x4_t interpolate(const float* p,int32x4_t i,int32x4_t j,float32x4_t frac) noexcept{
#if defined(__clang__)
    #pragma clang fp contract(off)
#endif
    const auto a=gather(p,i),b=gather(p,j);return vaddq_f32(a,vmulq_f32(frac,vsubq_f32(b,a)));
}
inline bool advance(float64x2_t& phase,float64x2_t increment) noexcept{
    const auto next=vaddq_f64(phase,increment),one=vdupq_n_f64(1.),zero=vdupq_n_f64(0.);
    const auto ok=vandq_u64(vcgeq_f64(next,vdupq_n_f64(-1.)),vcltq_f64(next,vdupq_n_f64(2.)));
    if(!vgetq_lane_u64(ok,0)||!vgetq_lane_u64(ok,1))return false;
    phase=vaddq_f64(vsubq_f64(next,vbslq_f64(vcgeq_f64(next,one),one,zero)),vbslq_f64(vcltq_f64(next,zero),one,zero));
    return true;
}
inline float32x4_t frameSample(const float* p,int32x4_t x,int32x4_t y,float32x4_t frac,
                             int32x4_t low,int32x4_t high,float32x4_t mix,bool useUpper) noexcept{
#if defined(__clang__)
    #pragma clang fp contract(off)
#endif
    auto a=interpolate(p,vaddq_s32(x,low),vaddq_s32(y,low),frac);
    if(!useUpper)return a;
    const auto b=interpolate(p,vaddq_s32(x,high),vaddq_s32(y,high),frac);
    return vbslq_f32(vceqq_f32(mix,vdupq_n_f32(0)),a,vaddq_f32(a,vmulq_f32(mix,vsubq_f32(b,a))));
}
#endif
// Test-only candidate for NEON without hardware scatter/gather: perform the
// unavoidable four scalar loads, but vectorize phase, mip, interpolation and
// gain. Preserve tap ordering in final accumulation and original table.
inline void neon(double* phase,const double* rates,const double* logs,const float* weights,const float* stereo,
                 int n,double rate,double baseLod,bool top,const BuiltinFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
#if defined(__aarch64__) || defined(_M_ARM64)
#if defined(__clang__)
    #pragma clang fp contract(off)
#endif
    const auto mask=vdupq_n_s32(511),one=vdupq_n_s32(1),maxMip=vdupq_n_s32(8);
    const auto zero=vdupq_n_f32(0),gain=vdupq_n_f32(level);
    int i=0;
    for(;i+3<n;i+=4){
        auto a=vld1q_f64(phase+i),b=vld1q_f64(phase+i+2);
        auto stepA=vmulq_n_f64(vld1q_f64(rates+i),rate),stepB=vmulq_n_f64(vld1q_f64(rates+i+2),rate);
        if(!advance(a,stepA)||!advance(b,stepB)){
            scalar(phase+i,rates+i,logs+i,weights+i,stereo+i,n-i,rate,baseLod,top,frame,level,width,raw,side);return;
        }
        vst1q_f64(phase+i,a);vst1q_f64(phase+i+2,b);
        const auto posA=vmulq_n_f64(a,512.),posB=vmulq_n_f64(b,512.);
        const auto ia=vcvtq_s64_f64(posA),ib=vcvtq_s64_f64(posB);
        const auto frac=vcombine_f32(vcvt_f32_f64(vsubq_f64(posA,vcvtq_f64_s64(ia))),vcvt_f32_f64(vsubq_f64(posB,vcvtq_f64_s64(ib))));
        const auto x=vandq_s32(vcombine_s32(vmovn_s64(ia),vmovn_s64(ib)),mask),y=vandq_s32(vaddq_s32(x,one),mask);
        float32x4_t val;
        if(top){
            val=interpolate(frame.first,x,y,frac);
            if(frame.frameMix!=0){const auto other=interpolate(frame.second,x,y,frac);val=vaddq_f32(val,vmulq_n_f32(vsubq_f32(other,val),frame.frameMix));}
        }else{
            const auto lod=vmaxq_f32(zero,vminq_f32(vdupq_n_f32(8),
                vcombine_f32(vcvt_f32_f64(vaddq_f64(vdupq_n_f64(baseLod),vld1q_f64(logs+i))),vcvt_f32_f64(vaddq_f64(vdupq_n_f64(baseLod),vld1q_f64(logs+i+2))))));
            const auto mi=vcvtq_s32_f32(lod),next=vminq_s32(maxMip,vaddq_s32(mi,one));
            const auto mix=vsubq_f32(lod,vcvtq_f32_s32(mi));
            const bool useUpper=vmaxvq_f32(mix)!=0.f;
            const auto lo=vshlq_n_s32(mi,9),hi=vshlq_n_s32(next,9);
            val=frameSample(frame.first,x,y,frac,lo,hi,mix,useUpper);
            if(frame.frameMix!=0){const auto other=frameSample(frame.second,x,y,frac,lo,hi,mix,useUpper);val=vaddq_f32(val,vmulq_n_f32(vsubq_f32(other,val),frame.frameMix));}
        }
        const auto gains=vmulq_f32(gain,vld1q_f32(weights+i)),mid=vmulq_f32(val,gains);
        const auto sides=vmulq_f32(vmulq_n_f32(mid,width),vld1q_f32(stereo+i));
        float m[4],s[4],g[4];double increments[4];vst1q_f32(m,mid);vst1q_f32(s,sides);vst1q_f32(g,gains);vst1q_f64(increments,stepA);vst1q_f64(increments+2,stepB);
        for(int k=0;k<4;++k)if(g[k]!=0&&std::abs(increments[k])<.5){raw+=m[k];if(width>0)side+=s[k];}
    }
    if(i<n)scalar(phase+i,rates+i,logs+i,weights+i,stereo+i,n-i,rate,baseLod,top,frame,level,width,raw,side);
#else
    scalar(phase,rates,logs,weights,stereo,n,rate,baseLod,top,frame,level,width,raw,side);
#endif
}
}

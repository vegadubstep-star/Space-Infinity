#pragma once
#include "WarpOpt.h"
namespace warppacket {
// Block-local per-stack exact step packet. The caller may reuse it only
// if the original phase rate and detune are exact and the ramp & geometry
// are invariant for the whole block. No audio-rate control reduction.
struct alignas(32) Packet {
  double rate=-1.,detune=0.;
  alignas(32) double step[16],extent[16],inverse[16];
  void prepare(double r,double d,const double*ratios,const double*spreads){
    rate=r;detune=d;
    for(int i=0;i<16;i+=4){
      auto s=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(r),_mm256_loadu_pd(ratios+i)),_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(d),_mm256_loadu_pd(spreads+i))));
      _mm256_store_pd(step+i,s);
      _mm256_store_pd(extent+i,_mm256_mul_pd(s,_mm256_set1_pd(warpstudy::Ramp::radius)));
      _mm256_store_pd(inverse+i,_mm256_div_pd(_mm256_set1_pd(warpstudy::Ramp::res),s));
    }
  }
};
inline __m128 wave(const warpopt::Table&t,const warpstudy::Shape&shape,__m256d p,__m256d step,__m256d ext,__m256d inv){
  const auto one=_mm256_set1_pd(1.);
  auto sh=_mm256_set1_pd(shape.split);
  auto q=_mm256_sub_pd(p,sh);
  const auto lower=_mm256_cmp_pd(q,_mm256_setzero_pd(),_CMP_LT_OQ);
  const auto raw=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(shape.A*shape.split),_mm256_mul_pd(_mm256_set1_pd(shape.B),q)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(shape.A),p),one),lower);
  q=_mm256_add_pd(q,_mm256_and_pd(lower,one));
  const auto a=warpopt::periodic(t,p,ext,inv),b=warpopt::periodic(t,q,ext,inv);
  return _mm_add_ps(_mm_sub_ps(_mm256_cvtpd_ps(raw),_mm_add_ps(a.edge,a.edge)),_mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_set1_pd(shape.A-shape.B),step)),_mm_sub_ps(a.ramp,b.ramp)));
}
inline void render(const warpopt::Table&t,const warpstudy::Shape&shape,double*ph,const double*ratios,const double*spreads,double rate,double detune,const float*w,const float*st,float level,float width,float&mid,float&side,Packet* packet){
  if(packet&&(packet->rate!=rate||packet->detune!=detune))packet->prepare(rate,detune,ratios,spreads);
  for(int i=0;i<16;i+=4){
    auto step=packet?_mm256_load_pd(packet->step+i):_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
    auto p=_mm256_add_pd(_mm256_loadu_pd(ph+i),step);
    p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,_mm256_set1_pd(1.),_CMP_GE_OQ),_mm256_set1_pd(1.)));
    _mm256_storeu_pd(ph+i,p);alignas(16)float x[4];
    if(packet)_mm_store_ps(x,wave(t,shape,p,step,_mm256_load_pd(packet->extent+i),_mm256_load_pd(packet->inverse+i)));
    else _mm_store_ps(x,warpopt::wave4(t,shape,p,step));
    for(int k=0;k<4;++k){const float gain=level*w[i+k];mid+=x[k]*gain;side+=x[k]*gain*width*st[i+k];}
  }
}
}

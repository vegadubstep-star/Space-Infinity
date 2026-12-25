#pragma once
#include "WarpOpt.h"
namespace fusedcentres {
// Two periodic correction centres p and q. This is not a lower-order
// antialiasing route. Fast path only when each lane has at most one
// active centre (and no self-periodic overlap). It uses exactly the
// old packed table and float interpolation. Other groups use original.
template<int Strategy> inline __m128 wave4(const warpopt::Table&t,const warpstudy::Shape&shape,__m256d p,__m256d step,int* route=nullptr){
  const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
  const auto sh=_mm256_set1_pd(shape.split);
  auto q=_mm256_sub_pd(p,sh);
  const auto lower=_mm256_cmp_pd(q,zero,_CMP_LT_OQ);
  const auto raw=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(shape.A*shape.split),_mm256_mul_pd(_mm256_set1_pd(shape.B),q)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(shape.A),p),one),lower);
  q=_mm256_add_pd(q,_mm256_and_pd(lower,one));
  const auto ext=_mm256_mul_pd(step,_mm256_set1_pd(warpstudy::Ramp::radius));
  const auto inv=_mm256_div_pd(_mm256_set1_pd(warpstudy::Ramp::res),step);
  warpopt::Values a,b;
  const auto po=_mm256_sub_pd(one,p),qo=_mm256_sub_pd(one,q);
  const auto dp=_mm256_min_pd(p,po),dq=_mm256_min_pd(q,qo);
  const auto pv=_mm256_cmp_pd(dp,ext,_CMP_LT_OQ),qv=_mm256_cmp_pd(dq,ext,_CMP_LT_OQ);
  bool fast=false;
  if constexpr(Strategy==0)
    fast=_mm256_movemask_pd(_mm256_cmp_pd(ext,_mm256_set1_pd(.5),_CMP_LE_OQ))==15 && !_mm256_movemask_pd(_mm256_and_pd(pv,qv));
  if constexpr(Strategy==1)
    fast=_mm256_movemask_pd(_mm256_cmp_pd(ext,_mm256_set1_pd(.5*(std::min)(shape.split,1.-shape.split)),_CMP_LT_OQ))==15;
  if(fast){
    if(route)*route=1;
    const auto nearerP=_mm256_cmp_pd(dp,dq,_CMP_LE_OQ);
    const auto y=warpopt::lookup(t,_mm256_min_pd(dp,dq),ext,inv);
    const auto pMask=_mm_castsi128_ps(_mm256_cvtpd_epi32(_mm256_blendv_pd(zero,_mm256_set1_pd(-1.),nearerP)));
    const auto pSign=_mm_and_ps(_mm256_cvtpd_ps(_mm256_blendv_pd(zero,_mm256_set1_pd(-0.),_mm256_cmp_pd(p,po,_CMP_GT_OQ))),_mm_set1_ps(-0.f));
    a.edge=_mm_xor_ps(_mm_and_ps(pMask,y.edge),pSign);
    a.ramp=_mm_and_ps(pMask,y.ramp);
    b.ramp=_mm_andnot_ps(pMask,y.ramp);
  }else{
    if(route)*route=0;
    a=warpopt::periodic(t,p,ext,inv);b=warpopt::periodic(t,q,ext,inv);
  }
  return _mm_add_ps(_mm_sub_ps(_mm256_cvtpd_ps(raw),_mm_add_ps(a.edge,a.edge)),_mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_set1_pd(shape.A-shape.B),step)),_mm_sub_ps(a.ramp,b.ramp)));
}
template<int Mode> inline void render(const warpopt::Table&t,double*ph,const double*ratios,const double*spreads,const float*w,const float*st,double rate,double detune,int mode,float amount,float level,float width,float&mid,float&side){
 const auto shape=warpstudy::Shape::prepare(mode,amount);
 for(int i=0;i<16;i+=4){
  auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
  auto p=_mm256_add_pd(_mm256_loadu_pd(ph+i),step);
  p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,_mm256_set1_pd(1.),_CMP_GE_OQ),_mm256_set1_pd(1.)));
  _mm256_storeu_pd(ph+i,p);alignas(16)float x[4];
  if constexpr(Mode<0) _mm_store_ps(x,warpopt::wave4(t,shape,p,step));
  else _mm_store_ps(x,wave4<Mode>(t,shape,p,step));
  for(int k=0;k<4;++k){const float gain=level*w[i+k];mid+=x[k]*gain;side+=x[k]*gain*width*st[i+k];}
 }
}
}

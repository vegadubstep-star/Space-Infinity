#pragma once
#include "CleanWarpSaw.h"
#include <immintrin.h>
#include <cstring>
namespace warpopt2 {
struct alignas(16) Row {float a,b,da,db;};
struct Table{
 static constexpr int points=warpstudy::Ramp::points;
 std::array<Row,points+2> packed{};
 Table(const infinity::nativeedge::StepTable&t,const warpstudy::Ramp&r){
   for(int i=0;i<=points;++i)packed[i]={t.data()[i],r.values[i],t.data()[i+1]-t.data()[i],r.values[i+1]-r.values[i]};
 }
};
struct Values {__m128 edge,ramp;};
inline Values lookup(const Table&t,__m256d d,__m256d extent,__m256d inv){
  const auto valid=_mm256_cmp_pd(d,extent,_CMP_LT_OQ);
  if(!_mm256_movemask_pd(valid))return {_mm_setzero_ps(),_mm_setzero_ps()};
  const auto x=_mm256_blendv_pd(_mm256_set1_pd(Table::points),_mm256_min_pd(_mm256_mul_pd(d,inv),_mm256_set1_pd(Table::points)),valid);
  const auto idx=_mm256_cvttpd_epi32(x);
  const auto frac=_mm256_cvtpd_ps(_mm256_sub_pd(x,_mm256_cvtepi32_pd(idx)));
  auto a=_mm_load_ps(&t.packed[_mm_cvtsi128_si32(idx)].a);
  auto b=_mm_load_ps(&t.packed[_mm_extract_epi32(idx,1)].a);
  auto c=_mm_load_ps(&t.packed[_mm_extract_epi32(idx,2)].a);
  auto e=_mm_load_ps(&t.packed[_mm_extract_epi32(idx,3)].a);
  _MM_TRANSPOSE4_PS(a,b,c,e);
  return {_mm_add_ps(a,_mm_mul_ps(frac,c)),_mm_add_ps(b,_mm_mul_ps(frac,e))};
}
inline Values periodic(const Table&t,__m256d p,__m256d ext,__m256d inv){
  const auto one=_mm256_set1_pd(1.);auto opp=_mm256_sub_pd(one,p);
  if(_mm256_movemask_pd(_mm256_cmp_pd(ext,_mm256_set1_pd(.5),_CMP_LE_OQ))==15){
   auto y=lookup(t,_mm256_min_pd(p,opp),ext,inv);
   // sign multiplier correct for right half; p=.5 always outside.
   y.edge=_mm_xor_ps(y.edge,_mm_and_ps(_mm256_cvtpd_ps(_mm256_blendv_pd(_mm256_setzero_pd(),_mm256_set1_pd(-0.),_mm256_cmp_pd(p,opp,_CMP_GT_OQ))),_mm_set1_ps(-0.f)));
   return y;
  }
  if(_mm256_movemask_pd(_mm256_cmp_pd(ext,one,_CMP_LE_OQ))==15){
    const auto a=lookup(t,p,ext,inv),b=lookup(t,opp,ext,inv);
    const auto edge=_mm_sub_ps(_mm_add_ps(_mm_setzero_ps(),a.edge),b.edge);
    const auto ramp=_mm_add_ps(_mm_add_ps(_mm_setzero_ps(),a.ramp),b.ramp);
    return {edge,ramp};
  }
  Values sum{_mm_setzero_ps(),_mm_setzero_ps()};
  auto d=p;while(_mm256_movemask_pd(_mm256_cmp_pd(d,ext,_CMP_LT_OQ))){
   auto a=lookup(t,d,ext,inv);sum.edge=_mm_add_ps(sum.edge,a.edge);sum.ramp=_mm_add_ps(sum.ramp,a.ramp);d=_mm256_add_pd(d,one);
  }
  d=opp;while(_mm256_movemask_pd(_mm256_cmp_pd(d,ext,_CMP_LT_OQ))){
   auto a=lookup(t,d,ext,inv);sum.edge=_mm_sub_ps(sum.edge,a.edge);sum.ramp=_mm_add_ps(sum.ramp,a.ramp);d=_mm256_add_pd(d,one);
  }
  return sum;
}
inline __m128 wave4(const Table&t,const warpstudy::Shape&shape,__m256d p,__m256d step){
  const auto one=_mm256_set1_pd(1.);
  auto sh=_mm256_set1_pd(shape.split);
  auto q=_mm256_sub_pd(p,sh);
  const auto lower=_mm256_cmp_pd(q,_mm256_setzero_pd(),_CMP_LT_OQ);
  const auto raw=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(shape.A*shape.split),_mm256_mul_pd(_mm256_set1_pd(shape.B),q)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(shape.A),p),one),lower);
  q=_mm256_add_pd(q,_mm256_and_pd(lower,one));
  const auto ext=_mm256_mul_pd(step,_mm256_set1_pd(warpstudy::Ramp::radius));
  const auto inv=_mm256_div_pd(_mm256_set1_pd(warpstudy::Ramp::res),step);
  const auto a=periodic(t,p,ext,inv),b=periodic(t,q,ext,inv);
  return _mm_add_ps(_mm_sub_ps(_mm256_cvtpd_ps(raw),_mm_add_ps(a.edge,a.edge)),_mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_set1_pd(shape.A-shape.B),step)),_mm_sub_ps(a.ramp,b.ramp)));
}
inline void render(const Table&t,const warpstudy::Shape&shape,double*ph,const double*ratios,double rate,const float*w,const float*st,float&mid,float&side){
  for(int i=0;i<16;i+=4){
   auto step=_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),p=_mm256_add_pd(_mm256_loadu_pd(ph+i),step);
   p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,_mm256_set1_pd(1.),_CMP_GE_OQ),_mm256_set1_pd(1.)));
   _mm256_storeu_pd(ph+i,p);
   const auto x=wave4(t,shape,p,step);
   alignas(16)float values[4];_mm_store_ps(values,x);
   for(int k=0;k<4;++k){auto v=values[k]*w[i+k];mid+=v;side+=v*.8f*st[i+k];}
  }
}
}

#pragma once
#include "CleanWarpSaw.h"
#include <immintrin.h>
#include <cstring>
namespace warpcoarse {
// C1 local cubic approximation to the existing piecewise linear table.
// Retains all support, no harmonic truncation or amplitude scaling.
template<int Res>struct alignas(32) Row {std::array<float,4> edge,ramp;};
template<int Res> struct Table {
 static constexpr int points=warpstudy::Ramp::radius*Res;
 static_assert(warpstudy::Ramp::res%Res==0);
 std::array<Row<Res>,points+2> packed{};
 Table(const infinity::nativeedge::StepTable&t,const warpstudy::Ramp&r){
   constexpr int k=warpstudy::Ramp::res/Res;
   auto coeff=[](const float* v,int i,int n){
      const int j=i*k;
      double y0=v[j],y1=v[j+k];
      // Coarse four-point derivative from high-resolution source; one-sided
      // at support endpoints. Interpolates both interval endpoints exactly
      // in real arithmetic; no additional filtering.
      double a=j?double(v[j+1]-v[j-1])*k*.5:double(v[j+1]-v[j])*k;
      double b=j+k==n?0.:double(v[j+k+1]-v[j+k-1])*k*.5;
      return std::array<float,4>{float(y0),float(a),float(3*(y1-y0)-2*a-b),float(2*(y0-y1)+a+b)};
   };
   for(int i=0;i<points;++i){
      packed[i].edge=coeff(t.data(),i,warpstudy::Ramp::points);
      packed[i].ramp=coeff(r.values.data(),i,warpstudy::Ramp::points);
   }
 }
};
struct Values {__m128 edge,ramp;};
template<int Res> inline Values lookup(const Table<Res>&t,__m256d d,__m256d extent,__m256d inv){
  const auto valid=_mm256_cmp_pd(d,extent,_CMP_LT_OQ);
  if(!_mm256_movemask_pd(valid))return {_mm_setzero_ps(),_mm_setzero_ps()};
  const auto x=_mm256_blendv_pd(_mm256_set1_pd(Table<Res>::points),_mm256_min_pd(_mm256_mul_pd(d,inv),_mm256_set1_pd(Table<Res>::points)),valid);
  const auto idx=_mm256_cvttpd_epi32(x);
  const auto frac=_mm256_cvtpd_ps(_mm256_sub_pd(x,_mm256_cvtepi32_pd(idx)));
  const auto i0=_mm_cvtsi128_si32(idx),i1=_mm_extract_epi32(idx,1),i2=_mm_extract_epi32(idx,2),i3=_mm_extract_epi32(idx,3);
  auto eval=[&](auto member){
    auto a=_mm_load_ps((t.packed[i0].*member).data());
    auto b=_mm_load_ps((t.packed[i1].*member).data());
    auto c=_mm_load_ps((t.packed[i2].*member).data());
    auto e=_mm_load_ps((t.packed[i3].*member).data());
    _MM_TRANSPOSE4_PS(a,b,c,e);
    return _mm_add_ps(a,_mm_mul_ps(frac,_mm_add_ps(b,_mm_mul_ps(frac,_mm_add_ps(c,_mm_mul_ps(frac,e))))));
  };
  return {eval(&Row<Res>::edge),eval(&Row<Res>::ramp)};
}
template<int Res> inline Values periodic(const Table<Res>&t,__m256d p,__m256d ext,__m256d inv){
  const auto one=_mm256_set1_pd(1.);auto opp=_mm256_sub_pd(one,p);
  if(_mm256_movemask_pd(_mm256_cmp_pd(ext,_mm256_set1_pd(.5),_CMP_LE_OQ))==15){
   auto y=lookup(t,_mm256_min_pd(p,opp),ext,inv);
   // sign multiplier correct for right half; p=.5 always outside.
   y.edge=_mm_xor_ps(y.edge,_mm_and_ps(_mm256_cvtpd_ps(_mm256_blendv_pd(_mm256_setzero_pd(),_mm256_set1_pd(-0.),_mm256_cmp_pd(p,opp,_CMP_GT_OQ))),_mm_set1_ps(-0.f)));
   return y;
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
template<int Res> inline __m128 wave4(const Table<Res>&t,const warpstudy::Shape&shape,__m256d p,__m256d step){
  const auto one=_mm256_set1_pd(1.);
  auto sh=_mm256_set1_pd(shape.split);
  auto q=_mm256_sub_pd(p,sh);
  const auto lower=_mm256_cmp_pd(q,_mm256_setzero_pd(),_CMP_LT_OQ);
  const auto raw=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(shape.A*shape.split),_mm256_mul_pd(_mm256_set1_pd(shape.B),q)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(shape.A),p),one),lower);
  q=_mm256_add_pd(q,_mm256_and_pd(lower,one));
  const auto ext=_mm256_mul_pd(step,_mm256_set1_pd(warpstudy::Ramp::radius));
  const auto inv=_mm256_div_pd(_mm256_set1_pd(Res),step);
  const auto a=periodic(t,p,ext,inv),b=periodic(t,q,ext,inv);
  return _mm_add_ps(_mm_sub_ps(_mm256_cvtpd_ps(raw),_mm_add_ps(a.edge,a.edge)),_mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_set1_pd(shape.A-shape.B),step)),_mm_sub_ps(a.ramp,b.ramp)));
}
template<int Res> inline void render(const Table<Res>&t,const warpstudy::Shape&shape,double*ph,const double*ratios,double rate,const float*w,const float*st,float&mid,float&side){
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

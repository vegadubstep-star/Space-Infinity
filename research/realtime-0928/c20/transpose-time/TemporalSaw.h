#pragma once
#include <immintrin.h>
namespace infinity::temporal {
#if defined(__GNUC__)
__attribute__((target("avx2"),always_inline)) inline
#else
__forceinline
#endif
__m256 concat(__m128 a,__m128 b) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
#if defined(__GNUC__)
__attribute__((target("avx2"),noinline))
#endif
inline void saw8(double* phases,const double* ratios,const float* weights,const float* stereo,
 const double* pitch,float edge,const float* level,const float* width,float* raw,float* side) noexcept {
  // Strict candidate: 8 successive internal samples, exactly 16 positive taps,
  // no warp/FM, same sequential double phase arithmetic, per-frame gain/width.
  // Lane=sample, no sum reassociation; initial and final accumulation exact.
  const auto one=_mm256_set1_pd(1.);const auto edge8=_mm256_set1_ps(edge),oneF=_mm256_set1_ps(1.f);
  const auto minWidth=_mm256_set1_ps(.0000001f),maxWidth=_mm256_set1_ps(.49f);
  const auto pitchA=_mm256_loadu_pd(pitch),pitchB=_mm256_loadu_pd(pitch+4);
  const auto lev=_mm256_loadu_ps(level),wid=_mm256_loadu_ps(width);
  auto mid=_mm256_loadu_ps(raw),sides=_mm256_loadu_ps(side);
  for(int i=0;i<16;++i){
    // Retain all eight *individual* additions and wrap checks: closed-form
    // multiplication or scan would change double-rounding over long notes.
    const auto rat=_mm256_set1_pd(ratios[i]);
    auto da=_mm256_mul_pd(pitchA,rat),db=_mm256_mul_pd(pitchB,rat);
    alignas(32) double delta[8],pos[8];_mm256_store_pd(delta,da);_mm256_store_pd(delta+4,db);
    double p=phases[i];
    for(int j=0;j<8;++j){p+=delta[j];if(p>=1.)p-=1.;pos[j]=p;}
    phases[i]=p;
    const auto a=_mm256_load_pd(pos),b=_mm256_load_pd(pos+4);
    auto wv=concat(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
    if(edge!=0.f){
      const auto x=concat(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
      const auto w=_mm256_max_ps(minWidth,_mm256_min_ps(concat(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),maxWidth));
      const auto rising=_mm256_cmp_ps(x,w,_CMP_LT_OQ),falling=_mm256_cmp_ps(x,_mm256_sub_ps(oneF,w),_CMP_GT_OQ);
      if(_mm256_movemask_ps(_mm256_or_ps(rising,falling))){
        const auto z=_mm256_div_ps(_mm256_sub_ps(x,_mm256_and_ps(falling,oneF)),w),sq=_mm256_mul_ps(z,z);
        const auto start=_mm256_sub_ps(_mm256_sub_ps(_mm256_add_ps(z,z),sq),oneF);
        const auto end=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(sq,z),z),oneF);
        wv=_mm256_sub_ps(wv,_mm256_mul_ps(edge8,_mm256_or_ps(_mm256_and_ps(rising,start),_mm256_and_ps(falling,end))));
      }
    }
    const auto m=_mm256_mul_ps(wv,_mm256_mul_ps(lev,_mm256_set1_ps(weights[i])));
    mid=_mm256_add_ps(mid,m);
    sides=_mm256_add_ps(sides,_mm256_mul_ps(_mm256_mul_ps(m,wid),_mm256_set1_ps(stereo[i])));
  }
  _mm256_storeu_ps(raw,mid);_mm256_storeu_ps(side,sides);
}
}

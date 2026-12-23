#pragma once
#include "TemporalSaw.h"
namespace infinity::temporal {
#if defined(__GNUC__)
__attribute__((target("avx2"),noinline))
#endif
inline void groupSaw8(double* phases,const double* ratios,const float* weights,const float* stereo,
 const double* pitch,float edge,const float* level,const float* width,float* raw,float* side) noexcept {
  // SIMD lane=tap, two 8-tap groups, advance each group through eight frames
  // keeping double phase, detune, weights in registers. No phase shortcuts,
  // every BLEP evaluated, each frame's sum comes in original tap order.
  const auto one=_mm256_set1_pd(1.);
  const auto edge8=_mm256_set1_ps(edge),oneF=_mm256_set1_ps(1.f),minWidth=_mm256_set1_ps(.0000001f),maxWidth=_mm256_set1_ps(.49f);
  for(int i=0;i<16;i+=8){
    auto a=_mm256_load_pd(phases+i),b=_mm256_load_pd(phases+i+4);
    const auto ra=_mm256_loadu_pd(ratios+i),rb=_mm256_loadu_pd(ratios+i+4);
    const auto wgt=_mm256_loadu_ps(weights+i),st=_mm256_loadu_ps(stereo+i);
    for(int t=0;t<8;++t){
      const auto p4=_mm256_set1_pd(pitch[t]);
      const auto da=_mm256_mul_pd(p4,ra),db=_mm256_mul_pd(p4,rb);
      a=_mm256_add_pd(a,da);b=_mm256_add_pd(b,db);
      a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
      b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
      auto wave=concat(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
      if(edge!=0.f){
        const auto pos=concat(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
        const auto w=_mm256_max_ps(minWidth,_mm256_min_ps(concat(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),maxWidth));
        const auto rising=_mm256_cmp_ps(pos,w,_CMP_LT_OQ),falling=_mm256_cmp_ps(pos,_mm256_sub_ps(oneF,w),_CMP_GT_OQ);
        if(_mm256_movemask_ps(_mm256_or_ps(rising,falling))){
          const auto x=_mm256_div_ps(_mm256_sub_ps(pos,_mm256_and_ps(falling,oneF)),w);
          const auto sq=_mm256_mul_ps(x,x);
          const auto start=_mm256_sub_ps(_mm256_sub_ps(_mm256_add_ps(x,x),sq),oneF);
          const auto end=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(sq,x),x),oneF);
          wave=_mm256_sub_ps(wave,_mm256_mul_ps(edge8,_mm256_or_ps(_mm256_and_ps(rising,start),_mm256_and_ps(falling,end))));
        }
      }
      const auto mid=_mm256_mul_ps(wave,_mm256_mul_ps(_mm256_set1_ps(level[t]),wgt));
      const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,_mm256_set1_ps(width[t])),st);
      alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
      for(int j=0;j<8;++j)raw[t]+=m[j];
      for(int j=0;j<8;++j)side[t]+=s[j];
    }
    _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
  }
}
}

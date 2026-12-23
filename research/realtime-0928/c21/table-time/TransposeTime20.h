#pragma once
#include "TemporalSaw.h"
namespace infinity::temporal {
#if defined(__GNUC__)
#define C20INLINE __attribute__((target("avx2"),always_inline)) inline
#else
#define C20INLINE __forceinline
#endif
// Lane=tap for phase/antialiasing; lane=time for ordered mix. Transpose
// products only, not phase. Each sample receives the identical sequence
// of sixteen float additions, beginning on its original accumulator.
C20INLINE __m256 sumTranspose8(const __m256* x,__m256 acc) noexcept {
 const auto t0=_mm256_unpacklo_ps(x[0],x[1]),t1=_mm256_unpackhi_ps(x[0],x[1]);
 const auto t2=_mm256_unpacklo_ps(x[2],x[3]),t3=_mm256_unpackhi_ps(x[2],x[3]);
 const auto t4=_mm256_unpacklo_ps(x[4],x[5]),t5=_mm256_unpackhi_ps(x[4],x[5]);
 const auto t6=_mm256_unpacklo_ps(x[6],x[7]),t7=_mm256_unpackhi_ps(x[6],x[7]);
 const auto s0=_mm256_shuffle_ps(t0,t2,0x44),s1=_mm256_shuffle_ps(t0,t2,0xee);
 const auto s2=_mm256_shuffle_ps(t1,t3,0x44),s3=_mm256_shuffle_ps(t1,t3,0xee);
 const auto s4=_mm256_shuffle_ps(t4,t6,0x44),s5=_mm256_shuffle_ps(t4,t6,0xee);
 const auto s6=_mm256_shuffle_ps(t5,t7,0x44),s7=_mm256_shuffle_ps(t5,t7,0xee);
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s0,s4,0x20));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s1,s5,0x20));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s2,s6,0x20));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s3,s7,0x20));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s0,s4,0x31));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s1,s5,0x31));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s2,s6,0x31));
 acc=_mm256_add_ps(acc,_mm256_permute2f128_ps(s3,s7,0x31));
 return acc;
}
C20INLINE __m128 sumTranspose4(const __m256* x,__m128 acc) noexcept {
 auto a=_mm256_castps256_ps128(x[0]),b=_mm256_castps256_ps128(x[1]),c=_mm256_castps256_ps128(x[2]),d=_mm256_castps256_ps128(x[3]);
 _MM_TRANSPOSE4_PS(a,b,c,d);
 acc=_mm_add_ps(acc,a);acc=_mm_add_ps(acc,b);acc=_mm_add_ps(acc,c);acc=_mm_add_ps(acc,d);
 a=_mm256_extractf128_ps(x[0],1);b=_mm256_extractf128_ps(x[1],1);c=_mm256_extractf128_ps(x[2],1);d=_mm256_extractf128_ps(x[3],1);
 _MM_TRANSPOSE4_PS(a,b,c,d);
 acc=_mm_add_ps(acc,a);acc=_mm_add_ps(acc,b);acc=_mm_add_ps(acc,c);acc=_mm_add_ps(acc,d);
 return acc;
}
template<int chunk>
#if defined(__GNUC__)
__attribute__((target("avx2"),noinline))
#endif
inline void transposeGroupSaw8(double* phases,const double* ratios,const float* weights,const float* stereo,
 const double* pitch,float edge,const float* level,const float* width,float* raw,float* side) noexcept {
 static_assert(chunk==4||chunk==8);
 const auto one=_mm256_set1_pd(1.);
 const auto edge8=_mm256_set1_ps(edge),oneF=_mm256_set1_ps(1.f),minWidth=_mm256_set1_ps(.0000001f),maxWidth=_mm256_set1_ps(.49f);
 for(int i=0;i<16;i+=8){
    auto a=_mm256_load_pd(phases+i),b=_mm256_load_pd(phases+i+4);
    const auto ra=_mm256_loadu_pd(ratios+i),rb=_mm256_loadu_pd(ratios+i+4);
    const auto wgt=_mm256_loadu_ps(weights+i),st=_mm256_loadu_ps(stereo+i);
    for(int base=0;base<8;base+=chunk){
      __m256 m[chunk],s[chunk];
      for(int j=0;j<chunk;++j){
      const int t=base+j;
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
      m[j]=_mm256_mul_ps(wave,_mm256_mul_ps(_mm256_set1_ps(level[t]),wgt));
      s[j]=_mm256_mul_ps(_mm256_mul_ps(m[j],_mm256_set1_ps(width[t])),st);
      }
      if constexpr(chunk==8){
         _mm256_storeu_ps(raw+base,sumTranspose8(m,_mm256_loadu_ps(raw+base)));
         _mm256_storeu_ps(side+base,sumTranspose8(s,_mm256_loadu_ps(side+base)));
      } else {
         _mm_storeu_ps(raw+base,sumTranspose4(m,_mm_loadu_ps(raw+base)));
         _mm_storeu_ps(side+base,sumTranspose4(s,_mm_loadu_ps(side+base)));
      }
    }
    _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
 }
}
#undef C20INLINE
}

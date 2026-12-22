#include "PositiveSaw8.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity {
#if defined(_MSC_VER)
__forceinline
#else
__attribute__((target("avx2"),always_inline)) inline
#endif
__m256 concat8(__m128 a,__m128 b) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderPositiveSaw8(double* p,const double* ratios,const float* weights,const float* stereo,
 double pitch,float edge,float level,float width,float& raw,float& side) noexcept {
 // Preconditions checked by caller: exactly 8 taps, all gains>0, all
 // increments positive <.5, no detune-offset, phase bank in [0,1],
 // width>0. Same double phase and single precision polyBLEP/mix.
 const auto one=_mm256_set1_pd(1.),pitch4=_mm256_set1_pd(pitch);
 const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),oneF=_mm256_set1_ps(1.f),edge8=_mm256_set1_ps(edge);
 const auto minWidth=_mm256_set1_ps(.0000001f),maxWidth=_mm256_set1_ps(.49f);
 for(int i=0;i<8;i+=8){
  const auto da=_mm256_mul_pd(pitch4,_mm256_loadu_pd(ratios+i));
  const auto db=_mm256_mul_pd(pitch4,_mm256_loadu_pd(ratios+i+4));
  auto a=_mm256_add_pd(_mm256_load_pd(p+i),da),b=_mm256_add_pd(_mm256_load_pd(p+i+4),db);
  a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
  b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
  _mm256_store_pd(p+i,a);_mm256_store_pd(p+i+4,b);
  auto wave=concat8(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
  if(edge!=0.f){
   const auto pos=concat8(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
   const auto w=_mm256_max_ps(minWidth,_mm256_min_ps(concat8(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),maxWidth));
   const auto rising=_mm256_cmp_ps(pos,w,_CMP_LT_OQ),falling=_mm256_cmp_ps(pos,_mm256_sub_ps(oneF,w),_CMP_GT_OQ);
   if(_mm256_movemask_ps(_mm256_or_ps(rising,falling))){
    const auto x=_mm256_div_ps(_mm256_sub_ps(pos,_mm256_and_ps(falling,oneF)),w);
    const auto sq=_mm256_mul_ps(x,x);
    const auto start=_mm256_sub_ps(_mm256_sub_ps(_mm256_add_ps(x,x),sq),oneF);
    const auto end=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(sq,x),x),oneF);
    wave=_mm256_sub_ps(wave,_mm256_mul_ps(edge8,_mm256_or_ps(_mm256_and_ps(rising,start),_mm256_and_ps(falling,end))));
   }
  }
  const auto mid=_mm256_mul_ps(wave,_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)));
  const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
  alignas(32) float m[8],s[8];
  _mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
  for(int j=0;j<8;++j)raw+=m[j];
  for(int j=0;j<8;++j)side+=s[j];
 }
}
}
#endif

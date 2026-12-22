#include "PostVoiceSoA.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::postsoa {
namespace {
#if defined(_MSC_VER)
__forceinline
#else
__attribute__((target("avx2"),always_inline)) inline
#endif
__m256d advance(double* state,__m256d pole,__m256d clean) noexcept {
 const auto z=_mm256_load_pd(state);
 const auto n=_mm256_add_pd(z,_mm256_mul_pd(pole,_mm256_sub_pd(clean,z)));
 _mm256_store_pd(state,n);return n;
}
}
// Common rate coefficients held in one bank. No gathers, no heap allocation.
// Bitmask ensures inactive, gapped, bypassed notes retain their exact states.
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void vectorBank(Bank& s,Frame& f,const Controls& controls,const SignatureCoefficients& co) noexcept {
 const auto m=_mm256_set1_pd(controls.middle),br=_mm256_set1_pd(controls.brilliance),d=_mm256_set1_pd(s.dc),
            low=_mm256_set1_pd(s.low),mi=_mm256_set1_pd(s.mid),high=_mm256_set1_pd(s.high),bassGain=_mm256_set1_pd(.025);
 const float wet=controls.wet;const auto wetV=_mm_set1_ps(wet),scale=_mm_set1_ps(1.f/.14f),asym=_mm_set1_ps(.016f),
            odd=_mm_set1_ps(.040f),makeup=_mm_set1_ps(.012f),dcC=_mm_set1_ps(co.dc),
            minV=_mm_set1_ps(-4.f),maxV=_mm_set1_ps(4.f),c45=_mm_set1_ps(.45f),one=_mm_set1_ps(1.f);
 const auto sign=_mm_setr_ps(-0.f,0.f,-0.f,0.f);
 auto mask=f.mask;
 for(int i=0;mask&&i<maxNotes;i+=2,mask>>=2){
  if((mask&3)==0)continue;
  if((mask&3)!=3){
   const int j=i+((mask&1)==0);
   scalarOne(s,j,f.audio[2*j],f.audio[2*j+1],f.centreWeight[j],true,controls,co);continue;
  }
  const auto k=2*i;
  const auto x=_mm256_cvtps_pd(_mm_load_ps(f.audio.data()+k));
  const auto p=_mm256_load_pd(s.dcIn.data()+k),o=_mm256_load_pd(s.dcOut.data()+k);
  const auto clean=_mm256_add_pd(_mm256_sub_pd(x,p),_mm256_mul_pd(d,o));
  _mm256_store_pd(s.dcIn.data()+k,x);_mm256_store_pd(s.dcOut.data()+k,clean);
  const auto ba=advance(s.bass.data()+k,low,clean),mu=advance(s.mud.data()+k,mi,clean),ai=advance(s.air.data()+k,high,clean);
  auto signal=_mm256_add_pd(clean,_mm256_mul_pd(m,_mm256_sub_pd(mu,ba)));
  signal=_mm256_add_pd(signal,_mm256_mul_pd(br,_mm256_sub_pd(clean,ai)));
  signal=_mm256_add_pd(signal,_mm256_mul_pd(bassGain,ba));
  // Duplicate exact L-R double difference per note, then the original float
  // correction with one multiply by the original per-note centreWeight.
  const auto diff=_mm256_sub_pd(_mm256_permute_pd(ba,0),_mm256_permute_pd(ba,15));
  const double a=.175*f.centreWeight[i],b=.175*f.centreWeight[i+1];
  const auto shift=_mm256_cvtpd_ps(_mm256_mul_pd(diff,_mm256_setr_pd(a,a,b,b)));
  auto dry=_mm_add_ps(_mm256_cvtpd_ps(signal),_mm_xor_ps(shift,sign));
  if(controls.signature){
   const auto in=_mm_mul_ps(dry,scale),t=_mm_max_ps(minV,_mm_min_ps(maxV,in)),sq=_mm_mul_ps(t,t);
   const auto delta=_mm_div_ps(_mm_mul_ps(sq,_mm_sub_ps(asym,_mm_mul_ps(odd,t))),_mm_add_ps(one,_mm_mul_ps(c45,sq)));
   auto z=_mm_load_ps(s.postDc.data()+k);z=_mm_add_ps(z,_mm_mul_ps(dcC,_mm_sub_ps(delta,z)));_mm_store_ps(s.postDc.data()+k,z);
   dry=_mm_add_ps(dry,_mm_mul_ps(wetV,_mm_add_ps(_mm_sub_ps(delta,z),_mm_mul_ps(makeup,in))));
  }
  _mm_store_ps(f.audio.data()+k,dry);
 }
}
}
#endif

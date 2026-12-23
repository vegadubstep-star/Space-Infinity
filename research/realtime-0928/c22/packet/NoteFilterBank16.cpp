#if defined(__x86_64__) || defined(_M_X64)
#include "NoteFilterBank16.h"
#include <immintrin.h>
namespace infinity::filterbank{
namespace {
#if defined(_MSC_VER)
#define INFINITY_BANK_INLINE __forceinline
#define INFINITY_BANK_TARGET __declspec(noinline)
#else
#define INFINITY_BANK_INLINE __attribute__((target("avx2"),always_inline)) inline
#define INFINITY_BANK_TARGET __attribute__((target("avx2"),noinline))
#endif
INFINITY_BANK_INLINE __m256 select(__m256 x,__m256 y,__m256 mask) noexcept{return _mm256_blendv_ps(x,y,mask);}
INFINITY_BANK_INLINE __m256 clamp(__m256 x,__m256 a,__m256 b) noexcept{return _mm256_max_ps(a,_mm256_min_ps(b,x));}
INFINITY_BANK_INLINE __m256d asDoubleMask(__m128 x) noexcept{
 return _mm256_castsi256_pd(_mm256_cvtepi32_epi64(_mm_castps_si128(x)));
}
INFINITY_BANK_INLINE __m128 svf4(__m128 input,__m256d& z1,__m256d& z2,__m256d g,__m256d damping,__m256d reciprocal,int response) noexcept{
 const auto x=_mm256_cvtps_pd(input);
 const auto band=_mm256_mul_pd(_mm256_add_pd(z1,_mm256_mul_pd(g,_mm256_sub_pd(x,z2))),reciprocal);
 const auto low=_mm256_add_pd(z2,_mm256_mul_pd(g,band));
 z1=_mm256_sub_pd(_mm256_add_pd(band,band),z1);z2=_mm256_sub_pd(_mm256_add_pd(low,low),z2);
 return _mm256_cvtpd_ps(response==1?_mm256_sub_pd(_mm256_sub_pd(x,_mm256_mul_pd(damping,band)),low):response==2?band:low);
}
}
INFINITY_BANK_TARGET
void vector(State& v,Frame& f,int mode,const SignatureCoefficients& c) noexcept {
 const auto zero=_mm256_setzero_ps(),one=_mm256_set1_ps(1),half=_mm256_set1_ps(.5f);
 for(int n=0;n<notes;n+=4){
   const unsigned bits=(f.mask>>n)&15u;if(!bits)continue;
   const int j=n*2;
   const auto mask=_mm256_castsi256_ps(_mm256_setr_epi32(-(int(bool(bits&1))),-(int(bool(bits&1))),-(int(bool(bits&2))),-(int(bool(bits&2))),-(int(bool(bits&4))),-(int(bool(bits&4))),-(int(bool(bits&8))),-(int(bool(bits&8)))));
   auto x=_mm256_load_ps(f.audio+j);
   const auto amount=_mm256_load_ps(f.amount+j),sig=_mm256_and_ps(mask,_mm256_cmp_ps(amount,zero,_CMP_GT_OQ));
   // Mid, side -> L,R in the same original rounding order.
   const auto mid=_mm256_moveldup_ps(x),side=_mm256_movehdup_ps(x);
   const auto lr=_mm256_blend_ps(_mm256_add_ps(mid,side),_mm256_sub_ps(mid,side),0xaa);
   const auto t=clamp(lr,_mm256_set1_ps(-4),_mm256_set1_ps(4)),sq=_mm256_mul_ps(t,t);
   const auto delta=_mm256_div_ps(_mm256_mul_ps(sq,_mm256_sub_ps(_mm256_set1_ps(.035f),_mm256_mul_ps(_mm256_set1_ps(.095f),t))),
       _mm256_add_ps(one,_mm256_mul_ps(_mm256_set1_ps(.45f),sq)));
   const auto oldDc=_mm256_load_ps(v.preDc+j);
   const auto dc=_mm256_add_ps(oldDc,_mm256_mul_ps(_mm256_set1_ps(c.dc),_mm256_sub_ps(delta,oldDc)));
   _mm256_store_ps(v.preDc+j,select(oldDc,dc,sig));
   const auto colour=_mm256_add_ps(lr,_mm256_mul_ps(amount,_mm256_add_ps(_mm256_sub_ps(delta,dc),_mm256_mul_ps(_mm256_set1_ps(.028f),lr))));
   const auto l=_mm256_moveldup_ps(colour),r=_mm256_movehdup_ps(colour);
   x=select(x,_mm256_mul_ps(half,_mm256_blend_ps(_mm256_add_ps(l,r),_mm256_sub_ps(l,r),0xaa)),sig);
   if(mode==0){
      const auto state=_mm256_load_ps(v.onePole+j);
      const auto pole=_mm256_add_ps(state,_mm256_mul_ps(_mm256_load_ps(f.onePole+j),_mm256_sub_ps(
         _mm256_mul_ps(x,_mm256_add_ps(one,_mm256_mul_ps(_mm256_load_ps(f.res+j),_mm256_set1_ps(.7f)))),state)));
      _mm256_store_ps(v.onePole+j,select(state,pole,mask));x=pole;
   }else{
      __m128 result[2];
      for(int h=0;h<2;h++){
         int i=j+4*h;const auto m=asDoubleMask(h?_mm256_extractf128_ps(mask,1):_mm256_castps256_ps128(mask));
         auto a=_mm256_load_pd(v.z1+i),b=_mm256_load_pd(v.z2+i);const auto oldA=a,oldB=b;
         const auto g=_mm256_load_pd(f.g+i),damp=_mm256_load_pd(f.damp+i);
         result[h]=svf4(h?_mm256_extractf128_ps(x,1):_mm256_castps256_ps128(x),a,b,g,damp,_mm256_load_pd(f.recip+i),mode==4?0:mode-1);
         _mm256_store_pd(v.z1+i,_mm256_blendv_pd(oldA,a,m));_mm256_store_pd(v.z2+i,_mm256_blendv_pd(oldB,b,m));
         if(mode==4){
             a=_mm256_load_pd(v.z3+i);b=_mm256_load_pd(v.z4+i);const auto oldC=a,oldD=b;
             result[h]=svf4(result[h],a,b,g,_mm256_set1_pd(double(1.4142f)),_mm256_load_pd(f.cascadeRecip+i),0);
             _mm256_store_pd(v.z3+i,_mm256_blendv_pd(oldC,a,m));_mm256_store_pd(v.z4+i,_mm256_blendv_pd(oldD,b,m));
         }
      }
      x=_mm256_insertf128_ps(_mm256_castps128_ps256(result[0]),result[1],1);
   }
   const auto oldBass=_mm256_load_ps(v.bass+j);
   if(mode==0||mode==1||mode==4){
      const auto bass=_mm256_add_ps(oldBass,_mm256_mul_ps(_mm256_set1_ps(c.bass),_mm256_sub_ps(x,oldBass)));
      _mm256_store_ps(v.bass+j,select(oldBass,bass,sig));
      const auto wet=_mm256_mul_ps(_mm256_mul_ps(_mm256_mul_ps(amount,_mm256_set1_ps(.125f)),clamp(_mm256_div_ps(_mm256_load_ps(f.res+j),_mm256_set1_ps(.95f)),zero,one)),clamp(_mm256_div_ps(_mm256_sub_ps(_mm256_load_ps(f.cutoff+j),_mm256_set1_ps(60.f)),_mm256_set1_ps(180.f)),zero,one));
      x=select(x,_mm256_add_ps(x,_mm256_mul_ps(wet,bass)),sig);
   }else _mm256_store_ps(v.bass+j,select(oldBass,zero,sig));
   _mm256_store_ps(f.audio+j,select(_mm256_load_ps(f.audio+j),x,mask));
 }
}
}

#endif

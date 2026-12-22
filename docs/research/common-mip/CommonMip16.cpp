#include "PackedTable16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 sameMipConcatPs(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256i sameMipConcatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 sameMipInterpolation(const uint64_t* ptr,__m256i x,__m256i /*y*/,__m256 frac) noexcept {
    alignas(32) int bins[8];_mm256_store_si256(reinterpret_cast<__m256i*>(bins),x);
    const auto a=_mm256_setr_epi64x(ptr[bins[0]],ptr[bins[1]],ptr[bins[2]],ptr[bins[3]]);
    const auto b=_mm256_setr_epi64x(ptr[bins[4]],ptr[bins[5]],ptr[bins[6]],ptr[bins[7]]);
    const auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto first=_mm256_permute2f128_ps(lo,hi,0x20),diff=_mm256_permute2f128_ps(lo,hi,0x31);
    return _mm256_add_ps(first,_mm256_mul_ps(frac,diff));
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderCommonMip16(double* phases,const double* rates,const double* logs,
                     const float* weights,const float* stereo,double pitch,double baseLod,int common,float minLod,float maxLod,
                     const PackedFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept {
    // Caller has established 16 aligned phases, positive increments below
    // .5, positive weights and level, and nonzero width for all lanes.
    const bool fixedMip=minLod==float(common)&&maxLod==float(common);
    const bool someZero=minLod==float(common);
    const auto* first=frame.first+common*512;
    const auto* second=frame.second+common*512;
    const auto one=_mm256_set1_pd(1.);
    const auto pitch4=_mm256_set1_pd(pitch),base4=_mm256_set1_pd(baseLod);
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<16;i+=8){
        double* p=phases+i;
        double* q=p+4;
        const auto stepA=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i)),stepB=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4));
        auto a=_mm256_add_pd(_mm256_load_pd(p),stepA),b=_mm256_add_pd(_mm256_load_pd(q),stepB);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(p,a);_mm256_store_pd(q,b);
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=sameMipConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(sameMipConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(fixedMip){
            value=sameMipInterpolation(first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=sameMipInterpolation(second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),sameMipConcatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i))),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i+4))))));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_set1_ps(float(common)));
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const auto sample=[&](const uint64_t* table) __attribute__((target("avx2"))) {
                auto a=sameMipInterpolation(table,x,y,frac);
                auto b=sameMipInterpolation(table+512,x,y,frac);
                auto v=_mm256_add_ps(a,_mm256_mul_ps(lodFrac,_mm256_sub_ps(b,a)));
                return someZero?_mm256_blendv_ps(v,a,noMipMix):v;
            };
            value=sample(first);
            if(frame.frameMix!=0.f){const auto other=sample(second);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)),mid=_mm256_mul_ps(value,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=s[j];
    }
}
}
#endif

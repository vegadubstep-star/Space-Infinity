#include "MipPair16.h"
#include <immintrin.h>
namespace infinity {
static inline __m256 concat(__m128 a,__m128 b) noexcept{return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
static inline __m256i concat(__m128i a,__m128i b) noexcept{return _mm256_inserti128_si256(_mm256_castsi128_si256(a),b,1);}
static inline __m256 interp(__m256 a,__m256 b,__m256 t) noexcept{return _mm256_add_ps(a,_mm256_mul_ps(t,_mm256_sub_ps(b,a)));}
static inline __m256 paddedInterp(const float* bank,__m256i ix,__m256 frac) noexcept{
    const auto a=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(bank),_mm256_castsi256_si128(ix),4);
    const auto b=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(bank),_mm256_extracti128_si256(ix,1),4);
    const auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    return interp(_mm256_permute2f128_ps(lo,hi,0x20),_mm256_permute2f128_ps(lo,hi,0x31),frac);
}
static inline __m256 pairInterp(const float* bank,const int* ix,__m256 phaseFrac,__m256 lodFrac,__m256 noMix,bool mixMip) noexcept{
    // Every unaligned 16-byte load is within a padded pair. Transpose
    // four scalar 128-bit loads into the original phase/mip channels.
    __m128 a=_mm_loadu_ps(bank+ix[0]),b=_mm_loadu_ps(bank+ix[1]),c=_mm_loadu_ps(bank+ix[2]),d=_mm_loadu_ps(bank+ix[3]);
    __m128 e=_mm_loadu_ps(bank+ix[4]),f=_mm_loadu_ps(bank+ix[5]),g=_mm_loadu_ps(bank+ix[6]),h=_mm_loadu_ps(bank+ix[7]);
    _MM_TRANSPOSE4_PS(a,b,c,d);_MM_TRANSPOSE4_PS(e,f,g,h);
    const auto lo=interp(concat(a,e),concat(c,g),phaseFrac);
    if(!mixMip)return lo;
    const auto hi=interp(concat(b,f),concat(d,h),phaseFrac);
    return _mm256_blendv_ps(interp(lo,hi,lodFrac),lo,noMix);
}
template<bool pair>
static inline void render(double* phases,const double* rates,const double* logs,const float* weights,const float* stereo,double pitch,double baseLod,bool allTopMip,const PairFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept{
    const auto one=_mm256_set1_pd(1.),pitch4=_mm256_set1_pd(pitch),base4=_mm256_set1_pd(baseLod),size=_mm256_set1_pd(512.);
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<16;i+=8){
        auto a=_mm256_add_pd(_mm256_load_pd(phases+i),_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i)));
        auto b=_mm256_add_pd(_mm256_load_pd(phases+i+4),_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4)));
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=concat(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(concat(ia,ib),mask511);
        auto mip=_mm256_setzero_si256();
        auto mix=zeroF;
        if(!allTopMip){
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),concat(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i))),_mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i+4))))));
            mip=_mm256_cvttps_epi32(lod);mix=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
        }
        const auto noMix=_mm256_cmp_ps(mix,zeroF,_CMP_EQ_OQ);
        const bool mixMip=_mm256_movemask_ps(noMix)!=255;
        __m256 value;
        if constexpr(pair){
            const auto off=_mm256_add_epi32(_mm256_mullo_epi32(mip,_mm256_set1_epi32(pairStride)),_mm256_slli_epi32(x,1));
            alignas(32) int ix[8];_mm256_store_si256(reinterpret_cast<__m256i*>(ix),off);
            value=pairInterp(frame.first,ix,frac,mix,noMix,mixMip);
            if(frame.frameMix!=0.f)value=interp(value,pairInterp(frame.second,ix,frac,mix,noMix,mixMip),fm);
        }else{
            const auto ix=_mm256_add_epi32(_mm256_mullo_epi32(mip,_mm256_set1_epi32(paddedStride)),x);
            const auto hx=_mm256_add_epi32(_mm256_mullo_epi32(_mm256_min_epi32(_mm256_add_epi32(mip,oneI),maxMip),_mm256_set1_epi32(paddedStride)),x);
            auto read=[&](const float* bank){auto lo=paddedInterp(bank,ix,frac);if(!mixMip)return lo;return _mm256_blendv_ps(interp(lo,paddedInterp(bank,hx,frac),mix),lo,noMix);};
            value=read(frame.first);if(frame.frameMix!=0.f)value=interp(value,read(frame.second),fm);
        }
        const auto mid=_mm256_mul_ps(value,_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)));
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=s[j];
    }
}
__attribute__((noinline)) void renderMipPair16(double* p,const double* r,const double* l,const float* w,const float* s,double pitch,double base,bool top,const PairFrameRead& f,float g,float wid,float& m,float& side) noexcept{render<true>(p,r,l,w,s,pitch,base,top,f,g,wid,m,side);}
__attribute__((noinline)) void renderPadded16(double* p,const double* r,const double* l,const float* w,const float* s,double pitch,double base,bool top,const PairFrameRead& f,float g,float wid,float& m,float& side) noexcept{render<false>(p,r,l,w,s,pitch,base,top,f,g,wid,m,side);}
}

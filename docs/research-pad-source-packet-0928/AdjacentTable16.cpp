#include "AdjacentTable16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 adjTableConcatPs(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256i adjTableConcatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 adjTableInterpolation(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    // Each original table contains adjacent floats. For all non-wrap lanes
    // read the pair with one 64-bit gather (4 lanes x2); no new data, no
    // interpolation approximation. Wrapped pairs use original safe gathers.
    if(_mm256_movemask_epi8(_mm256_cmpeq_epi32(_mm256_and_si256(x,_mm256_set1_epi32(511)),_mm256_set1_epi32(511)))) {
        const auto a=_mm256_i32gather_ps(ptr,x,4),b=_mm256_i32gather_ps(ptr,y,4);
        return _mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a)));
    }
    const auto a=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_castsi256_si128(x),4);
    const auto b=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_extracti128_si256(x,1),4);
    const auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto first=_mm256_permute2f128_ps(lo,hi,0x20),second=_mm256_permute2f128_ps(lo,hi,0x31);
    return _mm256_add_ps(first,_mm256_mul_ps(frac,_mm256_sub_ps(second,first)));
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderAdjacentTable16(double* phases,const double* rates,const double* logs,
                     const float* weights,const float* stereo,double pitch,double baseLod,bool allTopMip,
                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept {
    // Caller has established 16 aligned phases, positive increments below
    // .5, positive weights and level, and nonzero width for all lanes.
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
        const auto frac=adjTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(adjTableConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(allTopMip){
            value=adjTableInterpolation(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=adjTableInterpolation(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),adjTableConcatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i))),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i+4))))));
            const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
            const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
            const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
            value=adjTableInterpolation(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=adjTableInterpolation(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=adjTableInterpolation(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=adjTableInterpolation(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)),mid=_mm256_mul_ps(value,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=s[j];
    }
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void preparePadAdjacent16(double* phases,const double* rates,const double* logs,
                     double pitch,double baseLod,bool allTopMip,const BuiltinFrameRead& frame,float* values) noexcept {
    // Caller has established 16 aligned phases, positive increments below
    // .5, positive weights and level, and nonzero width for all lanes.
    const auto one=_mm256_set1_pd(1.);
    const auto pitch4=_mm256_set1_pd(pitch),base4=_mm256_set1_pd(baseLod);
    const auto fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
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
        const auto frac=adjTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(adjTableConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(allTopMip){
            value=adjTableInterpolation(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=adjTableInterpolation(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),adjTableConcatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i))),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i+4))))));
            const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
            const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
            const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
            value=adjTableInterpolation(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=adjTableInterpolation(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=adjTableInterpolation(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=adjTableInterpolation(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }
        _mm256_storeu_ps(values+i,value);
    }
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void advancePadAdjacent16(double* phases,const double* rates,double pitch) noexcept {
    const auto one=_mm256_set1_pd(1.),p=_mm256_set1_pd(pitch);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(p,_mm256_loadu_pd(rates+i));
        auto x=_mm256_add_pd(_mm256_load_pd(phases+i),step);
        x=_mm256_sub_pd(x,_mm256_and_pd(_mm256_cmp_pd(x,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phases+i,x);
    }
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void mixPadAdjacent16(const float* values,const float* weights,const float* stereo,
                     float level,float width,float& raw,float& rawSide) noexcept {
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width);
    for(int i=0;i<16;i+=8){
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i));
        const auto mid=_mm256_mul_ps(_mm256_loadu_ps(values+i),gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],t[8];_mm256_store_ps(m,mid);_mm256_store_ps(t,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=t[j];
    }
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void reconstructPadAdjacent16(float* values,const float* const* left,const float* const* right) noexcept {
    // Same centered halfband coefficients as the archived standalone
    // source-window study. Interpolate the value of *each independent tap*,
    // never a coherent sum, then use exact age gain and ordered stereo mix.
    constexpr float coefficients[16]={0.633034777987f,-0.201671938432f,0.110473420963f,-0.068748813062f,0.0443841379334f,-0.0286517655224f,0.0181246322513f,-0.0110798077053f,0.00646904514538f,-0.00356490738337f,0.00182892417774f,-0.000857917087101f,0.000358490102512f,-0.000127790912235f,3.5780950687e-05f,-6.26940563414e-06f};
    auto a=_mm256_setzero_ps(),b=a;
    for(int i=0;i<16;++i){
        const auto c=_mm256_set1_ps(coefficients[i]);
        a=_mm256_add_ps(a,_mm256_mul_ps(c,_mm256_add_ps(_mm256_loadu_ps(left[i]),_mm256_loadu_ps(right[i]))));
        b=_mm256_add_ps(b,_mm256_mul_ps(c,_mm256_add_ps(_mm256_loadu_ps(left[i]+8),_mm256_loadu_ps(right[i]+8))));
    }
    _mm256_storeu_ps(values,a);_mm256_storeu_ps(values+8,b);
}

}
#endif

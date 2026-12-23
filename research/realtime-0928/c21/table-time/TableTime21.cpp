#include "TableTime21.h"
#include "TransposeTime20.h"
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
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif

inline __m256 directTableInterpolation(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    alignas(32) int xi[8],yi[8];
    _mm256_store_si256(reinterpret_cast<__m256i*>(xi),x);
    _mm256_store_si256(reinterpret_cast<__m256i*>(yi),y);
    const auto a=_mm256_setr_ps(ptr[xi[0]],ptr[xi[1]],ptr[xi[2]],ptr[xi[3]],ptr[xi[4]],ptr[xi[5]],ptr[xi[6]],ptr[xi[7]]);
    const auto b=_mm256_setr_ps(ptr[yi[0]],ptr[yi[1]],ptr[yi[2]],ptr[yi[3]],ptr[yi[4]],ptr[yi[5]],ptr[yi[6]],ptr[yi[7]]);
    return _mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a)));
}

template<bool Scalar>
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 interp21(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    if constexpr(Scalar)return directTableInterpolation(ptr,x,y,frac);
    else return adjTableInterpolation(ptr,x,y,frac);
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderDirectTable16(double* phases,const double* rates,const double* logs,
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
            value=interp21<true>(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=interp21<true>(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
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
            value=interp21<true>(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=interp21<true>(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=interp21<true>(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=interp21<true>(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)),mid=_mm256_mul_ps(value,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)rawSide+=s[j];
    }
}

template<bool Scalar>
#if !defined(_MSC_VER)
__attribute__((target("avx2"),noinline))
#endif
void tableTime8(double* phases,const double* rates,const double* logs,const float* weights,const float* stereo,
    const double* pitch,const double* lods,const bool* allTopMip,const BuiltinFrameRead& frame,
    const float* level,const float* width,float* raw,float* rawSide) noexcept {
    const auto one=_mm256_set1_pd(1.);const auto fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<16;i+=8){
        auto a=_mm256_load_pd(phases+i),b=_mm256_load_pd(phases+i+4);
        const auto rA=_mm256_loadu_pd(rates+i),rB=_mm256_loadu_pd(rates+i+4);
        const auto logA=_mm256_loadu_pd(logs+i),logB=_mm256_loadu_pd(logs+i+4);
        const auto wgt=_mm256_loadu_ps(weights+i),st=_mm256_loadu_ps(stereo+i);
        __m256 m[8],s[8];
        for(int t=0;t<8;++t){
            const auto pitch4=_mm256_set1_pd(pitch[t]),base4=_mm256_set1_pd(lods[t]);
            const auto stepA=_mm256_mul_pd(pitch4,rA),stepB=_mm256_mul_pd(pitch4,rB);
            a=_mm256_add_pd(a,stepA);b=_mm256_add_pd(b,stepB);
            a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
            b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=adjTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(adjTableConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(allTopMip[t]){
            value=interp21<Scalar>(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=interp21<Scalar>(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),adjTableConcatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,logA)),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,logB)))));
            const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
            const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
            const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
            value=interp21<Scalar>(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=interp21<Scalar>(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=interp21<Scalar>(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=interp21<Scalar>(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }

            m[t]=_mm256_mul_ps(value,_mm256_mul_ps(_mm256_set1_ps(level[t]),wgt));
            s[t]=_mm256_mul_ps(_mm256_mul_ps(m[t],_mm256_set1_ps(width[t])),st);
        }
        _mm256_storeu_ps(raw,temporal::sumTranspose8(m,_mm256_loadu_ps(raw)));
        _mm256_storeu_ps(rawSide,temporal::sumTranspose8(s,_mm256_loadu_ps(rawSide)));
        _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
    }
}
template void tableTime8<false>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const float*,const float*,float*,float*) noexcept;
template void tableTime8<true>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const float*,const float*,float*,float*) noexcept;
}
#endif

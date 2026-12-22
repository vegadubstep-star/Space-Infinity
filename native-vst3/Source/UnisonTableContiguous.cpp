#include "UnisonTableContiguous.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 concatPs(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256i concatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 interpolation(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    const auto a=_mm256_i32gather_ps(ptr,x,4),b=_mm256_i32gather_ps(ptr,y,4);
    return _mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a)));
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderTableContiguous(double* phases,const double* rates,const double* logs,
                     const float* weights,const float* stereo,int total,double pitch,double baseLod,bool allTopMip,
                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept {
    if(total<8||total%8||(reinterpret_cast<std::uintptr_t>(phases)&31u)!=0){renderTableAvx2(phases[0],phases+1,rates,logs,weights,stereo,total,pitch,baseLod,allTopMip,frame,level,width,raw,rawSide);return;}
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),lo=_mm256_set1_pd(-1.),hi=_mm256_set1_pd(2.);
    const auto pitch4=_mm256_set1_pd(pitch),base4=_mm256_set1_pd(baseLod);
    const auto gain8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto sign=_mm256_set1_pd(-0.0),size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<total;i+=8){
        double* p=phases+i;
        double* q=p+4;
        const auto stepA=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i)),stepB=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4));
        auto a=_mm256_add_pd(_mm256_load_pd(p),stepA),b=_mm256_add_pd(_mm256_load_pd(q),stepB);
        const auto okA=_mm256_and_pd(_mm256_cmp_pd(a,lo,_CMP_GE_OQ),_mm256_cmp_pd(a,hi,_CMP_LT_OQ));
        const auto okB=_mm256_and_pd(_mm256_cmp_pd(b,lo,_CMP_GE_OQ),_mm256_cmp_pd(b,hi,_CMP_LT_OQ));
        if(_mm256_movemask_pd(_mm256_and_pd(okA,okB))!=15){
            if(i==0)renderTableAvx2(phases[0],phases+1,rates,logs,weights,stereo,total,pitch,baseLod,allTopMip,frame,level,width,raw,rawSide);
            else renderTableAvx2(*p,p+1,rates+i,logs+i,weights+i,stereo+i,total-i,pitch,baseLod,allTopMip,frame,level,width,raw,rawSide);
            return;
        }
        a=_mm256_add_pd(_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(a,zero,_CMP_LT_OQ),one));
        b=_mm256_add_pd(_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one)),_mm256_and_pd(_mm256_cmp_pd(b,zero,_CMP_LT_OQ),one));
        _mm256_store_pd(p,a);_mm256_store_pd(q,b);
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=concatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(concatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(allTopMip){
            value=interpolation(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=interpolation(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),concatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i))),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i+4))))));
            const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
            const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
            const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
            value=interpolation(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=interpolation(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=interpolation(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=interpolation(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }
        const auto gains=_mm256_mul_ps(gain8,_mm256_loadu_ps(weights+i)),mid=_mm256_mul_ps(value,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        const int reject=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(sign,stepA),_mm256_set1_pd(.5),_CMP_GE_OQ))
                        |(_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(sign,stepB),_mm256_set1_pd(.5),_CMP_GE_OQ))<<4)
                        |_mm256_movemask_ps(_mm256_cmp_ps(gains,zeroF,_CMP_EQ_OQ));
        if(reject==0){for(int j=0;j<8;++j)raw+=m[j];if(width>0)for(int j=0;j<8;++j)rawSide+=s[j];}
        else for(int j=0;j<8;++j)if(!(reject&(1<<j))){raw+=m[j];if(width>0)rawSide+=s[j];}
    }
}
}
#endif

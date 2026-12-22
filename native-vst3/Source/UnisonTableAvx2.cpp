#include "UnisonTableAvx2.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cmath>
namespace infinity {
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderTableAvx2(double& phase,double* extras,const double* rates,const double* logs,
                     const float* weights,const float* stereo,int total,double pitch,double baseLod,bool allTopMip,
                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept {
    const auto scalarTap=[&](int i,double& position){
        const double increment=pitch*rates[i];
        position+=increment;
        if(position<0||position>=1)position-=std::floor(position);
        const float gain=level*weights[i];
        if(gain==0||std::abs(increment)>=.5)return;
        const float sample=allTopMip?frame.sampleMip0Wrapped(position):
                         frame.sampleWrapped(position,std::clamp(float(baseLod+logs[i]),0.f,8.f));
        raw+=sample*gain;
        if(width>0)rawSide+=sample*gain*width*stereo[i];
    };
    // Scalar centre and a separate SIMD extras span avoid copying the first phase.
    if(total<=0)return;
    scalarTap(0,phase);
    const auto pitch4=_mm256_set1_pd(pitch),one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
    const auto lowBound=_mm256_set1_pd(-1.),highBound=_mm256_set1_pd(2.);
    const auto sign=_mm256_set1_pd(-0.);
    const auto gain4=_mm_set1_ps(level),width4=_mm_set1_ps(width);const auto base4=_mm256_set1_pd(baseLod);
    const auto mask511=_mm_set1_epi32(511),oneI=_mm_set1_epi32(1),maxMip=_mm_set1_epi32(8);
    const auto zeroF=_mm_setzero_ps(),maxLod=_mm_set1_ps(8.f),fm=_mm_set1_ps(frame.frameMix);
    int i=1;
    for(;i+3<total;i+=4) {
        auto* positions=extras+i-1;
        const auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        const auto next=_mm256_add_pd(_mm256_loadu_pd(positions),step);
        const auto valid=_mm256_and_pd(_mm256_cmp_pd(next,lowBound,_CMP_GE_OQ),_mm256_cmp_pd(next,highBound,_CMP_LT_OQ));
        if(_mm256_movemask_pd(valid)!=15){for(int j=0;j<4;++j)scalarTap(i+j,positions[j]);continue;}
        const auto wrapped=_mm256_add_pd(_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one)),
                                       _mm256_and_pd(_mm256_cmp_pd(next,zero,_CMP_LT_OQ),one));
        _mm256_storeu_pd(positions,wrapped);
        const auto p=_mm256_mul_pd(wrapped,_mm256_set1_pd(512.));
        const auto index=_mm256_cvttpd_epi32(p);
        const auto frac=_mm256_cvtpd_ps(_mm256_sub_pd(p,_mm256_cvtepi32_pd(index)));
        const auto x=_mm_and_si128(index,mask511),y=_mm_and_si128(_mm_add_epi32(x,oneI),mask511);
        __m128 frameValue{},frameValue2{};
        if(allTopMip){
            const auto a=_mm_i32gather_ps(frame.first,x,4),b=_mm_i32gather_ps(frame.first,y,4);
            frameValue=_mm_add_ps(a,_mm_mul_ps(frac,_mm_sub_ps(b,a)));
            if(frame.frameMix!=0){
                const auto c=_mm_i32gather_ps(frame.second,x,4),d=_mm_i32gather_ps(frame.second,y,4);
                frameValue2=_mm_add_ps(c,_mm_mul_ps(frac,_mm_sub_ps(d,c)));
                frameValue=_mm_add_ps(frameValue,_mm_mul_ps(fm,_mm_sub_ps(frameValue2,frameValue)));
            }
        }else{
            const auto lod=_mm_max_ps(zeroF,_mm_min_ps(maxLod,_mm256_cvtpd_ps(_mm256_add_pd(base4,_mm256_loadu_pd(logs+i)))));
            const auto mip=_mm_cvttps_epi32(lod);
            const auto lodFrac=_mm_sub_ps(lod,_mm_cvtepi32_ps(mip));
            const auto mipNext=_mm_min_epi32(maxMip,_mm_add_epi32(mip,oneI));
            const auto lo=_mm_slli_epi32(mip,9),hi=_mm_slli_epi32(mipNext,9);
            const auto lx=_mm_add_epi32(lo,x),ly=_mm_add_epi32(lo,y),hx=_mm_add_epi32(hi,x),hy=_mm_add_epi32(hi,y);
            // High index clamped to mip 8, so lanes with lod exactly 8 cannot
            // address another frame or family. Mask zero mix to match scalar.
            const auto noMipMix=_mm_cmpeq_ps(lodFrac,zeroF);
            const auto a=_mm_i32gather_ps(frame.first,lx,4),b=_mm_i32gather_ps(frame.first,ly,4);
            frameValue=_mm_add_ps(a,_mm_mul_ps(frac,_mm_sub_ps(b,a)));
            if(_mm_movemask_ps(noMipMix)!=15){
                const auto c=_mm_i32gather_ps(frame.first,hx,4),d=_mm_i32gather_ps(frame.first,hy,4);
                const auto alt=_mm_add_ps(c,_mm_mul_ps(frac,_mm_sub_ps(d,c)));
                frameValue=_mm_blendv_ps(_mm_add_ps(frameValue,_mm_mul_ps(lodFrac,_mm_sub_ps(alt,frameValue))),frameValue,noMipMix);
            }
            if(frame.frameMix!=0){
                const auto c=_mm_i32gather_ps(frame.second,lx,4),d=_mm_i32gather_ps(frame.second,ly,4);
                frameValue2=_mm_add_ps(c,_mm_mul_ps(frac,_mm_sub_ps(d,c)));
                if(_mm_movemask_ps(noMipMix)!=15){
                    const auto e=_mm_i32gather_ps(frame.second,hx,4),f=_mm_i32gather_ps(frame.second,hy,4);
                    const auto alt=_mm_add_ps(e,_mm_mul_ps(frac,_mm_sub_ps(f,e)));
                    frameValue2=_mm_blendv_ps(_mm_add_ps(frameValue2,_mm_mul_ps(lodFrac,_mm_sub_ps(alt,frameValue2))),frameValue2,noMipMix);
                }
                frameValue=_mm_add_ps(frameValue,_mm_mul_ps(fm,_mm_sub_ps(frameValue2,frameValue)));
            }
        }
        const auto gains=_mm_mul_ps(gain4,_mm_loadu_ps(weights+i));
        const auto mid=_mm_mul_ps(frameValue,gains);
        const auto side=_mm_mul_ps(_mm_mul_ps(mid,width4),_mm_loadu_ps(stereo+i));
        const int reject=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(sign,step),_mm256_set1_pd(.5),_CMP_GE_OQ))
            |_mm_movemask_ps(_mm_cmpeq_ps(gains,zeroF));
        float m[4],s[4];_mm_storeu_ps(m,mid);_mm_storeu_ps(s,side);
        for(int j=0;j<4;++j)if(!(reject&(1<<j))){raw+=m[j];if(width>0)rawSide+=s[j];}
    }
    for(;i<total;++i)scalarTap(i,extras[i-1]);
}
}
#endif

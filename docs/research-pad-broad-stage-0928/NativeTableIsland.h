#pragma once
#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include <complex>
#include <immintrin.h>

// Source-only 2x research. All 4x phase steps evaluated, including the
// odd skipped source evaluation. Immutable filtered table banks preserve
// original mip and scan interpolation below their explicitly declared guard.
// This version prepares banks from a conservative per-note pitch bound.
// No runtime CPU-dependent selection or tail changes.
namespace nativeisland {
constexpr int length=2048;
constexpr double p=3.1415926535897932384626433832795;
struct Bank {
    // each frame has the original nine mip levels. 512-point periodic
    // linear reconstruction becomes a 2048-point bandlimited representation.
    std::vector<float> data;
    void build(const float* original,double maxHz,int host) {
        data.resize(9*length);
        juce::dsp::FFT fft(11);
        for(int level=0;level<9;++level) {
            std::vector<std::complex<double>> bins(length);
            const float* t=original+level*512;
            for(int i=0;i<length;++i) {
                const int a=i/4,b=(a+1)&511;
                bins[i]=double(t[a])+.25*(i&3)*(double(t[b])-t[a]);
            }
            fft.transform(bins,false);
            for(int k=0;k<length;++k) {
                int h=std::min(k,length-k);
                double hz=h*maxHz;
                // Guard starts above the entire common host Nyquist.
                // The stopband finishes below 2x source Nyquist.
                const double x=std::clamp((hz/host-.43)/.055,0.,1.);
                bins[k]*=.5+.5*std::cos(p*x);
            }
            fft.transform(bins,true);
            for(int k=0;k<length;++k)data[level*length+k]=float(bins[k].real());
        }
    }
};
inline __m256 concat(__m128 x,__m128 y){return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
inline __m256i concatI(__m128i x,__m128i y){return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
inline __m256 read(const float* table,__m256i index,__m256i next,__m256 mix) {
    auto a=_mm256_i32gather_ps(table,index,4),b=_mm256_i32gather_ps(table,next,4);
    return _mm256_add_ps(a,_mm256_mul_ps(mix,_mm256_sub_ps(b,a)));
}
inline void advance(double* phase,const double* ratio,double pitch) {
    const auto q=_mm256_set1_pd(pitch),one=_mm256_set1_pd(1.);
    for(int i=0;i<16;i+=4){
        auto a=_mm256_add_pd(_mm256_load_pd(phase+i),_mm256_mul_pd(q,_mm256_loadu_pd(ratio+i)));
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phase+i,a);
    }
}
inline void render(double* phase,const double* ratio,const double* logs,const float* weights,const float* stereo,
                   double pitch,double baseLod,const float* a,const float* b,float blend,float gain,float width,
                   float& mid,float& side) {
    const auto q=_mm256_set1_pd(pitch),one=_mm256_set1_pd(1.),size=_mm256_set1_pd(length),base=_mm256_set1_pd(baseLod);
    const auto mask=_mm256_set1_epi32(length-1),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    const auto zero=_mm256_setzero_ps(),hi=_mm256_set1_ps(8.f),fm=_mm256_set1_ps(blend);
    const auto g=_mm256_set1_ps(gain),w=_mm256_set1_ps(width);
    for(int i=0;i<16;i+=8) {
        auto p0=_mm256_add_pd(_mm256_load_pd(phase+i),_mm256_mul_pd(q,_mm256_loadu_pd(ratio+i)));
        auto p1=_mm256_add_pd(_mm256_load_pd(phase+i+4),_mm256_mul_pd(q,_mm256_loadu_pd(ratio+i+4)));
        p0=_mm256_sub_pd(p0,_mm256_and_pd(_mm256_cmp_pd(p0,one,_CMP_GE_OQ),one));
        p1=_mm256_sub_pd(p1,_mm256_and_pd(_mm256_cmp_pd(p1,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phase+i,p0);_mm256_store_pd(phase+i+4,p1);
        auto x0=_mm256_mul_pd(p0,size),x1=_mm256_mul_pd(p1,size);
        auto i0=_mm256_cvttpd_epi32(x0),i1=_mm256_cvttpd_epi32(x1);
        auto x=_mm256_and_si256(concatI(i0,i1),mask),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask);
        auto f=concat(_mm256_cvtpd_ps(_mm256_sub_pd(x0,_mm256_cvtepi32_pd(i0))),_mm256_cvtpd_ps(_mm256_sub_pd(x1,_mm256_cvtepi32_pd(i1))));
        auto lod=_mm256_max_ps(zero,_mm256_min_ps(hi,concat(_mm256_cvtpd_ps(_mm256_add_pd(base,_mm256_loadu_pd(logs+i))),_mm256_cvtpd_ps(_mm256_add_pd(base,_mm256_loadu_pd(logs+i+4))))));
        auto m=_mm256_cvttps_epi32(lod),m1=_mm256_min_epi32(maxMip,_mm256_add_epi32(m,oneI));
        auto lo=_mm256_slli_epi32(m,11),up=_mm256_slli_epi32(m1,11);
        auto fLod=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(m));
        const auto readMip=[&](const float* table){
            auto v=read(table,_mm256_add_epi32(lo,x),_mm256_add_epi32(lo,y),f);
            if(_mm256_movemask_ps(_mm256_cmp_ps(fLod,zero,_CMP_EQ_OQ))!=255){
                auto u=read(table,_mm256_add_epi32(up,x),_mm256_add_epi32(up,y),f);
                v=_mm256_add_ps(v,_mm256_mul_ps(fLod,_mm256_sub_ps(u,v)));
            }
            return v;
        };
        auto v=readMip(a);
        if(blend!=0.f){auto t=readMip(b);v=_mm256_add_ps(v,_mm256_mul_ps(fm,_mm256_sub_ps(t,v)));}
        auto mm=_mm256_mul_ps(v,_mm256_mul_ps(g,_mm256_loadu_ps(weights+i)));
        auto ss=_mm256_mul_ps(_mm256_mul_ps(mm,w),_mm256_loadu_ps(stereo+i));
        alignas(32) float M[8],S[8];_mm256_store_ps(M,mm);_mm256_store_ps(S,ss);
        for(int k=0;k<8;++k)mid+=M[k];for(int k=0;k<8;++k)side+=S[k];
    }
}
}

#include "NativeEdgeQuality.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::nativeedge {
#if defined(_MSC_VER)
#define EDGE_AVX2
#else
#define EDGE_AVX2 __attribute__((target("avx2")))
#endif
namespace {
// All four lanes are proven positive with increment <= 1/radius.
// Both distances may contribute; clamp to the zero guard sample.
EDGE_AVX2 inline __m128 lookup(const float* table,__m256d distance,__m256d inv) noexcept{
    const auto x=_mm256_cvtpd_ps(_mm256_min_pd(_mm256_mul_pd(distance,inv),_mm256_set1_pd(StepTable::points)));
    const auto index=_mm_cvttps_epi32(x);
    const auto f=_mm_sub_ps(x,_mm_cvtepi32_ps(index));
    const auto a=_mm_i32gather_ps(table,index,4);
    const auto b=_mm_i32gather_ps(table,_mm_add_epi32(index,_mm_set1_epi32(1)),4);
    return _mm_add_ps(a,_mm_mul_ps(f,_mm_sub_ps(b,a)));
}
EDGE_AVX2 inline __m128 edge(const float* table,__m256d phase,__m256d inv) noexcept{
    const auto one=_mm256_set1_pd(1.);
    return _mm_mul_ps(_mm_set1_ps(2.f),_mm_sub_ps(lookup(table,phase,inv),lookup(table,_mm256_sub_pd(one,phase),inv)));
}
template<bool Pulse>
EDGE_AVX2 void render(const StepTable& t,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     float& mid,float& side) noexcept{
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
    const auto pitch4=_mm256_set1_pd(pitch),duty4=_mm256_set1_pd(duty);
    const auto* table=t.data();
    const auto scale=_mm256_set1_pd(StepTable::resolution);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        const auto original=_mm256_loadu_pd(phases+i);
        if(_mm256_movemask_pd(_mm256_and_pd(_mm256_and_pd(_mm256_cmp_pd(step,zero,_CMP_GT_OQ),
            _mm256_cmp_pd(step,_mm256_set1_pd(1./StepTable::radius),_CMP_LE_OQ)),
            _mm256_and_pd(_mm256_cmp_pd(original,zero,_CMP_GE_OQ),_mm256_cmp_pd(original,one,_CMP_LT_OQ))))!=15){
            // Unsupported pitch/phase bounds: keep all periodic overlaps.
            for(int j=i;j<i+4;++j){
                const double d=pitch*rates[j];
                phases[j]=wrap(phases[j]+d);
                const float v=Pulse?pulseWith(t,phases[j],d,duty):sawWith(t,phases[j],d);
                const float gain=level*weights[j];
                if(gain==0)continue;
                mid+=v*gain;if(width>0)side+=v*gain*width*stereo[j];
            }
            continue;
        }
        const auto next=_mm256_add_pd(original,step);
        const auto phase=_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);
        const auto inv=_mm256_div_pd(scale,step);
        const auto correction=edge(table,phase,inv);
        __m128 wave;
        if constexpr(Pulse){
            const auto delta=_mm256_sub_pd(phase,duty4);
            const auto falling=_mm256_add_pd(delta,_mm256_and_pd(_mm256_cmp_pd(delta,zero,_CMP_LT_OQ),one));
            // Convert comparison mask via sign bit; no phase-rounding errors
            // in determining the discontinuity polarity.
            const int mask=_mm256_movemask_pd(_mm256_cmp_pd(phase,duty4,_CMP_LT_OQ));
            const auto raw=_mm_set_ps(mask&8?1.f:-1.f,mask&4?1.f:-1.f,mask&2?1.f:-1.f,mask&1?1.f:-1.f);
            wave=_mm_sub_ps(_mm_add_ps(raw,correction),edge(table,falling,inv));
        }else{
            wave=_mm_sub_ps(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(phase,phase),one)),correction);
        }
        const auto gain=_mm_mul_ps(_mm_set1_ps(level),_mm_loadu_ps(weights+i));
        const auto m=_mm_mul_ps(wave,gain);
        const auto s=_mm_mul_ps(_mm_mul_ps(m,_mm_set1_ps(width)),_mm_loadu_ps(stereo+i));
        float a[4],b[4];_mm_storeu_ps(a,m);_mm_storeu_ps(b,s);
        // Preserve the existing sequential tap accumulation.
        for(int j=0;j<4;++j){mid+=a[j];if(width>0)side+=b[j];}
    }
}
}
EDGE_AVX2 void renderStackAvx2(const StepTable& t,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     bool pulse,float& mid,float& side) noexcept{
    if(pulse)render<true>(t,phases,rates,weights,stereo,pitch,duty,level,width,mid,side);
    else render<false>(t,phases,rates,weights,stereo,pitch,duty,level,width,mid,side);
}
}
#endif

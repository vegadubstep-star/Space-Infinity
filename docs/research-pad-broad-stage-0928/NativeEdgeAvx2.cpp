#include "NativeEdgeQuality.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <cstring>
namespace infinity::nativeedge {
#if defined(_MSC_VER)
#define EDGE_AVX2
#else
#define EDGE_AVX2 __attribute__((target("avx2")))
#endif
namespace {
// All four lanes are proven positive with increment <= 2/radius.
// Both distances may contribute; clamp to the zero guard sample.
template<bool Adjacent=false>
EDGE_AVX2 inline __m128 lookup(const StepTable& t,__m256d distance,__m256d inv,__m256d limit) noexcept{
    const auto coordinate=_mm256_mul_pd(distance,inv);
    if(_mm256_movemask_pd(_mm256_cmp_pd(coordinate,limit,_CMP_LT_OQ))==0)return _mm_setzero_ps();
    const auto x=_mm256_cvtpd_ps(_mm256_min_pd(coordinate,limit));
    const auto index=_mm_cvttps_epi32(x);
    const auto f=_mm_sub_ps(x,_mm_cvtepi32_ps(index));
    __m128 a,b;
    if constexpr(Adjacent){
        // Four exact adjacent float pairs, loaded via memcpy (no pointer
        // aliasing violation and no separate table/quantization). Scalar
        // integer loads avoid two hardware gathers on the tested x64 core.
        static_assert(sizeof(long long)==2*sizeof(float),"adjacent floats");
        const auto* data=t.data();
        const auto q0=_mm_cvtsi128_si32(index),q1=_mm_extract_epi32(index,1),q2=_mm_extract_epi32(index,2),q3=_mm_extract_epi32(index,3);
        long long p0,p1,p2,p3;
        std::memcpy(&p0,data+q0,sizeof(p0));std::memcpy(&p1,data+q1,sizeof(p1));
        std::memcpy(&p2,data+q2,sizeof(p2));std::memcpy(&p3,data+q3,sizeof(p3));
        const auto lo=_mm_castsi128_ps(_mm_set_epi64x(p1,p0));
        const auto hi=_mm_castsi128_ps(_mm_set_epi64x(p3,p2));
        a=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0));
        b=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1));
    }else{
        const auto* table=t.data();
        a=_mm_i32gather_ps(table,index,4);
        b=_mm_i32gather_ps(table,_mm_add_epi32(index,_mm_set1_epi32(1)),4);
    }
    return _mm_add_ps(a,_mm_mul_ps(f,_mm_sub_ps(b,a)));
}
template<bool Adjacent=false>
EDGE_AVX2 inline __m128 edge(const StepTable& t,__m256d phase,__m256d inv,__m256d limit,bool nearest,bool twoPeriods) noexcept{
    const auto one=_mm256_set1_pd(1.);
    const auto opposite=_mm256_sub_pd(one,phase);
    if(nearest){
        // Nonoverlap is proven for every lane. One gather pair rather than
        // two; the opposite edge is exactly zero even at the midpoint.
        const auto near=_mm256_min_pd(phase,opposite);
        const auto polarity=_mm256_cvtpd_ps(_mm256_blendv_pd(_mm256_set1_pd(2.),_mm256_set1_pd(-2.),
            _mm256_cmp_pd(phase,_mm256_set1_pd(.5),_CMP_GT_OQ)));
        return _mm_mul_ps(polarity,lookup<Adjacent>(t,near,inv,limit));
    }
    auto positive=lookup<Adjacent>(t,phase,inv,limit),negative=lookup<Adjacent>(t,opposite,inv,limit);
    if(twoPeriods){
        positive=_mm_add_ps(positive,lookup<Adjacent>(t,_mm256_add_pd(phase,one),inv,limit));
        negative=_mm_add_ps(negative,lookup<Adjacent>(t,_mm256_add_pd(opposite,one),inv,limit));
    }
    return _mm_mul_ps(_mm_set1_ps(2.f),_mm_sub_ps(positive,negative));
}
template<bool Pulse>
EDGE_AVX2 void render(const StepTable& t,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     float& mid,float& side) noexcept{
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
    const auto pitch4=_mm256_set1_pd(pitch),duty4=_mm256_set1_pd(duty);
    const auto scale=_mm256_set1_pd(StepTable::resolution),limit=_mm256_set1_pd(t.points);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        const auto original=_mm256_loadu_pd(phases+i);
        if(_mm256_movemask_pd(_mm256_and_pd(_mm256_and_pd(_mm256_cmp_pd(step,zero,_CMP_GT_OQ),
            _mm256_cmp_pd(step,_mm256_set1_pd(2./t.radius),_CMP_LE_OQ)),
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
        const bool nearest=_mm256_movemask_pd(_mm256_cmp_pd(step,_mm256_set1_pd(.5/t.radius),_CMP_LE_OQ))==15;
        const bool twoPeriods=_mm256_movemask_pd(_mm256_cmp_pd(step,_mm256_set1_pd(1./t.radius),_CMP_GT_OQ))!=0;
        const auto correction=edge(t,phase,inv,limit,nearest,twoPeriods);
        __m128 wave;
        if constexpr(Pulse){
            const auto delta=_mm256_sub_pd(phase,duty4);
            const auto falling=_mm256_add_pd(delta,_mm256_and_pd(_mm256_cmp_pd(delta,zero,_CMP_LT_OQ),one));
            // Convert comparison mask via sign bit; no phase-rounding errors
            // in determining the discontinuity polarity.
            const int mask=_mm256_movemask_pd(_mm256_cmp_pd(phase,duty4,_CMP_LT_OQ));
            const auto raw=_mm_set_ps(mask&8?1.f:-1.f,mask&4?1.f:-1.f,mask&2?1.f:-1.f,mask&1?1.f:-1.f);
            wave=_mm_sub_ps(_mm_add_ps(raw,correction),edge(t,falling,inv,limit,nearest,twoPeriods));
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
// Caller proves positive normalized phases and the same conservative
// full-stack disjoint support bound as the portable renderer. No generic
// per-group validation or second edge lookup is necessary. Unchanged
// renderStackAvx2 handles every other case.
// Full stack vectorization of the same float triangle slope correction.
// Caller-proven phase range is checked here for independently moving taps.
namespace {
EDGE_AVX2 inline __m128 ramp4(const RawTriangleRamp& t,__m256d distance,
                              __m256d extent,__m256d scale) noexcept{
    const auto active=_mm256_cmp_pd(distance,extent,_CMP_LT_OQ);
    const int mask=_mm256_movemask_pd(active);
    if(mask==0)return _mm_setzero_ps();
    const auto coordinate=_mm256_min_pd(_mm256_mul_pd(distance,scale),_mm256_set1_pd(RawTriangleRamp::points));
    const auto index=_mm256_cvttpd_epi32(coordinate);
    const auto f=_mm256_cvtpd_ps(_mm256_sub_pd(coordinate,_mm256_cvtepi32_pd(index)));
    const auto* data=t.data();
    const auto q0=_mm_cvtsi128_si32(index),q1=_mm_extract_epi32(index,1),q2=_mm_extract_epi32(index,2),q3=_mm_extract_epi32(index,3);
    long long p0,p1,p2,p3;
    std::memcpy(&p0,data+q0,sizeof(p0));std::memcpy(&p1,data+q1,sizeof(p1));
    std::memcpy(&p2,data+q2,sizeof(p2));std::memcpy(&p3,data+q3,sizeof(p3));
    const auto lo=_mm_castsi128_ps(_mm_set_epi64x(p1,p0)),hi=_mm_castsi128_ps(_mm_set_epi64x(p3,p2));
    const auto a=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0)),b=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1));
    const auto value=_mm_add_ps(a,_mm_mul_ps(f,_mm_sub_ps(b,a)));
    if(mask==15)return value;
    return _mm_and_ps(value,_mm_castsi128_ps(_mm_set_epi32(mask&8?-1:0,mask&4?-1:0,mask&2?-1:0,mask&1?-1:0)));
}
}
EDGE_AVX2 void renderTriangle16Avx2(const RawTriangleRamp& t,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,float level,float width,
    float& mid,float& side) noexcept{
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),half=_mm256_set1_pd(.5),signbit=_mm256_set1_pd(-0.);
    const auto pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(detuneOffset),size=_mm256_set1_pd(StepTable::resolution);
    const auto level4=_mm_set1_ps(level),width4=_mm_set1_ps(width);
    for(int i=0;i<16;i+=4){
        auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        if(detuneOffset!=0.)step=_mm256_mul_pd(step,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i))));
        const auto original=_mm256_loadu_pd(phases+i);
        const auto extent=_mm256_mul_pd(step,_mm256_set1_pd(RawTriangleRamp::radius));
        const int nearest=_mm256_movemask_pd(_mm256_cmp_pd(extent,half,_CMP_LE_OQ));
        // Mixed nearest/overlap groups and periods outside the bounded
        // support use the same complete periodic scalar renderer.
        const auto valid=_mm256_and_pd(_mm256_and_pd(_mm256_cmp_pd(step,_mm256_set1_pd(1.e-300),_CMP_GE_OQ),
            _mm256_cmp_pd(extent,one,_CMP_LE_OQ)),_mm256_and_pd(_mm256_cmp_pd(original,zero,_CMP_GE_OQ),_mm256_cmp_pd(original,one,_CMP_LT_OQ)));
        if(_mm256_movemask_pd(valid)!=15||(nearest!=0&&nearest!=15)){
            for(int k=i;k<i+4;++k){
                const double d=pitch*rates[k]*(detuneOffset==0.?1.:1.+detuneOffset*spread[k]);
                phases[k]=wrap(phases[k]+d);
                const float g=level*weights[k];if(g==0.f)continue;
                const float x=t.sample(phases[k],d)*g;mid+=x;
                if(width>0.f)side+=x*width*stereo[k];
            }
            continue;
        }
        const auto next=_mm256_add_pd(original,step);
        const auto phase=_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);
        const auto halfDistance=_mm256_andnot_pd(signbit,_mm256_sub_pd(phase,half));
        const auto raw=_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(4.),halfDistance),one));
        const auto scale=_mm256_div_pd(size,step);
        __m128 corr;
        if(nearest==15){
            const auto zeroDistance=_mm256_min_pd(phase,_mm256_sub_pd(one,phase));
            // If both slopes' support is disjoint, only one is nonzero.
            if(_mm256_movemask_pd(_mm256_cmp_pd(extent,_mm256_set1_pd(.25),_CMP_LE_OQ))==15){
                const auto nearHalf=_mm256_cmp_pd(halfDistance,zeroDistance,_CMP_LE_OQ);
                const int polarity=_mm256_movemask_pd(nearHalf);
                const auto sign=_mm_set_epi32(polarity&8?0:(-2147483647-1),polarity&4?0:(-2147483647-1),
                    polarity&2?0:(-2147483647-1),polarity&1?0:(-2147483647-1));
                corr=_mm_xor_ps(ramp4(t,_mm256_min_pd(halfDistance,zeroDistance),extent,scale),_mm_castsi128_ps(sign));
            }else corr=_mm_sub_ps(ramp4(t,halfDistance,extent,scale),ramp4(t,zeroDistance,extent,scale));
        }else{
            const auto other=_mm256_blendv_pd(_mm256_sub_pd(phase,half),_mm256_add_pd(phase,half),_mm256_cmp_pd(phase,half,_CMP_LT_OQ));
            corr=_mm_sub_ps(_mm_add_ps(ramp4(t,other,extent,scale),ramp4(t,_mm256_sub_pd(one,other),extent,scale)),
                _mm_add_ps(ramp4(t,phase,extent,scale),ramp4(t,_mm256_sub_pd(one,phase),extent,scale)));
        }
        const auto wave=_mm_add_ps(raw,_mm_mul_ps(_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_set1_pd(8.),step)),corr));
        const auto m=_mm_mul_ps(wave,_mm_mul_ps(level4,_mm_loadu_ps(weights+i)));
        const auto s=_mm_mul_ps(_mm_mul_ps(m,width4),_mm_loadu_ps(stereo+i));
        float a[4],b[4];_mm_storeu_ps(a,m);_mm_storeu_ps(b,s);
        for(int k=0;k<4;++k){mid+=a[k];if(width>0.f)side+=b[k];}
    }
}

EDGE_AVX2 void renderDisjointPulse16Avx2(const StepTable& t,double* phases,const double* rates,
                     const float* weights,const float* stereo,double pitch,double duty,
                     float level,float width,float& mid,float& side) noexcept {
    const auto one=_mm256_set1_pd(1.);
    const auto pitch4=_mm256_set1_pd(pitch),duty4=_mm256_set1_pd(duty);
    const auto scale=_mm256_set1_pd(StepTable::resolution),limit=_mm256_set1_pd(t.points);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        const auto next=_mm256_add_pd(_mm256_loadu_pd(phases+i),step);
        const auto phase=_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);
        const auto high=_mm256_cmp_pd(phase,duty4,_CMP_LT_OQ);
        const int mask=_mm256_movemask_pd(high);
        const auto raw=_mm_set_ps(mask&8?1.f:-1.f,mask&4?1.f:-1.f,mask&2?1.f:-1.f,mask&1?1.f:-1.f);
        const auto fromRise=_mm256_blendv_pd(_mm256_sub_pd(one,phase),phase,high);
        const auto fromFall=_mm256_andnot_pd(_mm256_set1_pd(-0.),_mm256_sub_pd(phase,duty4));
        const auto near=_mm256_min_pd(fromRise,fromFall);
        const auto inv=_mm256_div_pd(scale,step);
        const auto wave=_mm_add_ps(raw,_mm_mul_ps(_mm_add_ps(raw,raw),lookup(t,near,inv,limit)));
        const auto m=_mm_mul_ps(wave,_mm_mul_ps(_mm_set1_ps(level),_mm_loadu_ps(weights+i)));
        const auto s=_mm_mul_ps(_mm_mul_ps(m,_mm_set1_ps(width)),_mm_loadu_ps(stereo+i));
        float a[4],b[4];_mm_storeu_ps(a,m);_mm_storeu_ps(b,s);
        for(int j=0;j<4;++j){mid+=a[j];if(width>0.f)side+=b[j];}
    }
}
// Caller proves normalized phases, positive steps and a conservative maximum
// edge extent. Share the reciprocal pitch across the 16 taps; inverse ratios
// were computed once for the entire oscillator bank, not per note/sample.
// Mode 0: nearest saw; 1: adjacent pulse (overlap allowed); 2: disjoint pulse;
// 3: saw with both same-period edges. All other pitches retain old renderer.
template<int Mode,bool Adjacent=false>
EDGE_AVX2 void renderPrepared(const StepTable& t,double* phases,const double* rates,
    const double* inverseRates,const float* weights,const float* stereo,double pitch,
    double duty,float level,float width,float& mid,float& side) noexcept{
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
    const auto pitch4=_mm256_set1_pd(pitch),duty4=_mm256_set1_pd(duty);
    const auto inversePitch=_mm256_set1_pd(double(StepTable::resolution)/pitch);
    const auto limit=_mm256_set1_pd(t.points);
    const auto level4=_mm_set1_ps(level),width4=_mm_set1_ps(width);
    const auto two=_mm_set1_ps(2.f);
    for(int i=0;i<16;i+=4){
        const auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        const auto next=_mm256_add_pd(_mm256_loadu_pd(phases+i),step);
        const auto phase=_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);
        const auto inv=_mm256_mul_pd(inversePitch,_mm256_loadu_pd(inverseRates+i));
        __m128 wave;
        if constexpr(Mode==1||Mode==2){
            const auto high=_mm256_cmp_pd(phase,duty4,_CMP_LT_OQ);
            const auto raw=_mm256_cvtpd_ps(_mm256_blendv_pd(_mm256_set1_pd(-1.),one,high));
            const auto sign=_mm_add_ps(raw,raw);
            const auto rise=_mm256_blendv_pd(_mm256_sub_pd(one,phase),phase,high);
            const auto fall=_mm256_andnot_pd(_mm256_set1_pd(-0.),_mm256_sub_pd(phase,duty4));
            if constexpr(Mode==2){
                wave=_mm_add_ps(raw,_mm_mul_ps(sign,lookup<Adjacent>(t,_mm256_min_pd(rise,fall),inv,limit)));
            }else{
                // Keep rise then fall accumulation; both supports may be
                // active. No discarded correction or approximation.
                wave=_mm_add_ps(_mm_add_ps(raw,_mm_mul_ps(sign,lookup<Adjacent>(t,rise,inv,limit))),
                    _mm_mul_ps(sign,lookup<Adjacent>(t,fall,inv,limit)));
            }
        }else{
            wave=_mm_sub_ps(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(phase,phase),one)),
                edge<Adjacent>(t,phase,inv,limit,Mode==0,false));
        }
        const auto m=_mm_mul_ps(wave,_mm_mul_ps(level4,_mm_loadu_ps(weights+i)));
        const auto s=_mm_mul_ps(_mm_mul_ps(m,width4),_mm_loadu_ps(stereo+i));
        float a[4],b[4];_mm_storeu_ps(a,m);_mm_storeu_ps(b,s);
        for(int j=0;j<4;++j){mid+=a[j];if(width>0.f)side+=b[j];}
    }
}
EDGE_AVX2 void renderPreparedStack16Avx2(const StepTable& t,double* phases,const double* rates,
    const double* inverseRates,const float* weights,const float* stereo,double pitch,double duty,
    float level,float width,int mode,float& mid,float& side) noexcept{
    if(mode==0)renderPrepared<0>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else if(mode==1)renderPrepared<1>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else if(mode==2)renderPrepared<2>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else renderPrepared<3>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
}
EDGE_AVX2 void renderAdjacentPreparedStack16Avx2(const StepTable& t,double* phases,const double* rates,
    const double* inverseRates,const float* weights,const float* stereo,double pitch,double duty,
    float level,float width,int mode,float& mid,float& side) noexcept{
    if(mode==0)renderPrepared<0,true>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else if(mode==1)renderPrepared<1,true>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else if(mode==2)renderPrepared<2,true>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
    else renderPrepared<3,true>(t,phases,rates,inverseRates,weights,stereo,pitch,duty,level,width,mid,side);
}
EDGE_AVX2 void renderStackAvx2(const StepTable& t,double* phases,const double* rates,const float* weights,
                     const float* stereo,double pitch,double duty,float level,float width,
                     bool pulse,float& mid,float& side) noexcept{
    if(pulse)render<true>(t,phases,rates,weights,stereo,pitch,duty,level,width,mid,side);
    else render<false>(t,phases,rates,weights,stereo,pitch,duty,level,width,mid,side);
}
}
#endif

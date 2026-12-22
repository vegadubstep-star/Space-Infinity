#include "UnisonPulseAvx2.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cmath>
namespace infinity {
namespace {
float correction(double phase,double step) noexcept {
    const float t=float(phase-std::floor(phase));
    const float dt=std::clamp(float(std::abs(step)),.0000001f,.49f);
    if(t<dt){const float x=t/dt;return x+x-x*x-1.f;}
    if(t>1.f-dt){const float x=(t-1.f)/dt;return x*x+x+x+1.f;}
    return 0.f;
}
inline __m128 blep4(__m128 position,__m128 w) noexcept {
    const auto one=_mm_set1_ps(1.f);
    const auto rising=_mm_cmplt_ps(position,w),falling=_mm_cmpgt_ps(position,_mm_sub_ps(one,w));
    if(!_mm_movemask_ps(_mm_or_ps(rising,falling)))return _mm_setzero_ps();
    const auto x=_mm_div_ps(_mm_sub_ps(position,_mm_and_ps(falling,one)),w);
    const auto square=_mm_mul_ps(x,x);
    const auto start=_mm_sub_ps(_mm_sub_ps(_mm_add_ps(x,x),square),one);
    const auto end=_mm_add_ps(_mm_add_ps(_mm_add_ps(square,x),x),one);
    return _mm_or_ps(_mm_and_ps(rising,start),_mm_and_ps(falling,end));
}
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderPulseAvx2(double& phase,double* extras,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double pitch,double offset,
                   float edge,float level,float width,bool clean,float& raw,float& rawSide) noexcept {
    const auto scalarTap=[&](int i,double& position){
        const double step=pitch*rates[i]*(offset==0.0?1.0:1+offset*spread[i]);
        position+=step;
        if(position<0||position>=1)position-=std::floor(position);
        const float pulse=position<.48?1.f:-1.f;
        const float sample=edge<=0.f?pulse:pulse+edge*(correction(position,step)-correction(position-.48,step));
        const float gain=level*weights[i];
        if(gain==0||(clean&&std::abs(step)>=.5))return;
        raw+=sample*gain;
        if(width>0)rawSide+=sample*gain*width*stereo[i];
    };
    // Main processor uses SSE2 for small stacks; this guard also makes the
    // standalone kernel safe for all counts.
    if(total<4){
        if(total>0)scalarTap(0,phase);
        for(int i=1;i<total;++i)scalarTap(i,extras[i-1]);
        return;
    }
    const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),lo=_mm256_set1_pd(-1.),hi=_mm256_set1_pd(2.);
    const auto pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(offset);
    const auto gain4=_mm_set1_ps(level),width4=_mm_set1_ps(width),edge4=_mm_set1_ps(edge);
    const auto minWidth=_mm_set1_ps(.0000001f),maxWidth=_mm_set1_ps(.49f);
    const auto sign=_mm256_set1_pd(-0.0);
    for(int jBase=0;jBase<total;jBase+=4) {
        const int i=jBase;
        const int remaining=total-i;
        if(remaining<4){for(int j=0;j<remaining;++j)scalarTap(i+j,extras[i+j-1]);break;}
        // Central phase is separate; only the first group needs a small stack copy.
        double first[4];
        double* positions=i==0?first:extras+i-1;
        if(i==0){first[0]=phase;first[1]=extras[0];first[2]=extras[1];first[3]=extras[2];positions=first;}
        const auto detach=_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i)));
        const auto step=_mm256_mul_pd(_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i)),detach);
        const auto next=_mm256_add_pd(_mm256_loadu_pd(positions),step);
        if(_mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(next,lo,_CMP_GE_OQ),_mm256_cmp_pd(next,hi,_CMP_LT_OQ)))!=15){
            for(int j=0;j<4;++j)scalarTap(i+j,positions[j]);
            if(i==0){phase=first[0];extras[0]=first[1];extras[1]=first[2];extras[2]=first[3];}
            continue;
        }
        const auto wrapped=_mm256_add_pd(_mm256_sub_pd(next,_mm256_and_pd(_mm256_cmp_pd(next,one,_CMP_GE_OQ),one)),
                                       _mm256_and_pd(_mm256_cmp_pd(next,zero,_CMP_LT_OQ),one));
        _mm256_storeu_pd(positions,wrapped);
        const int mask=_mm256_movemask_pd(_mm256_cmp_pd(wrapped,_mm256_set1_pd(.48),_CMP_LT_OQ));
        auto wave=_mm_setr_ps(mask&1?1.f:-1.f,mask&2?1.f:-1.f,mask&4?1.f:-1.f,mask&8?1.f:-1.f);
        const auto absStep=_mm256_andnot_pd(sign,step);
        if(edge>0.f){
            const auto shift=_mm256_sub_pd(wrapped,_mm256_set1_pd(.48));
            const auto second=_mm256_add_pd(shift,_mm256_and_pd(_mm256_cmp_pd(shift,zero,_CMP_LT_OQ),one));
            const auto w=_mm_max_ps(minWidth,_mm_min_ps(_mm256_cvtpd_ps(absStep),maxWidth));
            const auto delta=_mm_sub_ps(blep4(_mm256_cvtpd_ps(wrapped),w),blep4(_mm256_cvtpd_ps(second),w));
            wave=_mm_add_ps(wave,_mm_mul_ps(edge4,delta));
        }
        const auto gains=_mm_mul_ps(gain4,_mm_loadu_ps(weights+i));
        const auto mid=_mm_mul_ps(wave,gains);
        const auto side=_mm_mul_ps(_mm_mul_ps(mid,width4),_mm_loadu_ps(stereo+i));
        float m[4],r[4];_mm_storeu_ps(m,mid);_mm_storeu_ps(r,side);
        const int reject=(clean?_mm256_movemask_pd(_mm256_cmp_pd(absStep,_mm256_set1_pd(.5),_CMP_GE_OQ)):0)
                        |_mm_movemask_ps(_mm_cmpeq_ps(gains,_mm_setzero_ps()));
        for(int j=0;j<4;++j)if(!(reject&(1<<j))){
            raw+=m[j];if(width>0)rawSide+=r[j];
        }
        if(i==0){phase=first[0];extras[0]=first[1];extras[1]=first[2];extras[2]=first[3];}
    }
}
}
#endif

#include "UnisonSineAvx2.h"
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
void renderSineAvx2(double& phase,double* extras,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double pitch,double offset,
                   float level,float width,bool clean,float& raw,float& rawSide) noexcept {
    const auto scalarTap=[&](int i,double& position){
        const double step=pitch*rates[i]*(offset==0.0?1.0:1+offset*spread[i]);
        position+=step;
        if(position<0||position>=1)position-=std::floor(position);
        const float sample=std::sin(float(6.283185307179586476925286766559*position));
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
    const auto gain4=_mm_set1_ps(level),width4=_mm_set1_ps(width);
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
        // Keep the original conversion to float radians, then evaluate a
        // double-precision odd polynomial after exact quadrant reduction.
        constexpr double pi=3.1415926535897932384626433832795;
        const auto angle=_mm256_cvtps_pd(_mm256_cvtpd_ps(_mm256_mul_pd(wrapped,_mm256_set1_pd(2*pi))));
        const auto reflect=_mm256_sub_pd(_mm256_set1_pd(pi),angle);
        const auto last=_mm256_sub_pd(angle,_mm256_set1_pd(2*pi));
        auto x=_mm256_blendv_pd(angle,reflect,_mm256_cmp_pd(angle,_mm256_set1_pd(.5*pi),_CMP_GT_OQ));
        x=_mm256_blendv_pd(x,last,_mm256_cmp_pd(angle,_mm256_set1_pd(1.5*pi),_CMP_GT_OQ));
        const auto z=_mm256_mul_pd(x,x);
        auto polynomial=_mm256_set1_pd(1./355687428096000.);
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./1307674368000.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./6227020800.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./39916800.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./362880.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./5040.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(1./120.),_mm256_mul_pd(z,polynomial));
        polynomial=_mm256_add_pd(_mm256_set1_pd(-1./6.),_mm256_mul_pd(z,polynomial));
        const auto wave=_mm256_cvtpd_ps(_mm256_mul_pd(x,_mm256_add_pd(one,_mm256_mul_pd(z,polynomial))));
        const auto absStep=_mm256_andnot_pd(sign,step);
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

// Original research; quartic step residual from integrated cubic B-spline.
// The source shape is continuous, compact support 2 lower-rate samples.
// The FIR correction matches the legacy 4x triangular smoothing only in
// the declared common band, never claims exact PCM. All 16 tap phases stay.
#pragma once
#include <immintrin.h>
namespace padisland {
inline __m256 concat(__m128 a,__m128 b){return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
inline __m256 edgeMagnitude(__m256 distance,__m256 step) noexcept {
    const auto one=_mm256_set1_ps(1.f),two=_mm256_set1_ps(2.f);
    const auto support=_mm256_add_ps(step,step);
    const auto active=_mm256_cmp_ps(distance,support,_CMP_LT_OQ);
    if(!_mm256_movemask_ps(active))return _mm256_setzero_ps();
    const auto x=_mm256_min_ps(two,_mm256_div_ps(distance,step));
    const auto xx=_mm256_mul_ps(x,x),xxx=_mm256_mul_ps(xx,x),xxxx=_mm256_mul_ps(xx,xx);
    // Integral over the normalized cardinal cubic spline. At zero the
    // discontinuity is reduced to its midpoint; continuous through x=1,2.
    const auto inner=_mm256_sub_ps(_mm256_add_ps(_mm256_sub_ps(one,_mm256_mul_ps(x,_mm256_set1_ps(4.f/3))),_mm256_mul_ps(xxx,_mm256_set1_ps(2.f/3))),_mm256_mul_ps(xxxx,_mm256_set1_ps(.25f)));
    const auto u=_mm256_sub_ps(two,x),uu=_mm256_mul_ps(u,u);
    const auto outer=_mm256_mul_ps(_mm256_mul_ps(uu,uu),_mm256_set1_ps(1.f/12));
    return _mm256_and_ps(active,_mm256_blendv_ps(outer,inner,_mm256_cmp_ps(x,one,_CMP_LT_OQ)));
}
template<bool Pulse>
inline void render16(double* p,const double* ratios,const float* weights,const float* stereo,
                     double pitch,float level,float width,float& mid,float& side) noexcept {
    // REQUIRED: positive step, all phases normalized, 2*maximum step <
    // min(duty,1-duty)/2 for pulse or .5 for saw, no periodic overlap.
    const auto one=_mm256_set1_pd(1.),duty=_mm256_set1_pd(.48),pitch4=_mm256_set1_pd(pitch);
    const auto oneF=_mm256_set1_ps(1.f),dutyF=_mm256_set1_ps(.48f),minusF=_mm256_set1_ps(-1.f),half=_mm256_set1_ps(.5f);
    const auto gain=_mm256_set1_ps(level),width8=_mm256_set1_ps(width);
    const auto signMask=_mm256_set1_ps(-0.f);
    for(int i=0;i<16;i+=8){
        const auto da=_mm256_mul_pd(pitch4,_mm256_loadu_pd(ratios+i)),db=_mm256_mul_pd(pitch4,_mm256_loadu_pd(ratios+i+4));
        auto a=_mm256_add_pd(_mm256_load_pd(p+i),da),b=_mm256_add_pd(_mm256_load_pd(p+i+4),db);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(p+i,a);_mm256_store_pd(p+i+4,b);
        const auto f=concat(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
        const auto step=concat(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db));
        const auto opposing=_mm256_sub_ps(oneF,f);
        __m256 v;
        if constexpr(Pulse){
            const auto high=_mm256_cmp_ps(f,dutyF,_CMP_LT_OQ);
            const auto dist=_mm256_min_ps(_mm256_blendv_ps(opposing,f,high),_mm256_andnot_ps(signMask,_mm256_sub_ps(f,dutyF)));
            const auto raw=_mm256_blendv_ps(minusF,oneF,high);
            v=_mm256_mul_ps(raw,_mm256_sub_ps(oneF,edgeMagnitude(dist,step)));
        }else{
            const auto near=_mm256_min_ps(f,opposing);
            const auto correction=edgeMagnitude(near,step);
            v=concat(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
            v=_mm256_add_ps(v,_mm256_blendv_ps(_mm256_sub_ps(_mm256_setzero_ps(),correction),correction,_mm256_cmp_ps(f,half,_CMP_LT_OQ)));
        }
        const auto m=_mm256_mul_ps(v,_mm256_mul_ps(gain,_mm256_loadu_ps(weights+i)));
        const auto s=_mm256_mul_ps(_mm256_mul_ps(m,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float mm[8],ss[8];_mm256_store_ps(mm,m);_mm256_store_ps(ss,s);
        for(int k=0;k<8;++k){mid+=mm[k];side+=ss[k];}
    }
}
}

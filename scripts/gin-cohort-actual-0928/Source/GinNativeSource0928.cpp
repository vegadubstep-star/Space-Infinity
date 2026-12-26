#include "GinNativeSource0928.h"
#include <immintrin.h>
namespace infinity::gin0928 {
void eight(const Prepared& p,double* phase,float& mid,float& side)noexcept{
    const auto one=_mm256_set1_pd(1.);
    const auto zero=_mm256_setzero_pd();
    auto a=_mm256_loadu_pd(phase),b=_mm256_loadu_pd(phase+4);
    const auto da=_mm256_loadu_pd(p.delta.data()),db=_mm256_loadu_pd(p.delta.data()+4);
    // Negative, reverse or unsupported Nyquist increments take the exact
    // scalar route. The ordinary forward path cannot wrap more than once.
    auto okay=[&](auto v){return _mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(v,zero,_CMP_GE_OQ),_mm256_cmp_pd(v,_mm256_set1_pd(.5),_CMP_LT_OQ)))==15;};
    if(!okay(da)||!okay(db)){scalar(p,phase,8,mid,side);return;}
    auto pos=_mm256_castps128_ps256(_mm256_cvtpd_ps(a));pos=_mm256_insertf128_ps(pos,_mm256_cvtpd_ps(b),1);
    pos=_mm256_mul_ps(_mm256_min_ps(pos,_mm256_set1_ps(1.f-std::numeric_limits<float>::epsilon())),_mm256_set1_ps(tableSize));
    const auto i=_mm256_cvttps_epi32(pos);
    const auto f=_mm256_sub_ps(pos,_mm256_cvtepi32_ps(i)),w=_mm256_sub_ps(_mm256_set1_ps(1),f);
    const auto next=_mm256_add_epi32(i,_mm256_set1_epi32(1));
    auto read=[&](const Table& table){return _mm256_add_ps(_mm256_mul_ps(_mm256_i32gather_ps(table.data(),i,4),w),_mm256_mul_ps(_mm256_i32gather_ps(table.data(),next,4),f));};
    const auto x=read(*p.frame.a),y=read(*p.frame.b);
    const auto sample=_mm256_add_ps(x,_mm256_mul_ps(_mm256_sub_ps(y,x),_mm256_set1_ps(p.frame.fraction)));
    a=_mm256_add_pd(a,da);b=_mm256_add_pd(b,db);
    a=_mm256_sub_pd(a,_mm256_and_pd(one,_mm256_cmp_pd(a,one,_CMP_GE_OQ)));
    b=_mm256_sub_pd(b,_mm256_and_pd(one,_mm256_cmp_pd(b,one,_CMP_GE_OQ)));
    _mm256_storeu_pd(phase,a);_mm256_storeu_pd(phase+4,b);
    alignas(32) float l[8],r[8];
    _mm256_store_ps(l,_mm256_mul_ps(sample,_mm256_loadu_ps(p.left.data())));
    _mm256_store_ps(r,_mm256_mul_ps(sample,_mm256_loadu_ps(p.right.data())));
    float sumL=0,sumR=0;
    for(int t=0;t<8;++t){sumL+=l[t];sumR+=r[t];}
    mid+=.5f*(sumL+sumR);side+=.5f*(sumL-sumR);
}
}

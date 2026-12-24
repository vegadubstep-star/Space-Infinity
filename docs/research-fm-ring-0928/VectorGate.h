#pragma once
#include "Ring.h"
namespace pmring {
template<typename Emit>
inline void vectorGate(const double* carrier,const double* steps,int factor,int64_t n,const double* mod,const double* der,Events&ev,Emit&&emit){
    const auto zero=_mm256_setzero_pd(),vfac=_mm256_set1_pd(1./double(factor));
    for(int sub=0;sub<factor;++sub){
        const auto mk=_mm256_set1_pd(mod[sub]),mn=_mm256_set1_pd(mod[sub+1]);
        const auto dk=_mm256_set1_pd(der[sub]),dn=_mm256_set1_pd(der[sub+1]);
        const auto vk=_mm256_set1_pd(double(sub)),vn=_mm256_set1_pd(double(sub+1));
        for(int i=0;i<16;i+=4){
            const auto q=_mm256_loadu_pd(carrier+i),step=_mm256_loadu_pd(steps+i);
            // factor is 1,2,4,8; exact binary scaling on the declared normal positive increments.
            // Original scalar q + step*k/factor + mod[k] operation order.
            const auto a=_mm256_add_pd(_mm256_add_pd(q,_mm256_mul_pd(_mm256_mul_pd(step,vk),vfac)),mk);
            const auto b=_mm256_add_pd(_mm256_add_pd(q,_mm256_mul_pd(_mm256_mul_pd(step,vn),vfac)),mn);
            const auto sd=_mm256_mul_pd(step,vfac),d0=_mm256_add_pd(sd,dk),d1=_mm256_add_pd(sd,dn);
            const auto delta=_mm256_sub_pd(b,a);
            const auto mid=_mm256_sub_pd(_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(3.),delta),d0),d1);
            const auto pos=_mm256_and_pd(_mm256_and_pd(_mm256_cmp_pd(d0,zero,_CMP_GE_OQ),_mm256_cmp_pd(mid,zero,_CMP_GE_OQ)),_mm256_cmp_pd(d1,zero,_CMP_GE_OQ));
            const auto neg=_mm256_and_pd(_mm256_and_pd(_mm256_cmp_pd(d0,zero,_CMP_LE_OQ),_mm256_cmp_pd(mid,zero,_CMP_LE_OQ)),_mm256_cmp_pd(d1,zero,_CMP_LE_OQ));
            const auto same=_mm256_cmp_pd(_mm256_floor_pd(a),_mm256_floor_pd(b),_CMP_EQ_OQ);
            const int mask=15^_mm256_movemask_pd(_mm256_and_pd(_mm256_or_pd(pos,neg),same));
            if(!mask)continue;
            alignas(32) double A[4],B[4],C[4],D[4];_mm256_store_pd(A,a);_mm256_store_pd(B,b);_mm256_store_pd(C,d0);_mm256_store_pd(D,d1);
            for(int k=0;k<4;++k)if(mask&(1<<k))crossings(A[k],B[k],C[k],D[k],sub,factor,n,ev,[&](int64_t start,double frac,int sign){emit(i+k,start,frac,sign);});
        }
    }
}
}

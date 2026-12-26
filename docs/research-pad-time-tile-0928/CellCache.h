#pragma once
#include "TimeTile.h"
namespace cellcache {
struct Pair {
    __m256 first{},delta{};
    __m256i last=_mm256_set1_epi32(-1);
    void reset(){last=_mm256_set1_epi32(-1);}
    __m256 value(const float* base,__m256i idx,__m256 frac){
        auto changed=_mm256_xor_si256(_mm256_cmpeq_epi32(idx,last),_mm256_set1_epi32(-1));
        if(_mm256_movemask_epi8(changed)){
            auto mask=_mm256_castsi256_ps(changed);
            auto a=_mm256_mask_i32gather_ps(first,base,idx,mask,4);
            auto bidx=_mm256_or_si256(_mm256_andnot_si256(_mm256_set1_epi32(511),idx),_mm256_and_si256(_mm256_add_epi32(idx,_mm256_set1_epi32(1)),_mm256_set1_epi32(511)));
            auto b=_mm256_mask_i32gather_ps(timetile::add(first,delta),base,bidx,mask,4);
            // Only recompute changed slopes; old first+delta is not necessarily old second.
            delta=_mm256_blendv_ps(delta,timetile::sub(b,a),mask);
            first=a;last=idx;
        }
        return timetile::add(first,timetile::mul(frac,delta));
    }
};
struct Group {Pair p[4];};
struct Cache {
    const float* a=nullptr,*b=nullptr;
    Group g[2];
    void ensure(const infinity::BuiltinFrameRead& f){
        if(a==f.first&&b==f.second)return;
        a=f.first;b=f.second;
        for(auto& x:g)for(auto& p:x.p)p.reset();
    }
};
__attribute__((noinline)) inline void render(Cache& c,double* phase,const double* ratio,const double* logs,const float* weights,const float* stereo,double pitch,double base,const infinity::BuiltinFrameRead& frame,float gain,float width,float& m,float& s){
    using namespace timetile;
    c.ensure(frame);
    auto one=_mm256_set1_pd(1.),size=_mm256_set1_pd(512.),dPitch=_mm256_set1_pd(pitch),dBase=_mm256_set1_pd(base);
    auto mask=_mm256_set1_epi32(511),oi=_mm256_set1_epi32(1);
    for(int j=0;j<16;j+=8){
        auto a=_mm256_add_pd(_mm256_load_pd(phase+j),_mm256_mul_pd(_mm256_loadu_pd(ratio+j),dPitch));
        auto b=_mm256_add_pd(_mm256_load_pd(phase+j+4),_mm256_mul_pd(_mm256_loadu_pd(ratio+j+4),dPitch));
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(phase+j,a);_mm256_store_pd(phase+j+4,b);
        auto xa=_mm256_mul_pd(a,size),xb=_mm256_mul_pd(b,size);
        auto ia=_mm256_cvttpd_epi32(xa),ib=_mm256_cvttpd_epi32(xb);
        auto x=_mm256_and_si256(ci(ia,ib),mask);
        auto frac=cf(_mm256_cvtpd_ps(_mm256_sub_pd(xa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(xb,_mm256_cvtepi32_pd(ib))));
        auto l=_mm256_max_ps(set(0),_mm256_min_ps(set(8),cf(_mm256_cvtpd_ps(_mm256_add_pd(dBase,_mm256_loadu_pd(logs+j))),_mm256_cvtpd_ps(_mm256_add_pd(dBase,_mm256_loadu_pd(logs+j+4))))));
        auto u=_mm256_cvttps_epi32(l),v=_mm256_min_epi32(_mm256_set1_epi32(8),_mm256_add_epi32(u,oi));
        auto f=sub(l,_mm256_cvtepi32_ps(u)),n=_mm256_cmp_ps(f,set(0),_CMP_EQ_OQ);
        auto lo=_mm256_add_epi32(_mm256_slli_epi32(u,9),x),hi=_mm256_add_epi32(_mm256_slli_epi32(v,9),x);
        auto& g=c.g[j/8];
        auto read=[&](const float* ptr,int p){
            auto q=g.p[p].value(ptr,lo,frac);
            if(_mm256_movemask_ps(n)!=255){auto r=g.p[p+1].value(ptr,hi,frac);q=_mm256_blendv_ps(add(q,mul(f,sub(r,q))),q,n);}return q;
        };
        auto y=read(frame.first,0);
        if(frame.frameMix!=0){auto z=read(frame.second,2);y=add(y,mul(set(frame.frameMix),sub(z,y)));}
        auto mid=mul(y,mul(set(gain),_mm256_loadu_ps(weights+j)));
        auto side=mul(mul(mid,set(width)),_mm256_loadu_ps(stereo+j));
        alignas(32) float mm[8],ss[8];_mm256_store_ps(mm,mid);_mm256_store_ps(ss,side);
        for(int k=0;k<8;k++){m+=mm[k];s+=ss[k];}
    }
}
}

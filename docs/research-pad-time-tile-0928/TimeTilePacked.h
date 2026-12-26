#pragma once
#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <array>
#include "BuiltinFrameRead.h"
// Original 4x source values, time-major SIMD. The caller must prove that the
// chronological control packets and frame pair are available; no future
// prediction, no latency, no skipped samples, no phase reassociation.
namespace timetile {
struct Tile {
    alignas(32) double ratio[16][8],log[16][8];
    alignas(32) float scan[8],gain[8],width[8],edge[8];
};
struct Stereo { alignas(32) float mid[8]{},side[8]{}; };
inline __m256 cf(__m128 a,__m128 b){return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
inline __m256i ci(__m128i a,__m128i b){return _mm256_inserti128_si256(_mm256_castsi128_si256(a),b,1);}
inline __m256 set(float a){return _mm256_set1_ps(a);}
inline __m256 add(__m256 a,__m256 b){return _mm256_add_ps(a,b);}
inline __m256 sub(__m256 a,__m256 b){return _mm256_sub_ps(a,b);}
inline __m256 mul(__m256 a,__m256 b){return _mm256_mul_ps(a,b);}
inline __m256 read(const float* t,__m256i xi,__m256i yi,__m256 f){
    // Most low-register 4x phase tiles occupy only a few contiguous cells.
    // Prove all x/y lanes lie within a safe 8-float load of the SAME frame.
    const int first=_mm256_extract_epi32(xi,0);
    if(first<=9*512-8){
        const auto base=_mm256_set1_epi32(first),idx=_mm256_sub_epi32(xi,base),jdx=_mm256_sub_epi32(yi,base);
        const auto valid=_mm256_cmpeq_epi32(_mm256_and_si256(_mm256_or_si256(idx,jdx),_mm256_set1_epi32(~7)),_mm256_setzero_si256());
        if(_mm256_movemask_epi8(valid)==-1){
            const auto block=_mm256_loadu_ps(t+first);
            const auto x=_mm256_permutevar8x32_ps(block,idx),y=_mm256_permutevar8x32_ps(block,jdx);
            return add(x,mul(f,sub(y,x)));
        }
    }
    auto x=_mm256_i32gather_ps(t,xi,4),y=_mm256_i32gather_ps(t,yi,4);
    return add(x,mul(f,sub(y,x)));
}
inline __m256 blep(__m256 p,__m256 w){
    auto one=set(1),rise=_mm256_cmp_ps(p,w,_CMP_LT_OQ),fall=_mm256_cmp_ps(p,sub(one,w),_CMP_GT_OQ);
    if(!_mm256_movemask_ps(_mm256_or_ps(rise,fall)))return _mm256_setzero_ps();
    auto x=_mm256_div_ps(sub(p,_mm256_and_ps(fall,one)),w),sq=mul(x,x);
    return _mm256_or_ps(_mm256_and_ps(rise,sub(sub(add(x,x),sq),one)),_mm256_and_ps(fall,add(add(add(sq,x),x),one)));
}
template<int Wave> __attribute__((noinline)) void render(double* phase,const Tile& ctl,double pitch,double lod,const float* weights,const float* stereo,const infinity::BuiltinFrameRead& frame,Stereo& io){
    auto m=_mm256_load_ps(io.mid),s=_mm256_load_ps(io.side);
    auto gain=_mm256_load_ps(ctl.gain),width=_mm256_load_ps(ctl.width),fm=_mm256_load_ps(ctl.scan),edge=_mm256_load_ps(ctl.edge);
    const auto mask=_mm256_set1_epi32(511),oi=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    const auto dPitch=_mm256_set1_pd(pitch),dBase=_mm256_set1_pd(lod),dSize=_mm256_set1_pd(512.),one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd(),half=_mm256_set1_pd(.48);
    for(int j=0;j<16;++j){
        // Every recurrence and boundary subtraction is performed in original
        // chronological double order. No closed-form phase calculation.
        auto da=_mm256_mul_pd(_mm256_load_pd(ctl.ratio[j]),dPitch),db=_mm256_mul_pd(_mm256_load_pd(ctl.ratio[j]+4),dPitch);
        alignas(32) double step[8],pos[8];_mm256_store_pd(step,da);_mm256_store_pd(step+4,db);
        double p=phase[j];for(int l=0;l<8;++l){p+=step[l];if(p>=1.)p-=1.;pos[l]=p;}phase[j]=p;
        auto pa=_mm256_load_pd(pos),pb=_mm256_load_pd(pos+4);
        __m256 value;
        if constexpr(Wave==0||Wave==1){
            auto w=_mm256_max_ps(set(.0000001f),_mm256_min_ps(cf(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),set(.49f)));
            auto posF=cf(_mm256_cvtpd_ps(pa),_mm256_cvtpd_ps(pb));
            if constexpr(Wave==0){
                value=cf(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(pa,pa),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(pb,pb),one)));
                value=sub(value,mul(edge,blep(posF,w)));
            }else{
                auto minusOne=_mm256_set1_pd(-1.);
                value=cf(_mm256_cvtpd_ps(_mm256_blendv_pd(minusOne,one,_mm256_cmp_pd(pa,half,_CMP_LT_OQ))),_mm256_cvtpd_ps(_mm256_blendv_pd(minusOne,one,_mm256_cmp_pd(pb,half,_CMP_LT_OQ))));
                auto sa=_mm256_sub_pd(pa,half),sb=_mm256_sub_pd(pb,half);
                sa=_mm256_add_pd(sa,_mm256_and_pd(_mm256_cmp_pd(sa,zero,_CMP_LT_OQ),one));sb=_mm256_add_pd(sb,_mm256_and_pd(_mm256_cmp_pd(sb,zero,_CMP_LT_OQ),one));
                value=add(value,mul(edge,sub(blep(posF,w),blep(cf(_mm256_cvtpd_ps(sa),_mm256_cvtpd_ps(sb)),w))));
            }
        }else{
            auto xa=_mm256_mul_pd(pa,dSize),xb=_mm256_mul_pd(pb,dSize);
            auto ia=_mm256_cvttpd_epi32(xa),ib=_mm256_cvttpd_epi32(xb);
            auto x=_mm256_and_si256(ci(ia,ib),mask),y=_mm256_and_si256(_mm256_add_epi32(x,oi),mask);
            auto f=cf(_mm256_cvtpd_ps(_mm256_sub_pd(xa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(xb,_mm256_cvtepi32_pd(ib))));
            auto l=_mm256_max_ps(set(0),_mm256_min_ps(set(8),cf(_mm256_cvtpd_ps(_mm256_add_pd(dBase,_mm256_load_pd(ctl.log[j]))),_mm256_cvtpd_ps(_mm256_add_pd(dBase,_mm256_load_pd(ctl.log[j]+4))))));
            auto u=_mm256_cvttps_epi32(l),v=_mm256_min_epi32(maxMip,_mm256_add_epi32(u,oi));
            auto g=sub(l,_mm256_cvtepi32_ps(u)),noMix=_mm256_cmp_ps(g,set(0),_CMP_EQ_OQ);
            u=_mm256_slli_epi32(u,9);v=_mm256_slli_epi32(v,9);
            auto readMip=[&](const float* t){auto a=read(t,_mm256_add_epi32(u,x),_mm256_add_epi32(u,y),f);
                if(_mm256_movemask_ps(noMix)!=255){auto b=read(t,_mm256_add_epi32(v,x),_mm256_add_epi32(v,y),f);a=_mm256_blendv_ps(add(a,mul(g,sub(b,a))),a,noMix);}return a;};
            value=readMip(frame.first);auto noFrame=_mm256_cmp_ps(fm,set(0),_CMP_EQ_OQ);
            if(_mm256_movemask_ps(noFrame)!=255){auto b=readMip(frame.second);value=_mm256_blendv_ps(add(value,mul(fm,sub(b,value))),value,noFrame);}
        }
        auto mid=mul(value,mul(gain,set(weights[j])));
        auto side=mul(mul(mid,width),set(stereo[j]));
        m=add(m,mid);s=add(s,side); // sequential tap summation per output age
    }
    _mm256_store_ps(io.mid,m);_mm256_store_ps(io.side,s);
}
}

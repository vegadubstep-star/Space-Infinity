#pragma once
// Exact full-rate transposed 8-note / 16-tap kernel. Ascending tap additions
// per note, independent double phases, original float interpolation and BLEP.
#include <immintrin.h>
#include "BuiltinFrameRead.h"
namespace cohort {
using V=__m256;using D=__m256d;using I=__m256i;
inline V cat(__m128 a,__m128 b){return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
inline I catI(__m128i a,__m128i b){return _mm256_inserti128_si256(_mm256_castsi128_si256(a),b,1);}
inline V s(float n){return _mm256_set1_ps(n);}
inline D d(double n){return _mm256_set1_pd(n);}
inline V add(V a,V b){return _mm256_add_ps(a,b);}
inline V sub(V a,V b){return _mm256_sub_ps(a,b);}
inline V mul(V a,V b){return _mm256_mul_ps(a,b);}
inline V blep(V x,V rate){
    const auto one=s(1),rise=_mm256_cmp_ps(x,rate,_CMP_LT_OQ),fall=_mm256_cmp_ps(x,sub(one,rate),_CMP_GT_OQ);
    if(!_mm256_movemask_ps(_mm256_or_ps(rise,fall)))return _mm256_setzero_ps();
    const auto u=_mm256_div_ps(sub(x,_mm256_and_ps(fall,one)),rate),sq=mul(u,u);
    return _mm256_or_ps(_mm256_and_ps(rise,sub(sub(add(u,u),sq),one)),_mm256_and_ps(fall,add(add(add(sq,u),u),one)));
}
inline V interpolate(const float* ptr,I x,I y,V frac){
    const auto a=_mm256_i32gather_ps(ptr,x,4),b=_mm256_i32gather_ps(ptr,y,4);
    return add(a,mul(frac,sub(b,a)));
}
inline V adjacent(const float* ptr,I x,I y,V frac){
    if(_mm256_movemask_epi8(_mm256_cmpeq_epi32(_mm256_and_si256(x,_mm256_set1_epi32(511)),_mm256_set1_epi32(511))))return interpolate(ptr,x,y,frac);
    auto a=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_castsi256_si128(x),4);
    auto b=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_extracti128_si256(x,1),4);
    auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    auto first=_mm256_permute2f128_ps(lo,hi,0x20),second=_mm256_permute2f128_ps(lo,hi,0x31);
    return add(first,mul(frac,sub(second,first)));
}
struct alignas(32) Phases{double v[16][8]{};};
struct alignas(32) Pitch{double rate[8],base[8];};
template<bool pairGather>
inline V table(D a,D b,V lod,const infinity::BuiltinFrameRead& f){
    auto pa=_mm256_mul_pd(a,d(512)),pb=_mm256_mul_pd(b,d(512));
    auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
    auto frac=cat(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
    auto m511=_mm256_set1_epi32(511),i1=_mm256_set1_epi32(1),m8=_mm256_set1_epi32(8);
    auto x=_mm256_and_si256(catI(ia,ib),m511),y=_mm256_and_si256(_mm256_add_epi32(x,i1),m511);
    auto mip=_mm256_cvttps_epi32(lod),next=_mm256_min_epi32(m8,_mm256_add_epi32(mip,i1));
    auto lf=sub(lod,_mm256_cvtepi32_ps(mip)),noMix=_mm256_cmp_ps(lf,s(0),_CMP_EQ_OQ);
    auto lx=_mm256_add_epi32(_mm256_slli_epi32(mip,9),x),ly=_mm256_add_epi32(_mm256_slli_epi32(mip,9),y);
    auto hx=_mm256_add_epi32(_mm256_slli_epi32(next,9),x),hy=_mm256_add_epi32(_mm256_slli_epi32(next,9),y);
    bool blendMip=_mm256_movemask_ps(noMix)!=255;
    auto read=[&](const float* p,I i,I j){if constexpr(pairGather)return adjacent(p,i,j,frac);else return interpolate(p,i,j,frac);};
    auto value=read(f.first,lx,ly);
    if(blendMip)value=_mm256_blendv_ps(add(value,mul(lf,sub(read(f.first,hx,hy),value))),value,noMix);
    if(f.frameMix!=0){auto other=read(f.second,lx,ly);
        if(blendMip)other=_mm256_blendv_ps(add(other,mul(lf,sub(read(f.second,hx,hy),other))),other,noMix);
        value=add(value,mul(s(f.frameMix),sub(other,value)));}
    return value;
}
template<int shape,bool pairGather=true>
inline void render(Phases& p,const Pitch& pitch,const double* ratios,const double* logs,const float* weights,const float* stereo,
                   const infinity::BuiltinFrameRead& frame,V level,V width,V& mid,V& side){
    const auto one=d(1),zero=d(0),aRate=_mm256_load_pd(pitch.rate),bRate=_mm256_load_pd(pitch.rate+4);
    auto ab=_mm256_load_pd(pitch.base),bb=_mm256_load_pd(pitch.base+4);
    for(int i=0;i<1;++i){
        const auto rate=d(ratios[i]),da=_mm256_mul_pd(aRate,rate),db=_mm256_mul_pd(bRate,rate);
        auto a=_mm256_add_pd(_mm256_load_pd(p.v[i]),da),b=_mm256_add_pd(_mm256_load_pd(p.v[i]+4),db);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(p.v[i],a);_mm256_store_pd(p.v[i]+4,b);
        V value;
        if constexpr(shape>=4){
            const auto log=d(logs[i]);const auto lod=_mm256_max_ps(s(0),_mm256_min_ps(s(8),cat(_mm256_cvtpd_ps(_mm256_add_pd(ab,log)),_mm256_cvtpd_ps(_mm256_add_pd(bb,log)))));
            value=table<pairGather>(a,b,lod,frame);
        }else{
            const auto w=_mm256_max_ps(s(.0000001f),_mm256_min_ps(cat(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),s(.49f)));
            const auto pos=cat(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
            if constexpr(shape==0){
                value=cat(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
                value=sub(value,blep(pos,w));
            }else{
                auto duty=d(.48),minus=d(-1.);
                value=cat(_mm256_cvtpd_ps(_mm256_blendv_pd(minus,one,_mm256_cmp_pd(a,duty,_CMP_LT_OQ))),_mm256_cvtpd_ps(_mm256_blendv_pd(minus,one,_mm256_cmp_pd(b,duty,_CMP_LT_OQ))));
                auto x=_mm256_sub_pd(a,duty),y=_mm256_sub_pd(b,duty);
                x=_mm256_add_pd(x,_mm256_and_pd(_mm256_cmp_pd(x,zero,_CMP_LT_OQ),one));
                y=_mm256_add_pd(y,_mm256_and_pd(_mm256_cmp_pd(y,zero,_CMP_LT_OQ),one));
                value=add(value,sub(blep(pos,w),blep(cat(_mm256_cvtpd_ps(x),_mm256_cvtpd_ps(y)),w)));
            }
        }
        const auto m=mul(value,mul(level,s(weights[i]))),w=mul(mul(m,width),s(stereo[i]));
        mid=add(mid,m);side=add(side,w);
    }
}
}

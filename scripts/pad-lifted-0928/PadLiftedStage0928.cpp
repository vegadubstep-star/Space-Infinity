#include "PadLiftedStage0928.h"
#include <immintrin.h>
namespace padlift0928 {
using V=__m256;
inline V s(float a){return _mm256_set1_ps(a);}
inline V add(V a,V b){return _mm256_add_ps(a,b);}
inline V sub(V a,V b){return _mm256_sub_ps(a,b);}
inline V mul(V a,V b){return _mm256_mul_ps(a,b);}
inline V div(V a,V b){return _mm256_div_ps(a,b);}
inline V load(const float* a){return _mm256_loadu_ps(a);}
inline void store(float* p,V a){_mm256_storeu_ps(p,a);}
inline V tanh8(V x){alignas(32) float a[8];_mm256_store_ps(a,x);for(float& y:a)y=std::tanh(y);return _mm256_load_ps(a);}
inline V choose(V yes,V no,V flag){return _mm256_blendv_ps(no,yes,_mm256_cmp_ps(flag,s(0),_CMP_GT_OQ));}
inline __m128 pair(const float* p){return _mm_castsi128_ps(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p)));}
inline void storePair(float* p,__m128 x){_mm_storel_epi64(reinterpret_cast<__m128i*>(p),_mm_castps_si128(x));}
void signature(float* lr,int n,Scratch& b,float* dcState,const SignatureTape& t,const infinity::SignatureCoefficients& c,bool post) noexcept {
    const float scale=post?1.f/.14f:1.f,asym=post?.016f:.035f,odd=post?.040f:.095f,makeup=post?.012f:.028f;
    const auto* wet=post?t.wetPost.v:t.wetPre.v;
    int k=0;for(;k+8<=2*n;k+=8){
        auto x=mul(load(lr+k),s(scale)),q=_mm256_max_ps(s(-4),_mm256_min_ps(s(4),x)),sq=mul(q,q);
        store(b.delta+k,div(mul(sq,sub(s(asym),mul(s(odd),q))),add(s(1),mul(s(.45f),sq))));
    }
    for(;k<2*n;++k){float x=lr[k]*scale,q=std::clamp(x,-4.f,4.f),sq=q*q;b.delta[k]=sq*(asym-odd*q)/(1+.45f*sq);}
    auto z=pair(dcState);const auto coef=_mm_set1_ps(c.dc);
    for(k=0;k<2*n;k+=2){
        if(t.amount.v[k]>0.f){auto d=pair(b.delta+k);z=_mm_add_ps(z,_mm_mul_ps(coef,_mm_sub_ps(d,z)));if(!post){dcState[2]+=c.dc*(0.f-dcState[2]);dcState[3]+=c.dc*(0.f-dcState[3]);}}
        storePair(b.history+k,z);
    }
    storePair(dcState,z);
    for(k=0;k+8<=2*n;k+=8){
        auto dry=load(lr+k),x=mul(dry,s(scale)),delta=load(b.delta+k),z1=load(b.history+k);
        auto y=add(dry,mul(load(wet+k),add(sub(delta,z1),mul(s(makeup),x))));
        store(lr+k,choose(y,dry,load(t.amount.v+k)));
    }
    for(;k<2*n;++k)if(t.amount.v[k]>0.f){float x=lr[k]*scale,corr=(b.delta[k]-b.history[k])+makeup*x;lr[k]+=wet[k]*corr;}
}
void drive(float* lr,int n,const DriveTape& t) noexcept {
    int k=0;for(;k+8<=2*n;k+=8){
        auto x=load(lr+k),y=tanh8(mul(x,load(t.gain.v+k)));
        auto out=add(x,mul(load(t.wet.v+k),sub(mul(y,load(t.norm.v+k)),x)));
        store(lr+k,choose(out,x,load(t.enabled.v+k)));
    }
    for(;k<2*n;++k)if(t.enabled.v[k]>0.f)lr[k]+=t.wet.v[k]*(std::tanh(lr[k]*t.gain.v[k])*t.norm.v[k]-lr[k]);
}
void colour(float* lr,int n,Scratch& b,AnalogueColour& st,const ColourTape& t) noexcept {
    auto mem=pair(st.memory.data());
    for(int k=0;k<2*n;k+=2){
        auto x=pair(lr+k),fed=x;
        if(t.active.v[k]>0.f){auto memory=_mm_set1_ps(t.memory.v[k]),slew=_mm_set1_ps(t.slew.v[k]),dry=_mm_set1_ps(1-t.memory.v[k]);
            mem=_mm_add_ps(mem,_mm_mul_ps(slew,_mm_sub_ps(_mm_add_ps(x,_mm_mul_ps(memory,mem)),mem)));
            fed=_mm_mul_ps(_mm_add_ps(x,_mm_mul_ps(memory,mem)),dry);
        }
        storePair(b.fed+k,fed);
    }
    storePair(st.memory.data(),mem);
    int k=0;for(;k+8<=2*n;k+=8){
        auto fed=load(b.fed+k),angle=mul(add(fed,load(t.bias.v+k)),load(t.gain.v+k));
        auto sat=mul(sub(tanh8(angle),load(t.centre.v+k)),load(t.norm.v+k));
        auto wet=load(t.shapeWet.v+k);
        auto shaped=_mm256_blendv_ps(add(fed,mul(wet,sub(sat,fed))),sat,_mm256_cmp_ps(wet,s(1),_CMP_GE_OQ));
        auto both=mul(load(t.active.v+k),load(t.distort.v+k));store(lr+k,choose(shaped,fed,both));
    }
    for(;k<2*n;++k){auto fed=b.fed[k];float shaped=fed;if(t.active.v[k]>0.f&&t.distort.v[k]>0.f){
        auto sat=(std::tanh((fed+t.bias.v[k])*t.gain.v[k])-t.centre.v[k])*t.norm.v[k];
        shaped=t.shapeWet.v[k]>=1?sat:fed+t.shapeWet.v[k]*(sat-fed);}
        lr[k]=shaped;
    }
    auto prev=pair(st.input.data()),ac=pair(st.output.data());
    for(k=0;k<2*n;k+=2)if(t.active.v[k]>0.f){
        auto shaped=pair(lr+k);ac=_mm_add_ps(_mm_sub_ps(shaped,prev),_mm_mul_ps(_mm_set1_ps(t.dc.v[k]),ac));prev=shaped;
        storePair(lr+k,_mm_add_ps(shaped,_mm_mul_ps(_mm_set1_ps(t.wet.v[k]),_mm_sub_ps(ac,shaped))));
    }
    storePair(st.input.data(),prev);storePair(st.output.data(),ac);
}
}

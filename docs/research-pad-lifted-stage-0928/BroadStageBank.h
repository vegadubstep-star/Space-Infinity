#pragma once
#include "SignatureVoicing.h"
#include "AnalogueResponse.h"
#include "StereoCircuitKernels.h"
#include <immintrin.h>
#include <array>
#include <cmath>

namespace broadstage {
// Frame-local AoSoA for independent note histories. No state copy on the
// per-frame hot route. Note age/input eligibility is retained by the caller.
// This fixture uses complete eight-note cohorts, with scalar fallback needed
// for arbitrary production masks. The exact route uses original scalar
// libm tanh for each lane; the rational route is a separate approximation.
struct alignas(32) V {
    float v[24]{};
    __m256 load(int j)const{return _mm256_load_ps(v+j);}
    void store(int j,__m256 q){_mm256_store_ps(v+j,q);}
};
using M=__m256;
inline M s(float x){return _mm256_set1_ps(x);}
inline M a(M x,M y){return _mm256_add_ps(x,y);}
inline M d(M x,M y){return _mm256_sub_ps(x,y);}
inline M m(M x,M y){return _mm256_mul_ps(x,y);}
inline M div(M x,M y){return _mm256_div_ps(x,y);}
inline M tanh8(M x,bool rational){
    alignas(32) float v[8];_mm256_store_ps(v,x);
    if(!rational){for(auto& y:v)y=std::tanh(y);return _mm256_load_ps(v);}
    for(int i=0;i<8;i+=4){
        auto q=_mm256_cvtps_pd(_mm_load_ps(v+i));
        auto z=_mm256_mul_pd(q,q);
        const auto k=[](double x){return _mm256_set1_pd(x);};
        auto p=_mm256_add_pd(z,k(990));
        p=_mm256_add_pd(_mm256_mul_pd(p,z),k(135135));
        p=_mm256_add_pd(_mm256_mul_pd(p,z),k(4729725));
        p=_mm256_add_pd(_mm256_mul_pd(p,z),k(34459425));
        auto r=_mm256_add_pd(_mm256_mul_pd(z,k(45)),k(13860));
        r=_mm256_add_pd(_mm256_mul_pd(r,z),k(945945));
        r=_mm256_add_pd(_mm256_mul_pd(r,z),k(16216200));
        r=_mm256_add_pd(_mm256_mul_pd(r,z),k(34459425));
        auto t=_mm256_div_pd(_mm256_mul_pd(q,p),r);
        alignas(16) float f[4];_mm_store_ps(f,_mm256_cvtpd_ps(t));
        for(int k=0;k<4;++k)v[i+k]=std::abs(v[i+k])<=4.f?f[k]:std::tanh(v[i+k]);
    }
    return _mm256_load_ps(v);
}
struct alignas(32) Stage {
    V lo[2][2],body[2][2],air[2][2],preDc[2],postDc[2],bass[2],mem[2],input[2],output[2];
    V lower,upper,top,bodyGain,bassGain,airLoss;
    std::array<infinity::SignaturePitchProfile,24> profile;
    void prepare(const infinity::SignatureCoefficients& c,int j,double frequency){
        auto& p=profile[j];p.prepare(c,frequency);
        lower.v[j]=p.lower;upper.v[j]=p.upper;top.v[j]=p.air;bodyGain.v[j]=p.bodyGain;bassGain.v[j]=p.bassGain;airLoss.v[j]=p.airLoss;
    }
    M advance(V& state,int j,M x,M coeff){
        auto q=state.load(j);q=a(q,m(coeff,d(x,q)));state.store(j,q);return q;
    }
    M tone(int o,int ch,int j,M x,float sig,const infinity::SignatureCoefficients& c){
        if(sig<=0)return x;
        auto l=advance(lo[o][ch],j,x,ch?s(c.lower):lower.load(j)),
             b=advance(body[o][ch],j,x,upper.load(j)),
             h=advance(air[o][ch],j,x,top.load(j));
        auto tilt=a(m(bodyGain.load(j),d(b,l)),m(ch?s(-.475f):bassGain.load(j),l));
        tilt=d(tilt,m(airLoss.load(j),d(x,h)));
        return m(s(1-.06f*sig),a(x,m(s(sig),tilt)));
    }
    M signatureColour(int ch,int j,M dry,float sig,const infinity::SignatureCoefficients& c,bool post){
        if(sig<=0)return dry;
        auto x=m(dry,s(post?1.f/.14f:1.f));
        auto t=_mm256_max_ps(s(-4.f),_mm256_min_ps(s(4.f),x)),sq=m(t,t);
        auto delta=div(m(sq,d(s(post?.016f:.035f),m(s(post?.040f:.095f),t))),a(s(1),m(s(.45f),sq)));
        auto z=advance(post?postDc[ch]:preDc[ch],j,delta,s(c.dc));
        auto correction=a(d(delta,z),m(s(post?.012f:.028f),x));
        return a(dry,m(s(sig*(post?.14f:1.f)),correction));
    }
    M drive(M in,const infinity::MusicalDrive& q,bool rational){
        if(!q.amount)return in;
        return a(in,m(s(q.wet),d(m(tanh8(m(in,s(q.gain)),rational),s(q.normalisation)),in)));
    }
    M resonance(int ch,int j,M x,float sig,int mode,float res,float fc,const infinity::SignatureCoefficients& c){
        if(sig<=0)return x;
        if(mode!=0&&mode!=1&&mode!=4&&mode!=5){bass[ch].store(j,s(0));return x;}
        auto b=advance(bass[ch],j,x,s(c.bass));
        float wet=sig*(mode==5?.075f:.125f)*std::clamp(res/.95f,0.f,1.f)*std::clamp((fc-60.f)/180.f,0.f,1.f);
        return a(x,m(s(wet),b));
    }
    M colour(int ch,int j,M x,const AnalogueColourSettings& q,bool rational){
        if(!q.active)return x;
        auto z=mem[ch].load(j);
        z=a(z,m(s(q.memorySlew),d(a(x,m(s(q.memory),z)),z)));mem[ch].store(j,z);
        auto fed=m(a(x,m(s(q.memory),z)),s(1-q.memory)),shaped=fed;
        if(q.distort){
            auto angle=m(a(fed,s(q.bias)),s(q.gain));
            auto sat=m(d(tanh8(angle,rational),s(q.centre)),s(q.normalisation));
            shaped=q.shapeWet>=1?sat:a(fed,m(s(q.shapeWet),d(sat,fed)));
        }
        auto ac=a(d(shaped,input[ch].load(j)),m(s(q.dcCoefficient),output[ch].load(j)));
        input[ch].store(j,shaped);output[ch].store(j,ac);
        return a(shaped,m(s(q.wet),d(ac,shaped)));
    }
};
}

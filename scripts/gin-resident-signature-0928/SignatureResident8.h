#pragma once
#include "SignatureVoicing.h"
#include <immintrin.h>
#include <cmath>
#include <cstring>
#include <limits>
namespace infinity::resident_signature {
using V=__m256;
inline V S(float x){return _mm256_set1_ps(x);}
inline V A(V a,V b){return _mm256_add_ps(a,b);}
inline V D(V a,V b){return _mm256_sub_ps(a,b);}
inline V M(V a,V b){return _mm256_mul_ps(a,b);}
inline V Q(V a,V b){return _mm256_div_ps(a,b);}
inline V max(V a,V b){return _mm256_max_ps(a,b);}
inline V min(V a,V b){return _mm256_min_ps(a,b);}
inline V B(V a,V b,V mask){return _mm256_blendv_ps(a,b,mask);}
inline V NE(V a,V b){return _mm256_cmp_ps(a,b,_CMP_NEQ_UQ);}
inline V GT(V a,V b){return _mm256_cmp_ps(a,b,_CMP_GT_OQ);}
inline V AND(V a,V b){return _mm256_and_ps(a,b);}
inline V OR(V a,V b){return _mm256_or_ps(a,b);}
inline V Z(){return S(0);}
inline V clamp(V x,float l,float r){return max(S(l),min(S(r),x));}
template<class Getter> inline V gather(Getter get){alignas(32) float v[8];for(int n=0;n<8;++n)v[n]=get(n);return _mm256_load_ps(v);}
template<class Setter> inline void scatter(V x,Setter put){alignas(32) float v[8];_mm256_store_ps(v,x);for(int n=0;n<8;++n)put(n,v[n]);}
struct Tone8 {
    V low[4],body[4],air[4],lower,upper,airPole,bodyGain,bassGain,airLoss,previousFrequency,previousPole;
    void load(const SignatureVoice* voices,int osc){
        for(int k=0;k<4;++k){
            low[k]=gather([&](int n){return voices[n].tone[osc].low[k];});
            body[k]=gather([&](int n){return voices[n].tone[osc].body[k];});
            air[k]=gather([&](int n){return voices[n].tone[osc].air[k];});
        }
#define GET(x) x=gather([&](int n){return voices[n].tone[osc].profile.x;})
        GET(lower);GET(upper);airPole=gather([&](int n){return voices[n].tone[osc].profile.air;});GET(bodyGain);GET(bassGain);GET(airLoss);GET(previousFrequency);GET(previousPole);
#undef GET
    }
    void save(SignatureVoice* voices,int osc)const{
        for(int k=0;k<4;++k){
            scatter(low[k],[&](int n,float z){voices[n].tone[osc].low[k]=z;});
            scatter(body[k],[&](int n,float z){voices[n].tone[osc].body[k]=z;});
            scatter(air[k],[&](int n,float z){voices[n].tone[osc].air[k]=z;});
        }
#define PUT(x) scatter(x,[&](int n,float z){voices[n].tone[osc].profile.x=z;})
        PUT(lower);PUT(upper);scatter(airPole,[&](int n,float z){voices[n].tone[osc].profile.air=z;});
        PUT(bodyGain);PUT(bassGain);PUT(airLoss);PUT(previousFrequency);PUT(previousPole);
#undef PUT
    }
    void process(V& mid,V& side,V amount,V gained,V widths,int taps,const SignatureCoefficients& c,V candidate){
        V active=AND(GT(amount,Z()),gained);
        if(!_mm256_movemask_ps(active))return;
        V moving=AND(active,OR(NE(candidate,previousFrequency),NE(S(c.lower),previousPole)));
        if(_mm256_movemask_ps(moving)){
            // Processor calls use positive finite frequencies; preserve original
            // nonfinite fallback for completeness in the independent fixture.
            V finite=_mm256_cmp_ps(_mm256_andnot_ps(S(-0.f),candidate),S(std::numeric_limits<float>::max()),_CMP_LE_OQ);
            V hz=B(Z(),clamp(candidate,0,24000),finite);
            V lowMix=B(Z(),clamp(M(D(S(220),hz),S(1.f/165)),0,1),GT(hz,Z()));
            V highMix=clamp(M(D(hz,S(220)),S(1.f/660)),0,1);
            auto p=[&](float base,float l,float h){return A(A(S(base),M(lowMix,S(l-base))),M(highMix,S(h-base)));};
            lower=B(lower,p(c.lower,c.lowNote[0],c.highNote[0]),moving);
            upper=B(upper,p(c.upper,c.lowNote[1],c.highNote[1]),moving);
            airPole=B(airPole,p(c.air,c.lowNote[2],c.highNote[2]),moving);
            bodyGain=B(bodyGain,A(A(S(.17f),M(S(.13f),lowMix)),M(S(.14f),highMix)),moving);
            bassGain=B(bassGain,A(S(.025f),M(S(.035f),lowMix)),moving);
            airLoss=B(airLoss,A(S(.085f),M(S(.035f),highMix)),moving);
            previousFrequency=B(previousFrequency,hz,moving);
            previousPole=B(previousPole,S(c.lower),moving);
        }
        V wide=AND(active,GT(widths,Z()));
        V headroom=D(S(1),M(M(S(.06f),amount),S(std::clamp((taps-1)*(1.f/15),0.f,1.f))));
        auto step=[&](int ch,V x,V mask,V pole,V gain){
            low[ch]=B(low[ch],A(low[ch],M(pole,D(x,low[ch]))),mask);
            body[ch]=B(body[ch],A(body[ch],M(upper,D(x,body[ch]))),mask);
            air[ch]=B(air[ch],A(air[ch],M(airPole,D(x,air[ch]))),mask);
            V tilt=D(A(M(bodyGain,D(body[ch],low[ch])),M(gain,low[ch])),M(airLoss,D(x,air[ch])));
            return B(x,M(headroom,A(x,M(amount,tilt))),mask);
        };
        mid=step(0,mid,active,lower,bassGain);
        side=step(1,side,wide,S(c.lower),S(-.475f));
        V mono=_mm256_andnot_ps(wide,active);
        low[1]=B(low[1],Z(),mono);body[1]=B(body[1],Z(),mono);air[1]=B(air[1],Z(),mono);
        // Existing SSE width path also advances the two unused body/air
        // states with a zero input; retain these dormant state transitions.
        for(int k=2;k<4;++k){
            low[k]=B(low[k],A(low[k],M(Z(),D(Z(),low[k]))),wide);
            body[k]=B(body[k],A(body[k],M(upper,D(Z(),body[k]))),wide);
            air[k]=B(air[k],A(air[k],M(airPole,D(Z(),air[k]))),wide);
        }
    }
    void probe(V& mid,V& side,V amount,V gained,V widths,int taps,float bodyProbe,float midProbe){
        if(bodyProbe<=0)return;
        V active=AND(GT(amount,Z()),gained);
        V h=D(S(1),M(M(S(.06f),amount),S(std::clamp((taps-1)*(1.f/15),0.f,1.f))));
        side=B(side,A(side,M(M(M(h,amount),S(bodyProbe)),D(body[1],low[1]))),AND(active,GT(widths,Z())));
        if(midProbe>0)mid=B(mid,A(mid,M(M(M(h,amount),S(midProbe)),D(body[0],low[0]))),active);
    }
};
struct Pre8 {
    V dc[4];
    void load(const SignatureVoice* voices){for(int k=0;k<4;++k)dc[k]=gather([&](int n){return voices[n].pre.dc[k];});}
    void save(SignatureVoice* voices)const{for(int k=0;k<4;++k)scatter(dc[k],[&](int n,float z){voices[n].pre.dc[k]=z;});}
    void process(V& mid,V& side,V amount,const SignatureCoefficients& c){
        const V active=GT(amount,Z());if(!_mm256_movemask_ps(active))return;
        auto step=[&](int k,V dry){
            const auto x=M(dry,S(1)),t=clamp(x,-4,4),sq=M(t,t);
            const auto delta=Q(M(sq,D(S(.035f),M(S(.095f),t))),A(S(1),M(S(.45f),sq)));
            dc[k]=B(dc[k],A(dc[k],M(S(c.dc),D(delta,dc[k]))),active);
            return A(dry,M(amount,A(D(delta,dc[k]),M(S(.028f),x))));
        };
        V l=step(0,A(mid,side)),r=step(1,D(mid,side));
        mid=B(mid,M(S(.5f),A(l,r)),active);side=B(side,M(S(.5f),D(l,r)),active);
        step(2,Z());step(3,Z());
    }
};
struct Bank8 {
    Tone8 tone[2];Pre8 pre;
    void load(const SignatureVoice* v){tone[0].load(v,0);tone[1].load(v,1);pre.load(v);}
    void save(SignatureVoice* v)const{tone[0].save(v,0);tone[1].save(v,1);pre.save(v);}
};
}

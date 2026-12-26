#pragma once
#include "PackedCohort.h"
#include "FastControlMath.h"
namespace fastfusedcore {
template<bool pairs> struct Stepper {
    uint64_t mathValues=0,mathFallbacks=0;
    std::array<par::Voice,8> voices{};
    cohort::Phases phase[2];
    packedco::stage::State bank;
    void load(const par::Context& c,int first,const par::Voice* source) noexcept {
        std::copy(source,source+8,voices.begin());
        bank.unpack(voices,c,first);
        for(int j=0;j<8;++j)for(int o=0;o<2;++o)for(int t=0;t<16;++t)phase[o].v[t][j]=voices[j].phase.p[o][t];
    }
    void step(const par::Context& c,int first,const packedcore::Group& fr,float scan,float* left,float* right) noexcept {
        using namespace infinity;
        using namespace cohort;
        const auto& f=c.f;assert(fr.active==255);
        const auto& pitch=fr.pitch;
        for(int j=0;j<8;++j)bank.body.prepare(c.sig,j,pitch.rate[j]*f.rate);
        auto raw=s(0),side=s(0);
        for(int o=0;o<2;++o){
            auto m=raw,w=side,gain=_mm256_load_ps(fr.gain[o].v),width=_mm256_load_ps(fr.width[o].v);
            auto frame=c.frames[o];frame.frameMix=scan;
            if(c.waves[o]>=4)cohort::render<4,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            else if(c.waves[o]==1)cohort::render<1,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            else cohort::render<0,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            raw=add(raw,bank.body.tone(o,0,0,sub(m,raw),c.signature,c.sig));
            side=add(side,bank.body.tone(o,1,0,sub(w,side),c.signature,c.sig));
        }
        alignas(32) float subs[8],noise[8];
        alignas(32) double angles[8];
        for(int j=0;j<8;++j){
            auto& st=voices[j].state;
            st.subPhase+=pitch.rate[j]*.5;if(st.subPhase>=1)st.subPhase-=1;
            angles[j]=st.subPhase*2*::pi;
            auto& rng=st.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            noise[j]=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
        }
        mathFallbacks+=fastcoremath::sine8(angles,subs,.012);mathValues+=8;
        for(int j=0;j<8;++j)voices[j].state.sub=subs[j];
        raw=add(raw,_mm256_load_ps(noise));
        if(c.signature>0){
            auto l=bank.body.signatureColour(0,0,add(raw,side),c.signature,c.sig,false),r=bank.body.signatureColour(1,0,sub(raw,side),c.signature,c.sig,false);
            raw=mul(s(.5f),add(l,r));side=mul(s(.5f),sub(l,r));
        }
        if(c.drive.amount>0){
            auto l=bank.body.drive(add(raw,side),c.drive,false),r=bank.body.drive(sub(raw,side),c.drive,false);
            raw=mul(s(.5f),add(l,r));side=mul(s(.5f),sub(l,r));
        }
        auto m=bank.resonance(bank.filter(raw,0,fr,first,f.mode),0,fr,first,c.signature,f.mode,c.sig);
        auto w=bank.resonance(bank.filter(side,1,fr,first,f.mode),1,fr,first,c.signature,f.mode,c.sig);
        m=add(m,_mm256_load_ps(subs));
        auto vl=add(m,w),vr=sub(m,w),gain=mul(_mm256_load_ps(fr.env.v),s(.14f)),l=mul(vl,gain),r=mul(vr,gain);
        if(c.voltageBlend<.999999f){l=bank.body.colour(0,0,l,c.col,false);r=bank.body.colour(1,0,r,c.col,false);}
        if(c.voltageBlend>.000001f){auto cl=mul(bank.voltage.colour(0,0,vl,c.voltage,false),gain),cr=mul(bank.voltage.colour(1,0,vr,c.voltage,false),gain);l=add(l,mul(s(c.voltageBlend),sub(cl,l)));r=add(r,mul(s(c.voltageBlend),sub(cr,r)));}
        l=mul(l,_mm256_load_ps(fr.onsetGain.v));r=mul(r,_mm256_load_ps(fr.onsetGain.v));
        if(c.circuit){l=bank.postCircuit(0,l,voices[0].post,c.post);r=bank.postCircuit(1,r,voices[0].post,c.post);auto lo=bank.centre(fr,first);l=sub(l,lo);r=add(r,lo);}
        if(c.post.signature){
            l=bank.body.signatureColour(0,0,l,c.signature,c.sig,true);r=bank.body.signatureColour(1,0,r,c.signature,c.sig,true);
        }
        _mm256_store_ps(left,l);_mm256_store_ps(right,r);
    }
    void commit(const par::Context& c,par::Voice* dest) noexcept{
        bank.pack(voices,c);
        for(int j=0;j<8;++j){for(int o=0;o<2;++o)for(int t=0;t<16;++t)voices[j].phase.p[o][t]=phase[o].v[t][j];dest[j]=voices[j];}
    }
};
}

#pragma once
#include "GroupMajorCohort.h"
#include "GinSourceTile.h"
namespace gingraft {
using namespace cohort;
inline void render(const groupmajorcore::Input& in,par::Output& out,const SourceTile& source,int taps) noexcept {
    using namespace infinity;
    auto& c=*in.ctx;auto& f=c.f;
    std::array<par::Voice,8> voices;std::copy(in.states,in.states+8,voices.begin());
    groupmajorco::stage::State bank;bank.unpack(voices,c,in.first);
    const float headroom=1-.06f*c.signature*std::clamp((taps-1)*(1.f/15),0.f,1.f);
    for(int k=0;k<in.count;++k){
        const auto& frameIn=in.packed[k];const auto& fr=frameIn.group;
        assert(fr.active==255);
        const auto& pitch=fr.pitch;
        for(int j=0;j<8;++j)bank.body.prepare(c.sig,j,pitch.rate[j]*f.rate);
        auto raw=s(0),side=s(0);
        for(int o=0;o<2;++o){
            const auto m=add(raw,_mm256_load_ps(source.mid[o][k])),w=add(side,_mm256_load_ps(source.side[o][k]));
            raw=add(raw,mul(cohort::s(headroom),bank.body.tone(o,0,0,sub(m,raw),c.signature,c.sig)));
            side=add(side,mul(cohort::s(headroom),bank.body.tone(o,1,0,sub(w,side),c.signature,c.sig)));
        }
        alignas(32) float subs[8],noise[8];
        double angles[8];
        for(int j=0;j<8;++j){
            auto& st=voices[j].state;
            st.subPhase+=pitch.rate[j]*.5;if(st.subPhase>=1)st.subPhase-=1;
            angles[j]=st.subPhase*2*::pi;
            auto& rng=st.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            noise[j]=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
        }
        faststage::mathFalls+=fastcoremath::sine8(angles,subs,.012);faststage::mathCalls+=8;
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
        auto m=bank.resonance(bank.filter(raw,0,fr,in.first,f.mode),0,fr,in.first,c.signature,f.mode,c.sig);
        auto w=bank.resonance(bank.filter(side,1,fr,in.first,f.mode),1,fr,in.first,c.signature,f.mode,c.sig);
        m=add(m,_mm256_load_ps(subs));
        auto vl=add(m,w),vr=sub(m,w),gain=mul(_mm256_load_ps(fr.env.v),s(.14f)),l=mul(vl,gain),r=mul(vr,gain);
        if(c.voltageBlend<.999999f){l=bank.body.colour(0,0,l,c.col,false);r=bank.body.colour(1,0,r,c.col,false);}
        if(c.voltageBlend>.000001f){auto cl=mul(bank.voltage.colour(0,0,vl,c.voltage,false),gain),cr=mul(bank.voltage.colour(1,0,vr,c.voltage,false),gain);l=add(l,mul(s(c.voltageBlend),sub(cl,l)));r=add(r,mul(s(c.voltageBlend),sub(cr,r)));}
        l=mul(l,_mm256_load_ps(fr.onsetGain.v));r=mul(r,_mm256_load_ps(fr.onsetGain.v));
        if(c.circuit){l=bank.postCircuit(0,l,voices[0].post,c.post);r=bank.postCircuit(1,r,voices[0].post,c.post);auto lo=bank.centre(fr,in.first);l=sub(l,lo);r=add(r,lo);}
        if(c.post.signature){
            l=bank.body.signatureColour(0,0,l,c.signature,c.sig,true);r=bank.body.signatureColour(1,0,r,c.signature,c.sig,true);
        }
        alignas(32) float left[8],right[8];_mm256_store_ps(left,l);_mm256_store_ps(right,r);
        for(int j=0;j<8;++j){out.pcm[j][k][0]=left[j];out.pcm[j][k][1]=right[j];}
    }
    bank.pack(voices,c);
    for(int j=0;j<8;++j)out.states[j]=voices[j];
}
}

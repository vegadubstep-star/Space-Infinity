#pragma once
#include "GroupMajorFrame.h"
namespace groupmajorcore {
inline void renderReference(const Input& in,par::Output& out) noexcept {
    using namespace infinity;
    const auto& c=*in.ctx;const auto& f=c.f;
    for(int j=0;j<par::group;++j){
        const auto id=in.first+j;
        auto v=in.states[j];auto& s=v.state;
        for(int k=0;k<in.count;++k){
            auto& dest=out.pcm[j][k];
            const auto& fr=in.packed[k];const auto ctl=fr.at(id,f.mode);
            if(!ctl.active){dest[0]=dest[1]=0;continue;}
            float raw=0,side=0;
            for(int o=0;o<2;++o){
                float m=raw,w=side,gain=ctl.gain[o];
                auto* ph=v.phase.p[o].data();
                const double delta=ctl.rate*f.ratio[o][0];
                ph[0]+=delta;if(ph[0]>=1.)ph[0]-=1.;
                const float pos=float(ph[0]),bw=std::clamp(float(delta),.0000001f,.49f);
                auto blep=[&](float x){if(x<bw){float u=x/bw,sq=u*u;return (u+u)-sq-1.f;}if(x>1.f-bw){float u=(x-1.f)/bw,sq=u*u;return ((sq+u)+u)+1.f;}return 0.f;};
                float sample;
                if(c.waves[o]>=4){auto frame=c.frames[o];frame.frameMix=fr.scan;sample=frame.sampleWrapped(ph[0],std::clamp(float(ctl.base+f.log[o][0]),0.f,8.f));}
                else if(c.waves[o]==1){double sh=ph[0]-.48;if(sh<0.)sh+=1.;sample=(ph[0]<.48?1.f:-1.f)+(blep(pos)-blep(float(sh)));}
                else sample=float(ph[0]+ph[0]-1.)-blep(pos);
                const float addmid=sample*(gain*f.weights[o][0]);
                m+=addmid;w+=(addmid*ctl.width[o])*f.stereo[o][0];
                m-=raw;w-=side; // Original oscillator B begins with the previous stereo accumulator.
                s.sig.oscillator(o,m,w,c.signature,1,true,c.sig,ctl.rate*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=ctl.rate*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*std::sin(s.subPhase*2*::pi));
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            raw+=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
            s.sig.preFilter(raw,side,c.signature,c.sig);
            if(c.drive.amount>0){const float l=c.drive.process(raw+side),r=c.drive.process(raw-side);raw=.5f*(l+r);side=.5f*(l-r);}
            float m,w;
            if(f.mode==0){
                s.pole[0]+=ctl.alpha*(raw*(1+ctl.res*.7f)-s.pole[0]);m=s.pole[0];
                s.pole[1]+=ctl.alpha*(side*(1+ctl.res*.7f)-s.pole[1]);w=s.pole[1];
            }else{
                auto y=svfStereoPair(ctl.filter,raw,side,s.svf[0],s.svf[1],0);
                if(f.mode==4)y=svfStereoPair(ctl.second,y[0],y[1],s.cascade[0],s.cascade[1],0);
                m=y[0];w=y[1];
            }
            s.sig.resonanceBody(m,w,c.signature,f.mode,ctl.res,ctl.fc,c.sig);
            m+=s.sub;
            const float gain=ctl.env*.14f;
            const float vl=m+w,vr=m-w;
            std::array<float,2> colour{vl*gain,vr*gain};
            if(c.voltageBlend<.999999f)colour=colourPair(s.colour,c.col,colour[0],colour[1]);
            if(c.voltageBlend>.000001f){auto vcol=colourPair(v.voltage,c.voltage,vl,vr);float cl=vcol[0]*gain,cr=vcol[1]*gain;colour[0]+=c.voltageBlend*(cl-colour[0]);colour[1]+=c.voltageBlend*(cr-colour[1]);}
            if(ctl.onset){colour[0]*=ctl.onsetGain;colour[1]*=ctl.onsetGain;}
            infinity::postsoa::scalarOwnedOne(v.post,0,colour[0],colour[1],ctl.centre,c.circuit,c.post,c.sig);
            dest[0]=colour[0];dest[1]=colour[1];
        }
        out.states[j]=v;
    }
}
}

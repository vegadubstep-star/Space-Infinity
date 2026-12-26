#pragma once
#include "GinSourceTile.h"
#ifdef CORE_GIN_BOUNDED
#include "GinBoundedMath.h"
#endif
namespace gingraft {

#ifdef CORE_GIN_BOUNDED
inline float boundedDrive(const infinity::MusicalDrive& q,float input) noexcept {
    if(!ginmath::useBounded)return q.process(input);
    return input+q.wet*(ginmath::tanhApprox(input*q.gain)*q.normalisation-input);
}
inline std::array<float,2> boundedColour(AnalogueColour& v,const AnalogueColourSettings& s,float l,float r) noexcept {
    if(!ginmath::useBounded)return infinity::colourPair(v,s,l,r);
    if(!s.active)return {l,r};
    std::array<float,2> out{l,r};
    for(int ch=0;ch<2;++ch){
        float x=out[ch],z=v.memory[ch];
        z=z+s.memorySlew*((x+s.memory*z)-z);v.memory[ch]=z;
        const float fed=(x+s.memory*z)*(1-s.memory);
        float shaped=fed;
        if(s.distort){
            const float sat=(ginmath::tanhApprox((fed+s.bias)*s.gain)-s.centre)*s.normalisation;
            shaped=s.shapeWet>=1?sat:fed+s.shapeWet*(sat-fed);
        }
        const float ac=(shaped-v.input[ch])+s.dcCoefficient*v.output[ch];
        v.input[ch]=shaped;v.output[ch]=ac;out[ch]=shaped+s.wet*(ac-shaped);
    }return out;
}
#endif

inline void renderReference(const groupmajorcore::Input& in,par::Output& out,const SourceTile& source,int taps) noexcept {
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
                float m=raw+source.mid[o][k][j],w=side+source.side[o][k][j];
                m-=raw;w-=side;
                s.sig.oscillator(o,m,w,c.signature,taps,true,c.sig,ctl.rate*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=ctl.rate*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*(
#ifdef CORE_GIN_BOUNDED
                ginmath::useBounded?ginmath::sinPoly(s.subPhase*2*::pi):
#endif
                std::sin(s.subPhase*2*::pi)));
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            raw+=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
            s.sig.preFilter(raw,side,c.signature,c.sig);
            if(c.drive.amount>0){const float l=
#ifdef CORE_GIN_BOUNDED
                boundedDrive(c.drive,raw+side),r=boundedDrive(c.drive,raw-side);
#else
                c.drive.process(raw+side),r=c.drive.process(raw-side);
#endif
                raw=.5f*(l+r);side=.5f*(l-r);}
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
            if(c.voltageBlend<.999999f)colour=
#ifdef CORE_GIN_BOUNDED
            boundedColour(s.colour,c.col,colour[0],colour[1]);
#else
            colourPair(s.colour,c.col,colour[0],colour[1]);
#endif
            if(c.voltageBlend>.000001f){auto vcol=
#ifdef CORE_GIN_BOUNDED
            boundedColour(v.voltage,c.voltage,vl,vr);
#else
            colourPair(v.voltage,c.voltage,vl,vr);
#endif
float cl=vcol[0]*gain,cr=vcol[1]*gain;colour[0]+=c.voltageBlend*(cl-colour[0]);colour[1]+=c.voltageBlend*(cr-colour[1]);}
            if(ctl.onset){colour[0]*=ctl.onsetGain;colour[1]*=ctl.onsetGain;}
            infinity::postsoa::scalarOwnedOne(v.post,0,colour[0],colour[1],ctl.centre,c.circuit,c.post,c.sig);
            dest[0]=colour[0];dest[1]=colour[1];
        }
        out.states[j]=v;
    }
}
}


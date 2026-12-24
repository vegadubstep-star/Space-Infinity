#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace infinity {
// Key tracking is expressed directly in octaves per octave; C4 is neutral.
inline float filterKeyOctaves(double midiPitch,float tracking) noexcept {
    return float((midiPitch-60.0)/12.0)*std::clamp(tracking,0.f,1.f);
}
// A bounded approximate power-law blend; unlike linear crossfade, the
// complementary oscillator does not disappear in the centre of the mix.
// The correction is deliberately below equal power for coherent retriggers.
// No square roots, additional oscillators, or per-tap work.
struct MixerGains {float a,b;};
inline MixerGains bodyMixer(float mix,float gainA,float gainB,float density) noexcept {
    const float a=(1.f-mix)*gainA,b=mix*gainB;
    if(density<=0.f||gainA<=1.e-7f||gainB<=1.e-7f)return {a,b};
    const float correction=.65f*std::clamp(density,0.f,1.f);
    return {a*(1.f+correction*mix),b*(1.f+correction*(1.f-mix))};
}
struct LayerEnvelopeSettings {
    bool enabled=false;
    float attackStep=1,decayStep=1,sustain=1,releaseMultiplier=0,slew=1;
    static LayerEnvelopeSettings prepare(bool enabled,double sr,float a,float d,float s,float r) noexcept {
        const auto step=[sr](float t){return float(1.0/std::max(1.,double(t)*sr));};
        if(!enabled)return {false,1,1,1,0,float(1-std::exp(-1.0/(.005*sr)))};
        return {enabled,step(std::max(.0015f,a)),step(std::max(.0015f,d)),
            std::clamp(s,0.f,1.f),float(std::exp(-6.90775527898/std::max(1.,double(std::max(.003f,r))*sr))),
            float(1-std::exp(-1.0/(.005*sr)))};
    }
};
// An optional oscillator-local multiplier, never a second note lifetime.
// All coefficients are prepared outside the voice/sample loop.
struct LayerEnvelope {
    float level=1,decayStart=1;
    bool fresh=true,active=false,attacking=false,decaying=false;
    float tick(const LayerEnvelopeSettings& s,bool released) noexcept {
        if(!s.enabled){
            fresh=false;
            if(!active)return 1;
            level+=s.slew*(1-level);
            if(level>.9999f){level=1;active=false;}
            return level;
        }
        if(!active){level=fresh?0.f:1.f;attacking=fresh;decaying=!fresh;decayStart=level;active=true;}
        fresh=false;
        if(released){level*=s.releaseMultiplier;if(level<.00001f)level=0;return level;}
        if(attacking){level=std::min(1.f,level+s.attackStep);if(level>=1){attacking=false;decaying=true;decayStart=1;}}
        else if(decaying){
            const float delta=std::max(.000001f,std::abs(decayStart-s.sustain)*s.decayStep);
            if(std::abs(level-s.sustain)<=delta){level=s.sustain;decaying=false;}
            else level+=level>s.sustain?-delta:delta;
        }else level+=s.slew*(s.sustain-level);
        return level;
    }
};
inline float warpEnvelopeScale(int mode,float amp,float filter,float layer,float depth) noexcept {
    if(mode==0)return 1.f;
    const float env=mode==1?amp:mode==2?filter:layer;
    return depth==1.f?env:1.f-depth+depth*env;
}
struct SecondaryFilterSettings {
    int mode=0;
    float g=0,k=1.41421356f,slew=1;double a=1;
    static SecondaryFilterSettings prepare(int mode,double sr,float cutoff,float resonance) noexcept {
        if(mode==0)return {0,0,1.41421356f,float(1-std::exp(-1.0/(.005*sr))),1};
        const float g=float(std::tan(3.141592653589793*std::clamp(double(cutoff),20.,sr*.40)/sr));
        const float k=1.41421356f-1.10f*std::clamp(resonance,0.f,1.f);
        return {std::clamp(mode,0,3),g,k,float(1-std::exp(-1.0/(.005*sr))),1.0/(1.0+double(g)*(g+k))};
    }
};
// Stereo-preserving TPT state variable filter. Off is bit-exact dry. Smooth
// automation, including mode crossfades, keeps the response and states stable.
struct SecondaryFilter {
    struct Channel {
        double ic1=0,ic2=0;
        float process(float x,double g,double k,double a,const std::array<float,4>& w,int settledMode) noexcept {
            const double v1=a*(ic1+g*(double(x)-ic2)),v2=ic2+g*v1;
            ic1=2*v1-ic1;ic2=2*v2-ic2;
            if(std::abs(ic1)<1e-25)ic1=0;
            if(std::abs(ic2)<1e-25)ic2=0;
            if(settledMode==1)return float(x-k*v1-v2);
            if(settledMode==2)return float(v2);
            if(settledMode==3)return float(v1);
            return float(w[0]*x+w[1]*(x-k*v1-v2)+w[2]*v2+w[3]*v1);
        }
    };
    std::array<Channel,2> channel{};
    std::array<float,4> weights{1,0,0,0};
    float g=0,k=1.41421356f;
    bool active=false,fresh=true;
    void process(float& mid,float& side,const SecondaryFilterSettings& s) noexcept {
        if(s.mode==0&&!active){fresh=false;return;}
        if(!active){g=s.g;k=s.k;active=true;if(fresh){weights={0,0,0,0};weights[std::size_t(s.mode)]=1;}}
        fresh=false;
        if(s.mode!=0){
            if(std::abs(s.g-g)<1e-6f)g=s.g;else g+=s.slew*(s.g-g);
            if(std::abs(s.k-k)<1e-6f)k=s.k;else k+=s.slew*(s.k-k);
        }
        if(weights[std::size_t(s.mode)]<.9999f){
            for(std::size_t i=0;i<weights.size();++i)weights[i]+=s.slew*((int(i)==s.mode?1.f:0.f)-weights[i]);
        }else if(weights[std::size_t(s.mode)]!=1.f){weights={0,0,0,0};weights[std::size_t(s.mode)]=1;}
        if(s.mode==0&&weights[0]==1.f){*this={};fresh=false;return;}
        const int stable=weights[std::size_t(s.mode)]==1.f?s.mode:0;
        const double a=(s.mode!=0&&g==s.g&&k==s.k)?s.a:1.0/(1.0+double(g)*(g+k));
        mid=channel[0].process(mid,g,k,a,weights,stable);side=channel[1].process(side,g,k,a,weights,stable);
    }
};
}


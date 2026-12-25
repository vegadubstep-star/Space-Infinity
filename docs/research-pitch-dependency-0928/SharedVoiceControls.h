#pragma once
// Pure extraction of existing per-voice expressions for measurement.
// No modulation rate reduction: common controls are built each internal sample.
#include "VoiceExtensions.h"
#include <array>
#include <cmath>
namespace infinity {
struct VoiceControlInputs {
    float attack,release,ampScale,attackStep,sustain,decayStep,smoothedDetune,mix,widthA,widthB,resonance,oscGainA,oscGainB,density;
    double sampleRate;
};
struct SharedVoiceControls {
    float attack,releaseBound,attackStep,sustain,decayStep,detune,baseMix,widthA,widthB,resonance;
    MixerGains synthMix,sampleMix;
    static SharedVoiceControls prepare(const VoiceControlInputs& in,const std::array<float,28>& m,bool transitionReverse=false) noexcept{
        const float attack=std::clamp(m[4]==0?in.attack:in.attack*std::exp2(m[4]*3),0.f,in.ampScale);
        const float release=m[9]==0?in.release:in.release*std::exp2(m[9]*2);
        const float attackStep=m[4]==0.0f?in.attackStep:float(1.0/std::max(1.0,double(attack)*in.sampleRate));
        const float sustain=std::clamp(in.sustain+.5f*m[16],0.f,1.f);
        const float decayStep=m[15]==0?in.decayStep:in.decayStep/std::exp2(m[15]*2);
        const float mix=std::clamp(in.mix+.4f*m[8],0.f,1.f);
        // Exact original zero-transition arithmetic.
        const float zeroTransition=mix+0.f*((transitionReverse?1.f:0.f)-mix);
        return {attack,std::clamp(release,0.f,in.ampScale),attackStep,sustain,decayStep,
            std::clamp(in.smoothedDetune+.02f*m[2],0.f,.04f),mix,
            std::clamp(in.widthA+.5f*m[12],0.f,1.f),std::clamp(in.widthB+.5f*m[13],0.f,1.f),
            std::clamp(in.resonance+.4f*m[10],0.f,.95f),
            bodyMixer(zeroTransition,in.oscGainA,in.oscGainB,in.density),bodyMixer(zeroTransition,in.oscGainA,in.oscGainB,0.f)};
    }
    float release(bool declick,bool hasSub)const noexcept{return declick?std::max(hasSub?.006f:.0015f,releaseBound):releaseBound;}
};
}


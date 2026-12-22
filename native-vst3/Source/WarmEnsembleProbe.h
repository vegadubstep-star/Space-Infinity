#pragma once
// Experiment only. No saved parameter, no factory changes. Candidate voicing
// leaves pitch/detune law and all outer phases intact. Fixed symmetric centre
// offsets retain the fundamental without adding slow centre-beat cancellation.
#include "ManualUnison.h"
namespace infinity {
struct WarmEnsembleProbe {
    // Experimental only: avoid changing zero-detune output; phase remains
    // fixed for a held note. No user state or production default changes.
    static int atDetune(int variant,float detune) noexcept {
        return variant>=4&&detune<=0.f?0:variant;
    }
    static bool supported(int count) noexcept {return count>=8&&count%2==0;}
    static float strength(float blend) noexcept {return std::min(1.f,std::max(0.f,blend/.75f));}
    static float weight(int tap,int count,float blend,int variant=1) noexcept {
        // New experiments alter only balance, retaining centre phase and
        // detune. This avoids the fixed-phase comb observed in variant 1.
        if(variant>=6)return EnsembleUnison::weight(tap,count,blend);
        if(variant>=2&&count>=8){
            const int centres=EnsembleUnison::centres(count);
            const float share=1.f-((variant==2||variant==4)?.64f:.78f)*blend;
            return EnsembleUnison::isCentre(tap,count)?share/float(centres):(1.f-share)/float(count-centres);
        }
        if(!supported(count))return EnsembleUnison::weight(tap,count,blend);
        const float share=1.f-.46f*blend-.035f*strength(blend);
        return EnsembleUnison::isCentre(tap,count)?share/2.f:(1.f-share)/float(count-2);
    }
    static float stereo(int tap,int count,int oscillator,float blend,int variant=1) noexcept {
        // Diagnostic-only: reinforce midrange stereo via original unilateral
        // tap positions, not output EQ, delay or polarity reversal of audio.
        // Same original phase, gain, pitch and all taps; preserve zero-blend,
        // zero-detune (atDetune), unsupported counts, and coherent center.
        if((variant==11||variant==12)&&supported(count)&&blend>0.f&&!EnsembleUnison::isCentre(tap,count)){
            const float original=EnsembleUnison::stereo(tap,count,oscillator);
            const int radial=std::min(tap,count-1-tap);
            const float direction=oscillator==0?1.f:-1.f;
            const float target=variant==11?std::copysign(1.f,original)*direction:
                original*((radial+oscillator)%2==0?1.f:-1.f);
            return original+strength(blend)*(target-original);
        }
        if(variant==10&&count>=8&&oscillator!=0&&blend>0.f)return -EnsembleUnison::stereo(tap,count,oscillator);
        if(variant>=6)return EnsembleUnison::stereo(tap,count,oscillator);
        if(variant>=2&&count>=8){
            const double x=EnsembleUnison::position(tap,count);
            const double p=((variant==2||variant==4)?.55:.70)*strength(blend);
            return float(x*(1.17+p-.17*std::abs(x)-p*std::abs(x)));
        }
        if(!supported(count)||!EnsembleUnison::isCentre(tap,count))return EnsembleUnison::stereo(tap,count,oscillator);
        return (tap<count/2?-.75f:.75f)*strength(blend);
    }
    // Test-only gain of already-running, pitch-following oscillator tone
    // states. No detune, tap phase, stereo coefficient or level-law changes.
    // The existing side bass focus remains; target useful body harmonics.
    static float bodyProbe(int variant,int count,float blend,float detune) noexcept {
        if(variant<7||variant>9||count<8||blend<=0.f||detune<=0.f)return 0.f;
        return strength(blend)*(variant==7?2.f:variant==8?5.f:3.5f);
    }
    static float midProbe(int variant,int count,float blend,float detune) noexcept {
        return variant==9&&count>=8&&blend>0.f&&detune>0.f?.10f*strength(blend):0.f;
    }
    static double phaseOffset(int tap,int count,int group,int oscillator,float randomness,double randomUnit,float blend,int variant=1) noexcept {
        if(variant>=2){
            const double original=EnsembleUnison::phaseOffset(tap,count,group,oscillator,randomness,randomUnit);
            // Test-only. Never rotate the coherent center or change pitch.
            // A retains the old phase pattern; B gets a blend-scaled, mirrored
            // outer pattern. Preserve exact zero-blend behavior and random term.
            if(variant<4||variant>=7||oscillator==0||count<8||blend<=0||EnsembleUnison::isCentre(tap,count))return original;
            const double x=EnsembleUnison::position(tap,count);
            const double direction=group%2==0?1.:-1.;
            const int radialIndex=std::min(tap,count-1-tap)+1;
            const double position=double(radialIndex)*.6180339887498948482;
            const double radial=(variant==4||variant==6)?.08+.32*(position-std::floor(position)):.10+.30*x*x;
            const double target=direction*std::copysign(radial,x);
            const double originalDeterministic=EnsembleUnison::phaseOffset(tap,count,group,oscillator,0.,0.);
            return original+strength(blend)*(target-originalDeterministic);
        }
        if(!supported(count)||!EnsembleUnison::isCentre(tap,count))
            return EnsembleUnison::phaseOffset(tap,count,group,oscillator,randomness,randomUnit);
        return (tap<count/2?-.016:.016)*strength(blend);
    }
};
}

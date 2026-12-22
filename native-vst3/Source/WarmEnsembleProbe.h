#pragma once
// Experiment only. No saved parameter, no factory changes. Candidate voicing
// leaves pitch/detune law and all outer phases intact. Fixed symmetric centre
// offsets retain the fundamental without adding slow centre-beat cancellation.
#include "ManualUnison.h"
namespace infinity {
struct WarmEnsembleProbe {
    static bool supported(int count) noexcept {return count>=8&&count%2==0;}
    static float strength(float blend) noexcept {return std::min(1.f,std::max(0.f,blend/.75f));}
    static float weight(int tap,int count,float blend,int variant=1) noexcept {
        // New experiments alter only balance, retaining centre phase and
        // detune. This avoids the fixed-phase comb observed in variant 1.
        if(variant>=2&&count>=8){
            const int centres=EnsembleUnison::centres(count);
            const float share=1.f-(variant==2?.64f:.78f)*blend;
            return EnsembleUnison::isCentre(tap,count)?share/float(centres):(1.f-share)/float(count-centres);
        }
        if(!supported(count))return EnsembleUnison::weight(tap,count,blend);
        const float share=1.f-.46f*blend-.035f*strength(blend);
        return EnsembleUnison::isCentre(tap,count)?share/2.f:(1.f-share)/float(count-2);
    }
    static float stereo(int tap,int count,int oscillator,float blend,int variant=1) noexcept {
        if(variant>=2&&count>=8){
            const double x=EnsembleUnison::position(tap,count);
            const double p=(variant==2?.55:.70)*strength(blend);
            return float(x*(1.17+p-.17*std::abs(x)-p*std::abs(x)));
        }
        if(!supported(count)||!EnsembleUnison::isCentre(tap,count))return EnsembleUnison::stereo(tap,count,oscillator);
        return (tap<count/2?-.75f:.75f)*strength(blend);
    }
    static double phaseOffset(int tap,int count,int group,int oscillator,float randomness,double randomUnit,float blend,int variant=1) noexcept {
        if(variant>=2)return EnsembleUnison::phaseOffset(tap,count,group,oscillator,randomness,randomUnit);
        if(!supported(count)||!EnsembleUnison::isCentre(tap,count))
            return EnsembleUnison::phaseOffset(tap,count,group,oscillator,randomness,randomUnit);
        return (tap<count/2?-.016:.016)*strength(blend);
    }
};
}

#pragma once
#include "AnalogueResponse.h"
namespace infinity {
// Adjacent cohort, at most one entry per internal sample. The caller enables
// only with a common cutoff target; per-note smoothFc remains authoritative.
// Never quantise cutoff or exchange filter integrator histories. In Digital
// mode preserve the old anchors, even though they are dormant. Continuous
// mode shares a result only for a bit-exact matching anchor/context, or if
// both independently establish the same new anchor.
struct FilterFrameMemo {
    const VoiceFilterCoefficients* last=nullptr;
    bool lastAnchored=false;
    unsigned shares=0;
    void begin() noexcept { last=nullptr; }
    bool update(VoiceFilterCoefficients& q,float f,double sr,int mode,bool stereo,bool continuous) noexcept {
        const bool context=sr==q.previousRate&&mode==q.previousMode&&stereo==q.previousStereo&&continuous==q.previousContinuous;
        if(f==q.previousFrequency&&context) return false;
        bool anchored=false;
        if(continuous) {
            anchored=!context||std::abs((double(f)-q.anchorFrequency)*q.anglePerHz)>.002;
        }
        if(last&&last->previousFrequency==f&&last->previousRate==sr&&last->previousMode==mode&&
            last->previousStereo==stereo&&last->previousContinuous==continuous) {
            if(!continuous) {
                q.previousFrequency=f; q.previousRate=sr; q.previousMode=mode;
                q.previousStereo=stereo; q.previousContinuous=false;
                q.g=last->g; q.onePole=last->onePole; q.acidG=last->acidG; ++shares;
                return true;
            }
            const bool sameAnchor=!anchored&&!lastAnchored&&q.anchorFrequency==last->anchorFrequency&&
                q.anchorG==last->anchorG&&q.anchorOnePole==last->anchorOnePole&&
                q.anchorAcidG==last->anchorAcidG&&q.anglePerHz==last->anglePerHz;
            if((anchored&&lastAnchored)||sameAnchor) {
                q=*last; ++shares; return true;
            }
        }
        q.update(f,sr,mode,stereo,continuous);
        last=&q;lastAnchored=anchored;
        return true;
    }
};
}

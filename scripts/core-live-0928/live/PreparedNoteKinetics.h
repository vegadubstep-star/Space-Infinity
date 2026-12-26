#pragma once
#include "AnalogueCircuit.h"
#include <algorithm>
#include <array>
namespace infinity {
// One immutable packet per note slot and render block. Calibration is fixed
// for the slot even across note-on/steal. Only use this after proving all
// duration-affecting inputs constant for that block. Both sub variants retain
// the exact existing minimum-release semantics as the sub envelope changes.
struct PreparedNoteKinetics {
    float timing=1,voiceAttack=0;
    std::array<float,2> voiceRelease{},tailRelease{};
    AnalogueEnvelope::PreparedTimes filter{};
    std::array<AnalogueEnvelope::PreparedTimes,2> amp{};
    // Keep exact legacy seconds->step expression for just the moving attack.
    AnalogueEnvelope::PreparedTimes ampWithAttack(bool sub,float attack,float ampScale,double sr) const noexcept {
        auto a=amp[size_t(sub)];
        a.attackStep=1/std::max(1.0,double(std::min(ampScale,attack*timing))*sr);
        return a;
    }
    static PreparedNoteKinetics make(double sr,float timing,float attack,float release,
        float ampScale,float decayStep,float ampHold,bool declick,
        float filterScale,float filterA,float filterD,float filterR,float filterHold) noexcept {
        PreparedNoteKinetics p;
        p.timing=timing;
        p.voiceAttack=std::clamp(attack,0.f,ampScale);
        p.filter=AnalogueEnvelope::PreparedTimes::make(sr,std::min(filterScale,filterA*timing),
            filterD*timing,std::min(filterScale,filterR*timing),filterHold*timing);
        const float decay=std::clamp(float(1.0/(decayStep*sr))*timing,.005f,8.f);
        const float boundedRelease=std::clamp(release,0.f,ampScale);
        for(int sub=0;sub<2;++sub){
            const float minRelease=sub?.006f:.0015f;
            p.voiceRelease[sub]=declick?std::max(minRelease,boundedRelease):boundedRelease;
            p.tailRelease[sub]=std::max(minRelease,std::min(ampScale,p.voiceRelease[sub]*timing));
            p.amp[sub]=AnalogueEnvelope::PreparedTimes::make(sr,std::min(ampScale,p.voiceAttack*timing),
                decay,std::min(ampScale,p.voiceRelease[sub]*timing),ampHold*timing);
        }
        return p;
    }
};
}



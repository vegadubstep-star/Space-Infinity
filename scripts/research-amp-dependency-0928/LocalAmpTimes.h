#pragma once
#include "PreparedNoteKinetics.h"
namespace infinity {
// QA only. A prepared packet retains the original times for every other
// stage. These expressions are identical to AnalogueEnvelope::next.
// Sustain is a value passed separately, never a duration.
inline AnalogueEnvelope::PreparedTimes withLocalAmpTimes(
    const PreparedNoteKinetics& p,bool sub,float attack,float decayStep,
    float release,float scale,double sr,bool attackLocal,bool decayLocal,bool releaseLocal) noexcept {
    auto t=p.amp[size_t(sub)];
    if(attackLocal)t.attackStep=1/std::max(1.0,double(std::min(scale,attack*p.timing))*sr);
    if(decayLocal)t.decayStep=1/std::max(1.0,double(std::clamp(float(1.0/(decayStep*sr))*p.timing,.005f,8.f))*sr);
    if(releaseLocal)t.releaseStep=1/std::max(1.0,double(std::min(scale,release*p.timing))*sr);
    return t;
}
}

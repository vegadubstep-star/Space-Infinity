#pragma once
#include "PreparedNoteKinetics.h"
namespace hotcore {
// Dependency-only update of full original prepared packet. All other
// settings, rate, timing and amp scale must be unchanged.
inline void updateAttack(infinity::PreparedNoteKinetics& p,float attack,float timing,double sr) noexcept {
    p.voiceAttack=std::clamp(attack,0.f,60.f);
    const double step=1/std::max(1.0,double(std::min(60.f,p.voiceAttack*timing))*sr);
    p.amp[0].attackStep=step;p.amp[1].attackStep=step;
}
}

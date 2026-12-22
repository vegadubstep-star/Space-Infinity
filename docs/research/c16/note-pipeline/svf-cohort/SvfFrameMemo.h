#pragma once
#include "AnalogueCircuit.h"
namespace infinity {
// Adjacent exact coefficient cohorts only. The integrators do not belong
// to this object. Never copy any filter history or approximate the cutoff.
struct SvfFrameMemo {
    const PreparedAnalogueSvf* last=nullptr;
    unsigned shares=0;
    void prepare(PreparedAnalogueSvf& v,double g,double damping) noexcept {
        if(g==v.previousG&&damping==v.previousDamping)return;
        if(last&&g==last->previousG&&damping==last->previousDamping){
            v=*last;++shares;return;
        }
        v.prepare(g,damping);last=&v;
    }
};
}

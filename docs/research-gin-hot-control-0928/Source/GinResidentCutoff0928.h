#pragma once
#include "GinCutoffCohort0928.h"
#include <array>
// Single owner, one independent note per lane. Canonical state is transferred
// only at a proven ownership boundary, not every age. Caller must flush before
// any scalar read, note reuse/retirement and renderBlock exit.
namespace infinity::gin0928::control {
struct Resident {
    alignas(32) float exponent[8]{},ratio[8]{},smooth[8]{},previousFrequency[8]{},onePole[8]{};
    alignas(32) double anchorFrequency[8]{},anchorG[8]{},anchorPole[8]{},anchorAcid[8]{},anglePerHz[8]{},g[8]{},acid[8]{};
    double previousRate[8]{};
    int previousMode[8]{};
    bool previousStereo[8]{},previousContinuous[8]{};
    void acquire(int i,const Lane& l)noexcept;
    void release(int i,Lane& l)const noexcept;
    // Every field immutable input for this one age. No future state.
    void advance(const float* base,const float* oct,const float* sharedTarget,
                 unsigned sharedMask,const Config& c,ExactExp2Cache* shared,Counts* count=nullptr)noexcept;
};
}

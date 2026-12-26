#pragma once
#include "GinNativeSource0928.h"
namespace infinity::gin0928 {
// One age, eight independent *notes*, not eight taps of one note. All
// input/control age and canonical phase storage belong to the real caller.
// If the group is unsupported, return false without changing phase/hints.
struct CohortLane {
    Input in;
    double* phase=nullptr;
    int* hint=nullptr;
    float mid=0,side=0;
};
void boundedTanhEight(const math::TanhTable&,const float*,float*) noexcept;
bool eightNotes(const Bank&,const double* ratios,CohortLane*,bool bounded) noexcept;
}

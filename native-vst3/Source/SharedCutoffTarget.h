#pragma once
#include "ExactExp2Cache.h"
#include <algorithm>
#include <cmath>
namespace infinity {
// Exact same cutoff target when only the shared pitch-independent modulation
// is routed. Per-note envelope progression, smoothing and coefficient anchors
// are deliberately NOT shared.
inline float sharedCutoffTarget(float fc,float octaveDelta,double sr,int filterMode,
    ExactExp2Cache& ratio) noexcept {
    float base=fc;
    if(filterMode==6){
        const float ceiling=std::min(18000.f,float(sr*.4));
        base=std::min(fc,ceiling);
        if(octaveDelta>0){const float room=std::log2(ceiling/base);octaveDelta=room>0?room*std::tanh(octaveDelta/room):0;}
    }
    return std::clamp(base*ratio.get(octaveDelta),20.f,float(sr*.4));
}
}

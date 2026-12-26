#pragma once
// Source-only bridge of the pinned Gin WTOscillator linear interpolation and
// VoicedStereoOscillator unison mix to Infinity's sample-major voice graph.
// Copyright (c) 2018–2026 Roland Rabien, BSD-3-Clause; see ThirdParty/FigBug/Gin/LICENSE.
// Existing Infinity table data, phase history, drift, filters and Melt remain
// owned by Infinity. This is intentionally not the standalone upstream GUI.
#include "FigBugWavetableEngine.h"
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cmath>
namespace infinity::rebuild {
struct InfinityTableView {
    const float* first=nullptr;
    const float* second=nullptr;
    float mix=0;
};
inline int conservativeMip(double increment) noexcept {
    if(increment<=1./1024.)return 0;
    // Equivalent to ceil(log2(increment*1024)), using the IEEE double
    // exponent instead of a libm frexp call per note per sample.
    uint64_t bits=0;
    static_assert(sizeof(bits)==sizeof(increment));
    std::memcpy(&bits,&increment,sizeof(bits));
    const int exponent=int((bits>>52)&0x7ff)-1023+10;
    return std::clamp(exponent+int((bits&0x000fffffffffffffull)!=0),0,8);
}
inline float ginTableSample(const float* table,double phase) noexcept {
    const double x=phase*512.;
    const int i=int(x)&511;
    const float frac=float(x-int(x));
    // Gin BandLimitedLookupTable::processLinear, adapted to Infinity's
    // existing 512-point cyclic storage, which has no appended wrap sample.
    return (table[i]*(1.f-frac))+(table[(i+1)&511]*frac);
}
inline void renderInfinityStack(double* phase,const double* rates,int count,
                   const Plan& plan,double rate,float width,float gain,
                   InfinityTableView frames,double maxIncrement,
                   float& mid,float& side,double localDetune=0.,const double* localPositions=nullptr) noexcept {
    if(count<1||count>8||!frames.first||!std::isfinite(rate))return;
    const int mip=conservativeMip(maxIncrement);
    const auto* a=frames.first+mip*512;
    const auto* b=frames.second?frames.second+mip*512:a;
    const bool morph=frames.mix!=0&&a!=b;
    const double localFirst=count>1?1.-localDetune:1.;
    const double localStep=count>1?2.*localDetune/(count-1):0.;
    for(int i=0;i<count;++i){
        const double inc=rate*rates[i]*(localDetune==0.?1.:localPositions?1.+localDetune*localPositions[i]:localFirst+localStep*i);
        double p=phase[i]+inc;
        p-=p>=1.?1.:0.;
        if(p<0.||p>=1.)p-=std::floor(p);
        phase[i]=p;
        if(std::abs(inc)>=.5)continue;
        float value=ginTableSample(a,p);
        if(morph)value+=(ginTableSample(b,p)-value)*frames.mix;
        // Basic uses Gin equal-power pan; Ensemble supplies its own anchor mix,
        // with Infinity's post-oscillator pan and width applied externally.
        const float tapMid=(plan.left[size_t(i)]+plan.right[size_t(i)])*.5f;
        const float tapSide=(plan.left[size_t(i)]-plan.right[size_t(i)])*.5f;
        mid+=value*gain*tapMid;
        side+=value*gain*width*tapSide;
    }
}
}

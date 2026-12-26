#pragma once
#include "WarpedBuiltinStack.h"
namespace infinity {
// Clean uniform scanned frame, including audio-rate voice-local detune/scan.
// When cached base-LOD is invalid, use exactly the actual tap increment for
// each mip calculation. Never approximate/quantize LOD or drop a tap.
inline void renderDynamicBuiltinStack(double* phase,const double* rates,const double* spreads,
    const float* weights,const float* stereo,int n,double rate,double offset,
    const WarpedFrameRead& read,float level,float width,float& raw,float& side) noexcept {
    for(int i=0;i<n;++i){
        const double inc=rate*rates[i]*(1.0+offset*spreads[i]);
        auto& p=phase[i];p+=inc;if(p<0||p>=1)p-=std::floor(p);
        const float gain=level*weights[i];
        if(gain==0||std::abs(inc)>=.5)continue;
        const float sample=read.sample(p,std::abs(inc));
        raw+=sample*gain;if(width>0)side+=sample*gain*width*stereo[i];
    }
}
}

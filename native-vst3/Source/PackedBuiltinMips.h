#pragma once
#include "PackedMip0.h"
#include <algorithm>

namespace infinity {
// One immutable frame, all nine original harmonic bands. Preserve the
// *rounded float* difference used by the original linear interpolator.
struct PackedBuiltinFrame {
    std::array<PackedMip0Frame,9> mip;
    void prepare(const float* input) noexcept {
        for(size_t i=0;i<mip.size();++i) mip[i].prepare(input+i*512);
    }
    float sample(int i,float phaseMix,int low,float lodMix) const noexcept {
        const auto a=mip[size_t(low)].sample(i,phaseMix);
        return lodMix==0.f?a:a+(mip[size_t(low+1)].sample(i,phaseMix)-a)*lodMix;
    }
};
static_assert(sizeof(PackedBuiltinFrame)==9*512*sizeof(uint64_t),"unintended packed frame padding");

template<int Count,bool Mix,bool Top>
inline void packedBuiltinPositive(double* phases,const double* ratios,const double* logs,
    const float* weights,const float* stereo,double rate,double baseLod,
    const PackedBuiltinFrame& first,const PackedBuiltinFrame& second,float mix,
    float level,float width,float& raw,float& side) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
    static_assert(Count==8||Count==16);
    float mid[Count],s[Count];
    for(int i=0;i<Count;++i){
        double p=phases[i]+rate*ratios[i];
        p-=p>=1.?1.:0.;phases[i]=p;
        const double x=p*512.;const int index=int(x),bin=index&511;
        const float fraction=float(x-index);
        const float lod=Top?0.f:std::clamp(float(baseLod+logs[i]),0.f,8.f);
        const int low=int(lod);const float lodMix=lod-low;
        const float a=first.sample(bin,fraction,low,lodMix);
        const float value=Mix?a+(second.sample(bin,fraction,low,lodMix)-a)*mix:a;
        mid[i]=value*(level*weights[i]);s[i]=mid[i]*width*stereo[i];
    }
    for(float v:mid)raw+=v;
    for(float v:s)side+=v;
}
template<int Count>
inline void renderPackedBuiltinPositive(double* phases,const double* ratios,const double* logs,
    const float* weights,const float* stereo,double rate,double baseLod,bool top,
    const PackedBuiltinFrame& first,const PackedBuiltinFrame& second,float frameMix,
    float level,float width,float& raw,float& side) noexcept {
    if(top) {
        if(frameMix==0.f)packedBuiltinPositive<Count,false,true>(phases,ratios,logs,weights,stereo,rate,baseLod,first,second,frameMix,level,width,raw,side);
        else packedBuiltinPositive<Count,true,true>(phases,ratios,logs,weights,stereo,rate,baseLod,first,second,frameMix,level,width,raw,side);
    } else {
        if(frameMix==0.f)packedBuiltinPositive<Count,false,false>(phases,ratios,logs,weights,stereo,rate,baseLod,first,second,frameMix,level,width,raw,side);
        else packedBuiltinPositive<Count,true,false>(phases,ratios,logs,weights,stereo,rate,baseLod,first,second,frameMix,level,width,raw,side);
    }
}
}

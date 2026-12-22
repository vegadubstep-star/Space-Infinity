#pragma once
#include <algorithm>
namespace infinity {
// View into the existing immutable 17-frame x 9 mip x 512-sample bank.
// No waveform generation or quality changes; exact original interpolation
// expression/order. The caller guarantees phase in [0,1).
struct BuiltinFrameRead {
    const float* first=nullptr;
    const float* second=nullptr;
    float frameMix=0;
    // Exact mip-0 interpolation. Caller has proven every relevant tap LOD
    // clamps to zero; no mip is skipped at the transition boundary.
    float sampleMip0Wrapped(double phase) const noexcept{
        const double x=phase*512;
        const int index=int(x),i=index&511,j=(i+1)&511;
        const float phaseMix=float(x-index);
        const auto sampleTable=[&](const float* table){return table[i]+phaseMix*(table[j]-table[i]);};
        const float a=sampleTable(first);
        return frameMix==0.f?a:a+(sampleTable(second)-a)*frameMix;
    }
    float sampleWrapped(double phase,float lod) const noexcept{
        const double x=phase*512;
        const int index=int(x),i=index&511,j=(i+1)&511;
        const float phaseMix=float(x-index);
        const int low=int(lod);
        const float lodMix=lod-low;
        const auto sampleTable=[&](const float* table){return table[i]+phaseMix*(table[j]-table[i]);};
        const auto frameValue=[&](const float* ptr){
            const auto* table=ptr+low*512;
            const float a=sampleTable(table);
            if(lodMix==0.0f)return a;
            return a+(sampleTable(table+512)-a)*lodMix;
        };
        const float a=frameValue(first);
        if(frameMix==0.0f)return a;
        return a+(frameValue(second)-a)*frameMix;
    }
    static BuiltinFrameRead prepare(const float* mips,int family,float position)noexcept{
        const float framePosition=position*16;
        const int firstFrame=std::min(15,int(framePosition));
        const auto* first=mips+(family*17+firstFrame)*9*512;
        return {first,first+9*512,framePosition-firstFrame};
    }
};
}

#pragma once
#include <cstdint>
namespace infinity::renderdispatch {
// All inputs are the same callback-scoped snapshots used by renderBlock.
// Never infer eligibility from audio amplitude or from the current parameter
// alone; an active/releasing sample voice can outlive a source switch.
struct Snapshot {
    int source, warpA, warpB, kernelProbe, packedProbe, pipelineProbe;
};
template<class Voices> bool eligible(const Snapshot& p,const Voices& voices) noexcept {
    if(p.source!=0||p.warpA!=0||p.warpB!=0||p.kernelProbe!=0||
        p.packedProbe!=0||p.pipelineProbe!=0)return false;
    for(const auto& voice:voices)
        if((voice.active||voice.retireRemaining>0)&&voice.source!=0)return false;
    return true;
}
template<bool SynthOnly,class Voice> constexpr int sourceOf(const Voice& voice) noexcept {
    if constexpr(SynthOnly){(void)voice;return 0;}
    else return voice.source;
}
}

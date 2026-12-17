#pragma once
#include <array>
#include <cstddef>

namespace infinity {
// Ordered work-list for active notes and retirement fades. Idle intervals are
// accounted for at MIDI/block boundaries, preserving the old per-sample free
// running phase counter without a 24-voice scan for every oversampled sample.
template<std::size_t N>
struct ActiveVoiceWork {
    std::array<std::size_t,N> indices{};
    std::array<int,N> idleSince{};
    std::size_t count=0;
    template<class IsWorking>
    void rebuild(int sample,IsWorking&& isWorking) noexcept {
        count=0;
        for(std::size_t i=0;i<N;++i){
            if(isWorking(i)){indices[count++]=i;idleSince[i]=-1;}
            else idleSince[i]=sample;
        }
    }
    void retire(std::size_t slot,int sample) noexcept {
        idleSince[indices[slot]]=sample;
        for(std::size_t i=slot+1;i<count;++i)indices[i-1]=indices[i];
        --count;
    }
    template<class Accumulate>
    void accrueIdle(int sample,Accumulate&& accumulate) noexcept {
        for(std::size_t i=0;i<N;++i)if(idleSince[i]>=0){
            accumulate(i,sample-idleSince[i]);
            idleSince[i]=sample;
        }
    }
};
}

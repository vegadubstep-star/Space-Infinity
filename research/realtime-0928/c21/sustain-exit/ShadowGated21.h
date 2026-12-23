#pragma once
#include "SampleFidelity.h"
namespace infinity::sampleread {
// A mapped sustain-loop note-off changes the source reader, not just the
// envelope. Crossfade the original loop continuation into the unchanged
// one-shot cursor only when the switch is a dominant local discontinuity.
// State is a fixed-size cold sample-voice member; all 16 interpolation taps
// retained. No allocations, reads outside source, or moving the main cursor.
struct SustainLoopExit {
    bool wasLooping=false,reverse=false;
    int remaining=0,length=1,start=-1,end=-1;
    double shadowPosition=0,fade=0;
    float initialEndGain=1.f;
    const float* left=nullptr;const float* right=nullptr;
    FidelityLoop shadow;
    void reset() noexcept {wasLooping=false;remaining=0;left=right=nullptr;}
    void remember(bool actualLoopRead) noexcept {wasLooping=actualLoopRead;if(actualLoopRead)remaining=0;}
    std::array<float,2> release(const FidelityLoop& previous,const float* l,const float* r,
        int a,int b,double cursor,double fadeSamples,bool rev,double signedStep,double sr,
        std::array<float,2> target,int sampleStart,int sampleEnd) noexcept {
        const double step=std::abs(signedStep);
        const float currentEndGain=endFade(cursor,sampleStart,sampleEnd,signedStep,sr*.0015);
        if(wasLooping){
            wasLooping=false;remaining=0;
            if(previous.previousLeft!=l||previous.previousRight!=r||previous.previousStart!=a||previous.previousEnd!=b||b<=a)return target;
            auto reader=previous;double oldPos=cursor;
            const auto old=reader.read(l,r,a,b,oldPos,fadeSamples,rev,step);
            if(old==target||currentEndGain<=1.e-5f)return target;
            // An audible-looking switch must dominate the existing local
            // waveform slope on BOTH affected channels. This is a conservative
            // engineering guard, not a psychoacoustic threshold.
            auto nextReader=reader;double nextOld=oldPos+signedStep,newPos=cursor+signedStep;
            const auto next=nextReader.read(l,r,a,b,nextOld,fadeSamples,rev,step);
            auto nextTarget=FidelityReader::stereo(l,r,sampleStart,sampleEnd,newPos,step);
            const float nextEndGain=endFade(newPos,sampleStart,sampleEnd,signedStep,sr*.0015);
            nextTarget[0]*=nextEndGain;nextTarget[1]*=nextEndGain;
            bool justified=false;
            for(int ch=0;ch<2;++ch){
                const float mismatch=std::abs(old[ch]-target[ch]);
                const float normal=std::max(std::abs(next[ch]-old[ch]),std::abs(nextTarget[ch]-target[ch]));
                if(mismatch==0.f)continue;
                if(mismatch<=8.f*normal+1.e-5f)return target;
                justified=true;
            }
            if(!justified)return target;
            shadow=reader;shadowPosition=oldPos+signedStep;fade=fadeSamples;reverse=rev;left=l;right=r;start=a;end=b;
            initialEndGain=currentEndGain;
            length=remaining=std::max(2,int(sr*.0015));--remaining;
            return old;
        }
        if(remaining<=0)return target;
        if(l!=left||r!=right||a!=start||b!=end||rev!=reverse){reset();return target;}
        // Fade the retained old branch to silence as the new cursor reaches
        // genuine EOF, including pitch changes and very short release tails.
        const float oldEnd=std::min(1.f,currentEndGain/initialEndGain);
        auto old=shadow.read(l,r,a,b,shadowPosition,fade,rev,step);shadowPosition+=signedStep;
        const int elapsed=length-remaining;const float t=float(elapsed)/float(length-1),g=t*t*(3.f-2.f*t);
        --remaining;if(remaining==0)return target;
        for(int ch=0;ch<2;++ch){old[ch]*=oldEnd;target[ch]=old[ch]+g*(target[ch]-old[ch]);}
        return target;
    }
};
}

#pragma once
#include "SampleFidelity.h"
namespace infinity::sampleread {
// The saved one-shot cursor is never altered. At loop exit, cancel just the
// observed reader switch with a bounded, smooth residual. Unlike a shadow
// loop crossfade this cannot introduce another loop wrap late in the note's
// release. State is per cold sample slot.
struct SustainLoopExit {
    bool wasLooping=false,reverse=false;
    int remaining=0,length=1,start=-1,end=-1;
    const float* left=nullptr;const float* right=nullptr;
    std::array<float,2> correction{},slope{};
    float initialEndGain=1.f;
    void reset() noexcept {wasLooping=false;remaining=0;left=right=nullptr;}
    void remember(bool actualLoopRead) noexcept {
        wasLooping=actualLoopRead;
        if(actualLoopRead)remaining=0;
    }
    std::array<float,2> release(const FidelityLoop& previous,const float* l,const float* r,
        int a,int b,double cursor,double fadeSamples,bool rev,double signedStep,double sr,
        std::array<float,2> target,int sampleStart,int sampleEnd) noexcept {
        const float currentEndGain=endFade(cursor,sampleStart,sampleEnd,signedStep,sr*.0015);
        if(wasLooping){
            wasLooping=false;remaining=0;
            if(previous.previousLeft!=l||previous.previousRight!=r||previous.previousStart!=a||previous.previousEnd!=b||b<=a)return target;
            const double step=std::abs(signedStep);auto oldReader=previous;double oldPos=cursor;
            const auto old=oldReader.read(l,r,a,b,oldPos,fadeSamples,rev,step);
            if(old==target||currentEndGain<=1.e-5f)return target;
            // Estimate the original reader difference derivative at the next
            // actual cursor using its current full-rate step. Limit the
            // residual slope so it cannot inject a second large excursion.
            double nextOld=oldPos+signedStep,newPos=cursor+signedStep;
            const auto next=oldReader.read(l,r,a,b,nextOld,fadeSamples,rev,step);
            auto nextTarget=FidelityReader::stereo(l,r,sampleStart,sampleEnd,newPos,step);
            const float endGain=endFade(newPos,sampleStart,sampleEnd,signedStep,sr*.0015);
            nextTarget[0]*=endGain;nextTarget[1]*=endGain;
            bool justified=false;
            for(int ch=0;ch<2;++ch){
                const float mismatch=std::abs(old[ch]-target[ch]);
                const float natural=std::max(std::abs(next[ch]-old[ch]),std::abs(nextTarget[ch]-target[ch]));
                if(mismatch==0.f)continue;
                if(mismatch<=8.f*natural+1.e-5f)return target;
                justified=true;
            }
            if(!justified)return target;
            length=remaining=std::max(2,int(sr*.0015));--remaining;
            reverse=rev;left=l;right=r;start=a;end=b;initialEndGain=currentEndGain;
            for(int ch=0;ch<2;++ch){
                correction[ch]=old[ch]-target[ch];
                const float d=(next[ch]-nextTarget[ch])-correction[ch];
                // Bound a common Hermite slope separately in each stereo
                // channel. At a small mismatch the correction remains small.
                const float limit=3.f*std::abs(correction[ch])/float(length-1);
                // Do not grow the offset in the first part of the fade.
                // Bounded opposite-sign Hermite slope produces a monotone
                // correction, rather than a new DC overshoot.
                slope[ch]=(correction[ch]*d<0.f?std::clamp(d,-limit,limit):0.f)*float(length-1);
            }
            return old;
        }
        if(remaining<=0)return target;
        if(l!=left||r!=right||a!=start||b!=end||rev!=reverse){reset();return target;}
        const int elapsed=length-remaining;
        const float t=float(elapsed)/float(length-1),u=1.f-t;
        // Hermite: value correction at t=0; zero correction and slope at t=1.
        const float g=u*u*(1.f+2.f*t),h=t*u*u;
        --remaining;
        if(remaining==0)return target;
        const float endScale=std::min(1.f,currentEndGain/initialEndGain);
        for(int ch=0;ch<2;++ch)target[ch]+=endScale*(correction[ch]*g+slope[ch]*h);
        return target;
    }
};
}

#pragma once
#include "SampleFidelity.h"
namespace infinity::sampleread {
// A mapped sustain-loop note-off changes the reader, not merely the envelope.
// Retain exactly the old loop trajectory during a bounded transition to the
// original unlooped cursor. One cold-state instance per sample MIDI slot.
// No new samples, allocation, phase reset, or unbounded loop.
struct SustainLoopExit {
    bool wasLooping=false, reverse=false;
    int remaining=0,length=1,start=-1,end=-1;
    double shadowPosition=0,fade=0;
    const float* left=nullptr;const float* right=nullptr;
    FidelityLoop shadow;
    void reset() noexcept {wasLooping=false;remaining=0;left=right=nullptr;}
    // Called only for an actual active mapped sustain loop using FidelityLoop.
    void remember(bool actualLoopRead) noexcept {
        wasLooping=actualLoopRead;
        if(actualLoopRead)remaining=0;
    }
    std::array<float,2> release(const FidelityLoop& previous,const float* l,const float* r,
        int a,int b,double cursor,double fadeSamples,bool rev,double signedStep,double sr,
        std::array<float,2> target) noexcept {
        const double step=std::abs(signedStep);
        if(wasLooping){
            wasLooping=false;
            remaining=0;
            // Geometry changes are handled by the existing direction/trim fade;
            // never shadow a previous asset or region after edit/replacement.
            if(previous.previousLeft!=l||previous.previousRight!=r||previous.previousStart!=a||previous.previousEnd!=b||b<=a)return target;
            shadow=previous;shadowPosition=cursor;fade=fadeSamples;reverse=rev;left=l;right=r;start=a;end=b;
            const auto old=shadow.read(l,r,a,b,shadowPosition,fade,rev,step);
            // Exact no-op at an interior release where source and loop reader
            // already agree. For an actual boundary switch, reproduce the old
            // next sample, then smooth toward the original release cursor.
            if(old==target)return target;
            length=remaining=std::max(2,int(sr*.0015));--remaining;
            shadowPosition+=signedStep;
            return old;
        }
        if(remaining<=0)return target;
        if(l!=left||r!=right||a!=start||b!=end||rev!=reverse){reset();return target;}
        const auto old=shadow.read(l,r,a,b,shadowPosition,fade,rev,step);
        shadowPosition+=signedStep;
        const int elapsed=length-remaining;
        const float t=float(elapsed)/float(length-1);
        const float g=t*t*(3.f-2.f*t);
        --remaining;
        if(remaining==0)return target;
        for(int ch=0;ch<2;++ch)target[ch]=old[ch]+g*(target[ch]-old[ch]);
        return target;
    }
};
}

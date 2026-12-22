#pragma once
#include <algorithm>
#include <cmath>
namespace infinity {
// Sample-source-only fade: value AND slope continuity at a live direction or
// trim edit. A short bounded continuation decelerates the preceding sample
// voltage instead of abruptly holding it. The normal full-quality reader,
// pitch and envelope continue untouched. No audio is muted or resampled.
struct SampleDirectionFade {
    float lastMid=0.f,lastSide=0.f,deltaMid=0.f,deltaSide=0.f;
    float fromMid=0.f,fromSide=0.f,fromDeltaMid=0.f,fromDeltaSide=0.f;
    float slopeSamples=1.f,invSlope=1.f,invLength=1.f,peakMemory=0.f;
    int remaining=0,length=1;
    void begin(double sampleRate) noexcept {
        fromMid=lastMid;fromSide=lastSide;fromDeltaMid=deltaMid;fromDeltaSide=deltaSide;
        length=remaining=std::max(1,int(sampleRate*.0015));invLength=1.f/float(length);
        // For a smooth input preserve slope for a few hundred microseconds.
        // For sharp/high-frequency transients, bound the held continuation's
        // excursion to a fraction of the observed stereo voltage envelope.
        const float magnitude=std::max({std::abs(lastMid+lastSide),std::abs(lastMid-lastSide),
             std::abs(lastMid-deltaMid+lastSide-deltaSide),std::abs(lastMid-deltaMid-lastSide+deltaSide)});
        const float slope=std::max(std::abs(deltaMid+deltaSide),std::abs(deltaMid-deltaSide));
        const float excursion=.17f*std::max({magnitude,peakMemory,2.f*slope});
        slopeSamples=std::max(1.f,std::min(float(sampleRate*.00028),slope>1.e-15f?3.f*excursion/slope:float(length)));
        invSlope=1.f/slopeSamples;
    }
    void resetFade() noexcept {remaining=0;}
    void process(float& mid,float& side) noexcept {
        if(remaining>0){
            const int elapsed=length-remaining;
            const float t=float(elapsed)*invLength;
            const float g=t*t*(3.f-2.f*t);
            const float r=std::min(1.f,float(elapsed+1)*invSlope);
            // Integral of a quadratic deceleration; starts at the observed
            // slope, reaches zero smoothly, and never extrapolates unbounded.
            const float h=slopeSamples*r*(1.f-r+r*r*(1.f/3.f));
            const float a=fromMid+fromDeltaMid*h,b=fromSide+fromDeltaSide*h;
            mid=a+g*(mid-a);side=b+g*(side-b);
            --remaining;
        }
        peakMemory=std::max({peakMemory*.999f,std::abs(mid+side),std::abs(mid-side)});
        deltaMid=mid-lastMid;deltaSide=side-lastSide;lastMid=mid;lastSide=side;
    }
};
}

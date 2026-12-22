#pragma once
#include <algorithm>
#include <array>
namespace infinity {
// Sample-source-only crossfade for a live direction reversal. Capture the
// actual last routed sample voltage; synth oscillator and common envelope
// continue untouched. A second reversal starts from the current crossfade.
struct PreviousSampleDirectionFade {
    float lastMid=0.f,lastSide=0.f,fromMid=0.f,fromSide=0.f;
    int remaining=0,length=1;
    void begin(double sampleRate) noexcept {
        fromMid=lastMid;fromSide=lastSide;
        length=remaining=std::max(1,int(sampleRate*.0015));
    }
    void resetFade() noexcept {remaining=0;}
    void process(float& mid,float& side) noexcept {
        if(remaining>0){
            const float t=1.f-float(remaining)/float(length);
            const float g=t*t*(3.f-2.f*t);
            mid=fromMid+g*(mid-fromMid);side=fromSide+g*(side-fromSide);
            --remaining;
        }
        lastMid=mid;lastSide=side;
    }
};
}

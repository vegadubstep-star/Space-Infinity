#pragma once
#include <algorithm>
#include <cmath>
namespace infinity {
// Cheap sample-rate-independent one-shot release. Capture the actual VCA
// level (including note-off during attack). A continuous polynomial replaces
// the oversampled transcendental curve in Signature mode only. Refresh the
// reciprocal at control rate so a moving release knob remains responsive.
struct MusicalTail {
    bool active=false;
    float start=0,curve=0;
    double remaining=1,step=0;
    int update=0;
    float next(float level,float seconds,double rate,float contour) noexcept {
        if(!active){active=true;start=std::max(0.f,level);remaining=1;update=0;curve=std::clamp(.62f+contour*.30f,.15f,.90f);}
        if(update--<=0){
            step=1./std::max(1.,double(seconds)*rate);
            update=31;
        }
        remaining=std::max(0.,remaining-step);
        // Extra quadratic/cubic curvature near silence prevents an audible
        // endpoint. The beginning is continuous with the previous VCA level.
        const float t=float(remaining);
        return start*(t*t*(curve*t+(1.f-curve)));
    }
};
// The sub remains under the voice VCA on note-off. The independent ramp
// only removes switching/modulation discontinuities. Reserve voltage before
// the nonlinear filter/drive rather than clipping a full-amplitude sum.
inline float subGainTarget(float level,bool enabled) noexcept {
    return enabled?std::clamp(level,0.f,1.f):0.f;
}
inline float subVoltage(float gain,float mainLevel) noexcept {
    return gain*(1.12f-.34f*std::clamp(mainLevel,0.f,1.f));
}
inline float subBody(float sample) noexcept {
    // Softly reinforce the fundamental and add a restrained odd harmonic.
    const float x=std::clamp(sample,-1.f,1.f);
    return x*(1.12f-.12f*x*x);
}
inline float mainVoltageHeadroom(float gain,float mainLevel) noexcept {
    return 1.f-.28f*std::clamp(gain,0.f,1.f)*std::clamp(mainLevel,0.f,1.f);
}
inline float pressureFadeSeconds(float env) noexcept {
    // Loud releases get more time, quiet tails release CPU sooner.
    return .025f+.065f*std::clamp(env,0.f,1.f);
}
inline float pressureFadeGain(int remaining,int length) noexcept {
    const float t=float(std::max(0,remaining-1))/float(std::max(1,length-1));
    return t*t*(3.f-2.f*t);
}
}


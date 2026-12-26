#pragma once
/*
    Port of the stereo unison geometry from Gin's
    modules/gin_dsp/dsp/gin_oscillators.h (VoicedStereoOscillator::processAdding)
    and native-rate wavetable processing from gin_wtoscillators.h.
    Copyright (c) 2018 - 2026 by Roland Rabien.
    Redistribution under BSD-3-Clause; see ../ThirdParty/FigBug/Gin/LICENSE.
    Changes for Infinity: precomputed pitch ratios, per-tap increment/gain
    ramps, fixed storage, conservative bandlimited levels, SIMD over time.
    No dependency on upstream GUI, presets, effects, or wavetable assets.
*/
#include "RebuiltUnisonCore.h"

namespace infinity::rebuild {
struct FigBugParams {
    int voices=8;
    float pan=0, spread=1, detune=.48f, gain=.5f; // total spread, semitones
};
// Directly adapted from the original VoicedStereoOscillator::processAdding:
// detune is full range, not per-side; equal-power stack scaling.
inline Plan figBugPlan(FigBugParams params) noexcept {
    Plan plan;
    params.voices=std::clamp(params.voices,1,kTaps);
    plan.count=params.voices;
    if(params.voices==1) {
        plan.left[0]=params.gain*(1.f-params.pan);
        plan.right[0]=params.gain*(1.f+params.pan);
        return plan;
    }
    float baseNote=-params.detune/2.f;
    float noteDelta=params.detune/(params.voices-1);
    float basePan=params.pan-params.spread;
    float panDelta=(params.spread*2.f)/(params.voices-1);
    const float scale=params.gain/std::sqrt(float(params.voices));
    for(int i=0;i<params.voices;++i) {
        float pan=std::clamp(basePan+panDelta*i,-1.f,1.f);
        plan.ratio[size_t(i)]=std::exp2(double(baseNote+noteDelta*i)/12.);
        plan.left[size_t(i)]=scale*(1.f-pan);
        plan.right[size_t(i)]=scale*(1.f+pan);
    }
    return plan;
}
class FigBugWavetableEngine {
public:
    void noteOn(uint32_t seed,int voices,bool retrig=false) noexcept {
        oscillator.reset(seed,voices,retrig);
    }
    // Prepare coefficients once per control update, never in sample loop.
    // Use existing host parameters to select notes, gain and spread; this API
    // does not replace Infinity's APVTS or saved-state format.
    void configure(const TableBank& tables,Wave wave,const Plan& plan,
                   double note,double rate,float maximumDetuneSemitones,
                   int rampFrames) noexcept {
        const double hz=440.*std::exp2((note-69.)/12.);
        const double upper=hz*std::exp2(double(maximumDetuneSemitones)/24.);
        oscillator.configure(tables,wave,plan,hz,upper,rate,rampFrames);
    }
    void processAdding(float* l,float* r,int n) noexcept {oscillator.render(l,r,n);}
    const Oscillator& inspect() const noexcept {return oscillator;}
private:
    Oscillator oscillator;
};
}

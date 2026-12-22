#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
struct ReferenceEnvelope {
    double phase=0,sustainRate=0;float level=0,releaseLevel=0,decayLevel=1,sustainSlew=0;int stage=0;
    float cachedCurve=std::numeric_limits<float>::infinity();double cachedK=0,cachedDenominator=1;
    double recurrencePhase=-1,recurrenceStep=-1,recurrenceFactor=1,recurrenceValue=1;int recurrenceSamples=64;
    static float charge(double t,float curve=0) noexcept {const double k=4+8*curve;t=std::clamp(t,0.0,1.0);return std::abs(k)<.00001?float(t):float(-std::expm1(-k*t)/(-std::expm1(-k)));}
    // The denominator depends on the curve, not on the sample. Keep precisely
    // the same arithmetic for the moving numerator; automation invalidates the
    // cache immediately and the envelope shape/timing remains unchanged.
    float cachedCharge(double t,float curve) noexcept {
        if(curve!=cachedCurve){cachedCurve=curve;cachedK=4+8*curve;cachedDenominator=-std::expm1(-cachedK);}
        t=std::clamp(t,0.0,1.0);return std::abs(cachedK)<.00001?float(t):float(-std::expm1(-cachedK*t)/cachedDenominator);
    }
    // The same exponential segment, advanced by multiplication. Re-anchor in
    // double precision every 64 samples and immediately on any rate/curve edit.
    // Long releases no longer need an expm1 per voice per oversampled sample.
    float advanceCharge(double t,float curve,double step) noexcept {
        const bool changed=curve!=cachedCurve;
        if(changed){cachedCurve=curve;cachedK=4+8*curve;cachedDenominator=-std::expm1(-cachedK);}
        t=std::clamp(t,0.,1.);
        if(std::abs(cachedK)<.00001)return float(t);
        if(changed||step!=recurrenceStep||++recurrenceSamples>=64||std::abs(t-recurrencePhase-step)>1.e-12){
            recurrenceValue=std::exp(-cachedK*t);recurrenceFactor=std::exp(-cachedK*step);recurrenceStep=step;recurrenceSamples=0;
        }else recurrenceValue*=recurrenceFactor;
        recurrencePhase=t;return float((1-recurrenceValue)/cachedDenominator);
    }
    float next(bool released,double sr,float attack,float decay,float sustain,float release,float hold=0,float attackCurve=0,float decayCurve=0,float releaseCurve=0) noexcept {
        if(released&&stage!=3){stage=3;phase=0;releaseLevel=level;}
        if(stage==3){const double step=1/std::max(1.0,double(release)*sr);phase+=step;if(phase>=1){level=0;return level;}level=releaseLevel*(1-advanceCharge(phase,releaseCurve,step));}
        else if(stage==0){const double step=1/std::max(1.0,double(attack)*sr);phase+=step;level=advanceCharge(phase,attackCurve,step);if(phase>=1){level=1;stage=hold>0?4:1;phase=0;decayLevel=1;}}
        else if(stage==4){level=1;phase+=1/std::max(1.0,double(hold)*sr);if(phase>=1){stage=1;phase=0;}}
        else if(stage==1){const double step=1/std::max(1.0,double(decay)*sr);phase+=step;level=sustain+(decayLevel-sustain)*(1-advanceCharge(phase,decayCurve,step));if(phase>=1){stage=2;level=sustain;}}
        else {if(sustainRate!=sr){sustainRate=sr;sustainSlew=float(-std::expm1(-1/(std::max(1.0,sr)*.001)));}level+=sustainSlew*(sustain-level);}
        return level;
    }
};

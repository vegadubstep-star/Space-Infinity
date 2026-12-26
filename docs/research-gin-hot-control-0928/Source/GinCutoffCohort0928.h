#pragma once
// Research-only actual VoiceFilterCoefficients and ExactExp2Cache dataflow.
// One current-age cohort. No state approximation in exact arm. No temporal
// interpolation, no changed release or source phase. Caller owns all states.
#include "AnalogueResponse.h"
#include "ExactExp2Cache.h"
#include "GinActualMath0928.h"
#include <cstdint>
namespace infinity::gin0928::control {
struct Lane {
    ExactExp2Cache* cache=nullptr;
    VoiceFilterCoefficients* coeff=nullptr;
    float* smooth=nullptr;
    float base=0, octave=0, target=0;
    bool sharedTarget=false;
};
struct Config {
    double sr=192000.;
    float smoothing=1;
    int mode=0; // actual eligible mode0..4 stereo signature path only
    bool bounded=false;
};
struct Counts {uint64_t exact=0,approx=0,anchors=0,continuous=0,held=0,group=0;};
void scalar(Lane& lane,const Config& c,ExactExp2Cache* shared,Counts* count=nullptr) noexcept;
void eight(Lane* lane,const Config& c,ExactExp2Cache* shared,Counts* count=nullptr) noexcept;
}

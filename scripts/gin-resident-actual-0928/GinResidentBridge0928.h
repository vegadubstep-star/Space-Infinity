#pragma once
// ABI boundary: no AVX headers or instructions in baseline processor TU.
#include "AnalogueCircuit.h"
#include "AnalogueResponse.h"
#include "MusicalTail.h"
#include "PreparedNoteKinetics.h"
#include "ExactExp2Cache.h"
#include "VoiceExtensions.h"
#include "DriftFast.h"
#include "GinPackedCutoff0928.h"
#include <cstddef>
namespace infinity::gin0928::resident_bridge {
struct Lane {
    AnalogueEnvelope filter,amp;
    MusicalTail tail;
    VoiceFilterCoefficients coeff;
    AnalogueDrift drift;
    ExactExp2Cache cutoffCache;
    float env=0,smooth=0,cal=0,velocity=0,tuneA=0,tuneB=0;
    double life=0,noteSeconds=0,pitch=0,note=0,glide=0,glideStart=0,exponent=0,pitchRatio=1,rateA=0,rateB=0;
};
struct Frame {
    cutoff::Inputs c;
    std::array<AnalogueEnvelope::PreparedTimes,8> filterTimes,ampTimes;
    float tailSeconds[8],sustain[8],motion[8],motion25[8],pitchOffset[8];
    float ampCurves[3],filterCurves[3],filterS,driftSlew,signature,static25;
    double sr,glideSeconds,glideStep,concertPitch,bendRatio,tune1,tune2;
    DriftControls drift;
    std::array<float,2> board;
    int driftInterval,mode;
    unsigned released=0;
    bool stereo;
};
struct Output {
    float env,fc,pole,filterEnv;
    double g,noteSeconds,freq,rateA,rateB,ratioA,ratioB;
    int ampStage;
    bool tailActive;
};
// Placement of one trivial resident state group, reused for this tile only.
struct alignas(32) Workspace { std::byte storage[16384]; };
void begin(Workspace&,const Lane*) noexcept;
void step(Workspace&,const Frame&,Output*) noexcept;
void finish(Workspace&,Lane*) noexcept;
}

#pragma once
// Separate synth-hot transient state from the sample-only grain/diffusion
// buffers. They retain identical slot ownership; no saved parameter/state
// migration, no allocation or audio-quality changes.
#include "ExtendedEngine.h"
#include "SampleBlend.h"
#include "SampleFidelity.h"
#include "SampleDirectionFade.h"
#include "ExactExp2Cache.h"
#include "OscillatorPhaseBank.h"
#include "CircuitVoicing.h"
#include "SignatureVoicing.h"
#include "MusicalTail.h"
#include "VoiceExtensions.h"
#include "AnalogueResponse.h"
#include "AnalogueCircuit.h"
#include "ManualUnison.h"

namespace infinity {
struct InfinitySampleVoice {
        infinity::Granulator granular,granularRight;
        infinity::SampleCloud cloud;infinity::SamplePolish samplePolish;
        infinity::sampleread::FidelityLoop fidelityLoop;
};
    struct InfinityHotVoice {
        infinity::VoiceFilterCoefficients filterCoefficients;
        PreparedAnalogueSvf svf,svfCascade;
        std::array<infinity::LayerEnvelope,2> layerEnvelope;
        infinity::SecondaryFilter secondaryFilter;
        infinity::Envelope filterEnvelope;
        AnalogueEnvelope curvedAmp,curvedFilter,pitchEnvelope;
        infinity::MusicalTail musicalTail;
        VoiceCalibration calibration;
        double idleRateA=0,idleRateB=0,pitch=0,subPhase=0,weightPhase=0,lifePhase=0,noteSeconds=0;
        double cachedPitchExponent=1.e99,cachedPitchRatio=1;
        std::array<double,2> cachedLodRate{-1.,-1.},cachedBaseLod{};
        float cachedTimingExponent=std::numeric_limits<float>::infinity(),cachedTimingRatio=1;
        infinity::ExactExp2Cache cutoffRatio;
        std::array<float,2> priorWarpMod{},priorWarpAmount{},priorWarpSpread{};std::array<int,2> priorWarpMode{-1,-1};
        float subEnvelope=0,lastL=0,lastR=0,tailL=0,tailR=0,smoothFc=0;int declickRemaining=0,declickLength=1,retireRemaining=0,retireLength=1;
        int source = 0,sampleZone=-1,sampleLoopStart=0;
        double samplePosition = 0, sampleStep = 0;
        infinity::SampleDirectionFade sampleDirectionFade;
        double glideStart=0,glideProgress=1;
        int sampleStart = 0, sampleEnd = 0;
        bool sampleLoop = false,sampleFinished=false;
        int mappedLoopEnd=0;float mappedGain=1,mappedPan=0;
        float stereoSide=0.0f, noiseMemory=0.0f, airNoiseMemory=0.0f;
        std::array<float,4> pinkNoiseState{};
        double noisePosition=0,noiseVariation=1;
        float releaseStart=-1.0f;
        double dcInput[2]{},dcOutput[2]{};
        AnalogueDrift drift;
        std::array<double,3> lfoPhase{},lfoAge{};
        std::array<float,3> lfoMemory{};
        std::array<AnalogueLadder,2> ladder;
        std::array<AcidResonantFilter,2> acidFilter;

        uint32_t noiseState=1;
        infinity::CircuitVoicing voicing;
        infinity::SignatureVoice signature;
        int pressureFade=0,pressureLength=1;
        AnalogueColour colour,voltageColour;double filterSideState[2]{},filterSideCascade[2]{};
        infinity::OscillatorPhaseBank phaseA,phaseB;
        std::array<infinity::UnisonTopologyFade,2> unisonFades{};
        int idlePhaseSamples=0;
        double filterState[2]{}, filterCascade[2]{};
        unsigned sampleRevision = 0; bool active=false, released=false, decaying=false; int note=-1, channel=1; float velocity=0, env=0, cutoff=0; uint64_t age=0; };
static_assert(alignof(InfinityHotVoice)>=32);
}

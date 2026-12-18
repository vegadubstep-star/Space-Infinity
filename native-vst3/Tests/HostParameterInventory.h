#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/SpaceStackFx.h"
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

namespace hostinventory {
// Released synth mappings precede the native rack, followed by an append-only
// list of new host automation IDs. Do not derive this list from the layout under test.
inline int verify(SpaceInfinityProcessor& p) {
    constexpr int legacyCount=1248;
    constexpr const char* tailIds[]{
        "tranceArpEnabled","tranceArpPreset","tranceArpLatch","tranceArpClock",
        "tranceArpSwing","tranceArpSeed","tranceArpVariation","tranceArpNoteMode","tranceArpCustom",
        "echoShapeMode","echoLengthL","echoLengthR","echoLengthSyncL","echoLengthSyncR",
        "echoLengthLink","echoSoftness","sampleSemitone","grainSemitone","noiseAttackType","noisePitch",
        "lfoBendRange0","lfoBendRange1","lfoBendRange2","labVoiceStereo","softUnison","lowWeight",
        "samplePan","ensembleUnison","padEnvelopeRange","airHighPass","airPink",
        "sampleTune","samplePitchMod","signatureVoicing",
        // 0.9.26 append-only IDs; the released prefix above is unchanged.
        "filterKeyTrack","filter2Mode","filter2Cutoff","filter2Res",
        "osc1LayerEnv","osc1WarpLayer","osc1LayerAttack","osc1LayerDecay",
        "osc1LayerSustain","osc1LayerRelease","osc1DriftCents","osc1WarpEnvDepth",
        "osc2LayerEnv","osc2WarpLayer","osc2LayerAttack","osc2LayerDecay",
        "osc2LayerSustain","osc2LayerRelease","osc2DriftCents","osc2WarpEnvDepth",
        "freeMacro3",
        "freeMacroDepth3_0","freeMacroDepth3_1","freeMacroDepth3_2","freeMacroDepth3_3",
        "freeMacroDepth3_4","freeMacroDepth3_5","freeMacroDepth3_6","freeMacroDepth3_7",
        "freeMacroDepth3_8","freeMacroDepth3_9","freeMacroDepth3_10","freeMacroDepth3_11",
        "freeMacroDepth3_12","freeMacroDepth3_13","freeMacroDepth3_14","freeMacroDepth3_15",
        "bodyDensity"
    };
    constexpr int tailCount=int(sizeof(tailIds)/sizeof(tailIds[0]));
    static_assert(tailCount==72, "Released appended host inventory must remain complete");
    const int suiteEnd=legacyCount+p.suiteFx().parameterCount(), expected=suiteEnd+tailCount;
    const auto& parameters=p.getParameters();
    if(parameters.size()!=expected) {
        std::cerr<<"Host inventory: actual "<<parameters.size()<<", expected "<<expected
                 <<" ("<<legacyCount<<" legacy + "<<p.suiteFx().parameterCount()<<" rack + "<<tailCount<<" appended)\n";
        throw std::runtime_error("host parameter inventory count changed");
    }
    std::set<juce::String> seen;
    for(int i=0;i<expected;++i) {
        auto* a=dynamic_cast<juce::RangedAudioParameter*>(parameters[i]);
        if(!a||!seen.insert(a->paramID).second)
            throw std::runtime_error("host parameter ID duplicated or not ranged at index "+std::to_string(i));
        if(i>=legacyCount&&i<suiteEnd&&!a->paramID.startsWith("SS_"))
            throw std::runtime_error("native rack host parameter prefix changed");
        if(i>=suiteEnd&&a->paramID!=tailIds[i-suiteEnd])
            throw std::runtime_error("appended host parameter order changed at index "+std::to_string(i));
    }
    return expected;
}
}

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
        "sampleTune","samplePitchMod","signatureVoicing"
    };
    constexpr int tailCount=int(sizeof(tailIds)/sizeof(tailIds[0]));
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

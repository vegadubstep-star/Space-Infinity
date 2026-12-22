"""Insert diagnostic-only timing regions in a copy of candidate source.
The ordinary realtime comparison and packaged binary must not use this source.
Exact source anchors deliberately fail when implementation changes.
"""
import pathlib, sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
def rep(a,b):
    global s
    n=s.count(a)
    if n!=1: raise ValueError((a,n))
    s=s.replace(a,b)
rep('#include "PluginProcessor.h"','#include "PluginProcessor.h"\n#include "RealtimeComponentProfile.h"')
rep('void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){',
    'void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    namespace prof=infinity::rtprofile;prof::Region callbackProbe(prof::session.enabled,prof::Callback);')
rep('void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){',
    'void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    namespace prof=infinity::rtprofile;prof::Region renderProbe(prof::session.enabled,prof::Render);')
# Only the main voice loop has the unison ramp advance immediately after the loop entry.
rep('    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);\n        const float smoothedDetune=scalar.detune;\n        for(size_t osc=0;osc<unisonRateRamps.size();++osc)',
    '    for(int s=0;s<b.getNumSamples();++s){\n        const bool profileSample=prof::nextSample();prof::Region globalProbe(profileSample,prof::GlobalPrep);\n        const auto& scalar=scalarFrame.next(readScalarFrame);\n        const float smoothedDetune=scalar.detune;\n        for(size_t osc=0;osc<unisonRateRamps.size();++osc)')
rep('        for(size_t workSlot=0;workSlot<voiceWork.count;){','        globalProbe.stop();\n        for(size_t workSlot=0;workSlot<voiceWork.count;){\n            prof::Region voiceProbe(profileSample,prof::VoiceDispatch);')
rep('            if(localModulation&&!voiceSpecificLfos)voiceModulation=','            voiceProbe.mark(prof::VoiceMod);\n            if(localModulation&&!voiceSpecificLfos)voiceModulation=')
rep('            const float filterEnv=(upgraded','            voiceProbe.mark(prof::FilterControl);\n            const float filterEnv=(upgraded')
rep('            const float voiceDetune=','            voiceProbe.mark(prof::EnvelopePitch);\n            const float voiceDetune=')
rep('            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;',
    '            voiceProbe.mark(prof::SampleRead);\n            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;')
rep('            if(v.source==0||sampleLayer){\n            const auto driftRatios=',
    '            voiceProbe.mark(prof::SynthPrep);\n            if(v.source==0||sampleLayer){\n            const auto driftRatios=')
rep('            const float beforeA=raw,beforeSideA=rawSide;',
    '            voiceProbe.mark(prof::OscA);\n            const float beforeA=raw,beforeSideA=rawSide;')
rep('            const float beforeB=raw,beforeSideB=rawSide;',
    '            voiceProbe.mark(prof::OscB);\n            const float beforeB=raw,beforeSideB=rawSide;')
rep('            if(v.source==0&&melt>0&&voiceGain1>0.000001f',
    '            voiceProbe.mark(prof::MixerNoise);\n            if(v.source==0&&melt>0&&voiceGain1>0.000001f')
rep('            float filtered;\n            float filteredSide=0.0f;',
    '            voiceProbe.mark(prof::FilterDSP);\n            float filtered;\n            float filteredSide=0.0f;')
rep('            const float level=(1-ampVelocity','            voiceProbe.mark(prof::VcaColour);\n            const float level=(1-ampVelocity')
rep('        if(batchPost){\n            // Deferred stage','        if(batchPost){\n            prof::Region packetProbe(profileSample,prof::VcaColour);\n            // Deferred stage')
rep('        const float matched=studioFlow?filterLevelMatch.process','        prof::Region globalPostProbe(profileSample,prof::GlobalPost);\n        const float matched=studioFlow?filterLevelMatch.process')
rep('    configureWetEQ();\n    for(int position=0;position<9;++position)',
    '    prof::Region rackProbe(prof::session.enabled,prof::LegacyRack);\n    configureWetEQ();\n    for(int position=0;position<9;++position)')
p.write_text(s)

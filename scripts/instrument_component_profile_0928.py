"""Insert diagnostic-only timing regions in a copy of candidate source.
The ordinary realtime comparison and packaged binary must not use this source.
Exact source anchors deliberately fail when implementation changes.
"""
import pathlib, sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
def rep(a,b,expected=1):
    global s
    n=s.count(a)
    if n!=expected: raise ValueError((a,n,expected))
    s=s.replace(a,b)
rep('#include "PluginProcessor.h"','#include "PluginProcessor.h"\n#include "RealtimeComponentProfile.h"')
rep('void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){',
    'void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    namespace prof=infinity::rtprofile;prof::Region callbackProbe(prof::session.enabled,prof::Callback);')
rep('const infinity::renderdispatch::Snapshot& dispatch){',
    'const infinity::renderdispatch::Snapshot& dispatch){\n    namespace prof=infinity::rtprofile;prof::Region renderProbe(prof::session.enabled,prof::Render);')
# Only the main voice loop has the unison ramp advance immediately after the loop entry.
rep('    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);\n        const float smoothedDetune=scalar.detune;\n        for(size_t osc=0;osc<unisonRateRamps.size();++osc)',
    '    for(int s=0;s<b.getNumSamples();++s){\n        const bool profileSample=prof::nextSample();prof::Region globalProbe(profileSample,prof::GlobalPrep);\n        const auto& scalar=scalarFrame.next(readScalarFrame);\n        const float smoothedDetune=scalar.detune;\n        for(size_t osc=0;osc<unisonRateRamps.size();++osc)')
rep('        for(size_t workSlot=0;workSlot<voiceWork.count;){','        globalProbe.stop();\n        for(size_t workSlot=0;workSlot<voiceWork.count;){\n            prof::Region voiceProbe(profileSample,prof::VoiceDispatch);')
rep('            if(localModulation&&!voiceSpecificLfos)voiceModulation=','            voiceProbe.mark(prof::VoiceMod);\n            if(localModulation&&!voiceSpecificLfos)voiceModulation=')
rep('            const float filterEnv=(upgraded','            voiceProbe.mark(prof::FilterControl);\n            const float filterEnv=(upgraded')
rep('            const float voiceDetune=','            voiceProbe.mark(prof::EnvelopePitch);\n            const float voiceDetune=')
rep('            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;',
    '            voiceProbe.mark(prof::SampleRead);\n            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;')
rep('            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer){\n            const auto driftRatios=',
    '            voiceProbe.mark(prof::SynthPrep);\n            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer){\n            const auto driftRatios=')
rep('            const float beforeA=raw,beforeSideA=rawSide;',
    '            voiceProbe.mark(prof::OscA);\n            const float beforeA=raw,beforeSideA=rawSide;',2)
rep('            const float beforeB=raw,beforeSideB=rawSide;',
    '            voiceProbe.mark(prof::OscB);\n            const float beforeB=raw,beforeSideB=rawSide;',2)
# In the x64 split continuation, measure the actual helper region. ARM retains
# the original inline path and uses the same mark at the equivalent point.
rep('const auto finishNote=[&](size_t voiceSlot,Voice& v,NotePostData data,const auto& movingModulation){',
    'const auto finishNote=[&](size_t voiceSlot,Voice& v,NotePostData data,const auto& movingModulation,bool profileSample){\n            prof::Region voiceProbe(profileSample,prof::MixerNoise);')
rep('voiceRes,voiceOnePole,voiceG},movingModulation);',
    'voiceRes,voiceOnePole,voiceG},movingModulation,profileSample);')
rep('            finishNote(voiceSlot,v,',
    '            voiceProbe.stop();\n            finishNote(voiceSlot,v,')
rep('finishNote(item.slot,voices[item.slot],item.post,sharedMovingModulation);',
    'finishNote(item.slot,voices[item.slot],item.post,sharedMovingModulation,profileSample);')
# Packet timing is not counted per pending voice. Include its oscillator
# continuation, if a future diagnostic harness explicitly enables mode 4.
rep('                for(size_t osc=0;osc<2;++osc){\n                    alignas(32) double rates',
    '                for(size_t osc=0;osc<2;++osc){\n                    prof::Region oscPacketProbe(profileSample,osc==0?prof::OscA:prof::OscB);\n                    alignas(32) double rates')
rep('            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt>0&&voiceGain1>0.000001f',
    '            voiceProbe.mark(prof::MixerNoise);\n            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt>0&&voiceGain1>0.000001f',2)
rep('            float filtered;\n            float filteredSide=0.0f;',
    '            voiceProbe.mark(prof::FilterDSP);\n            float filtered;\n            float filteredSide=0.0f;',2)
rep('const auto finishNoteAfterFilter=[&](size_t voiceSlot,Voice& v,const NotePostData& data,float filtered,float filteredSide,const auto& movingModulation){',
    'const auto finishNoteAfterFilter=[&](size_t voiceSlot,Voice& v,const NotePostData& data,float filtered,float filteredSide,const auto& movingModulation,bool profileSample){\n            prof::Region postProbe(profileSample,prof::VcaColour);')
rep('finishNoteAfterFilter(voiceSlot,v,data,filtered,filteredSide,movingModulation);',
    'voiceProbe.stop();\n            finishNoteAfterFilter(voiceSlot,v,data,filtered,filteredSide,movingModulation,profileSample);')
rep('frame.audio[2*slot],frame.audio[2*slot+1],sharedMovingModulation);',
    'frame.audio[2*slot],frame.audio[2*slot+1],sharedMovingModulation,profileSample);')
rep('            infinity::filterbank::vector(*filterBank,frame,filterMode,signatureCoefficients);',
    '            {prof::Region filterPacketProbe(profileSample,prof::FilterDSP);infinity::filterbank::vector(*filterBank,frame,filterMode,signatureCoefficients);}')
a='            const float level=(1-ampVelocity'
assert s.count(a)==2
i=s.rfind(a)
s=s[:i]+'            voiceProbe.mark(prof::VcaColour);\n'+s[i:]

rep('        if(batchPost){\n            // Deferred stage','        if(batchPost){\n            prof::Region packetProbe(profileSample,prof::VcaColour);\n            // Deferred stage')
rep('        const float matched=studioFlow?filterLevelMatch.process','        prof::Region globalPostProbe(profileSample,prof::GlobalPost);\n        const float matched=studioFlow?filterLevelMatch.process')
rep('    configureWetEQ();\n    for(int position=0;position<9;++position)',
    '    prof::Region rackProbe(prof::session.enabled,prof::LegacyRack);\n    configureWetEQ();\n    for(int position=0;position<9;++position)')
p.write_text(s)

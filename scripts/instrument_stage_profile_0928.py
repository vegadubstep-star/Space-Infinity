"""Inject QA-only sampled stage clocks into an exact source checkout.
No production source or saved parameters changed. Never use profiled wall
times as the uninstrumented acceptance gate. Every replacement is checked.
"""
from pathlib import Path
root=Path("native-vst3")
src=root/"Source/PluginProcessor.cpp"
test=root/"Tests/RealtimeStress0928.h"
header=root/"Source/QaStageProfile0928.h"
header.write_text(r'''#pragma once
#include <array>
#include <chrono>
#include <cstdint>
namespace infinity::qaStage {
enum Stage { HostTotal, RenderSetup, SampleLoop, RenderAfter,
 GlobalControl, VoiceLoop, NoteSetup, Source, Stack, MixerColour,
 Filter, Vca, DeferredPost, GlobalOutput, NoteControls, FilterEnvelope, Cutoff, VoiceMix, AmpEnvelope, SourcePitch, SourceScanSub, SourceModulator, SourceStacksRouting, Count };
inline constexpr const char* names[]{"host_total","render_setup","sample_loop","render_after",
 "global_control","voice_loop","note_setup","source","stack_nested","mixer_colour",
 "filter","vca","deferred_post","global_output","note_controls","filter_envelope","cutoff","voice_mix","amp_envelope","source_pitch","source_scan_sub","source_modulator","source_stacks_routing"};
enum Route { CompactUniform, CompactHeterogeneous, CompactFour, CompactScalar, CompactOther, LegacySparse, LegacySaw16, LegacySawContiguous, LegacyPulse16, LegacyPulseContiguous, LegacyAdjacentTable, LegacyTableContiguous, LegacyDynamicVector, LegacyWarpFm, LegacyWarpMirror, LegacyWarpPwm, LegacyWarpSubFm, LegacyDynamicScalar, LegacyWarpScalar, RouteCount };
inline constexpr const char* routeNames[]{"compact_uniform","compact_heterogeneous","compact_four","compact_scalar","compact_other","legacy_sparse","legacy_saw16","legacy_saw_contiguous","legacy_pulse16","legacy_pulse_contiguous","legacy_adjacent_table","legacy_table_contiguous","legacy_dynamic_vector","legacy_warp_fm","legacy_warp_mirror","legacy_warp_pwm","legacy_warp_subfm","legacy_dynamic_scalar","legacy_warp_scalar"};
struct Record {
 std::array<uint64_t,Count> ns{}, calls{};
 std::array<uint64_t,RouteCount> routes{};
 int mode=0,offset=0;
};
inline thread_local Record record{};
inline void begin(int mode,int offset) noexcept {record={};record.mode=mode;record.offset=offset;}
inline bool enabled() noexcept {return record.mode!=0;}
inline bool sampled(int frame) noexcept {return (record.mode==2||record.mode==3)&&(frame&15)==record.offset;}
inline void route(bool sampled,Route r) noexcept {if(sampled&&record.mode==3)++record.routes[r];}
struct Cursor {
 using Clock=std::chrono::steady_clock;
 bool active;
 Stage stage;
 Clock::time_point start;
 Cursor(bool a,Stage s) noexcept:active(a),stage(s),start(a?Clock::now():Clock::time_point{}){}
 void next(Stage s) noexcept {
  if(active){const auto now=Clock::now();record.ns[stage]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-start).count());++record.calls[stage];start=now;}
  stage=s;
 }
 void detail(Stage s) noexcept {if(record.mode==3)next(s);}
 ~Cursor() noexcept {next(stage);}
};
}
''')
def once(s,old,new):
 if s.count(old)!=1: raise ValueError(f"expected exactly one match ({s.count(old)}): {old[:100]!r}")
 return s.replace(old,new,1)
s=src.read_text(encoding='utf-8')
s='#include "QaStageProfile0928.h"\n'+s
s=once(s,'void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){','void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    infinity::qaStage::Cursor qaHost(infinity::qaStage::enabled(),infinity::qaStage::HostTotal);')
s=once(s,'void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){','void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    infinity::qaStage::Cursor qaRender(infinity::qaStage::enabled(),infinity::qaStage::RenderSetup);')
s=once(s,'    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);','    qaRender.next(infinity::qaStage::SampleLoop);\n    for(int s=0;s<b.getNumSamples();++s){\n        const bool qaFrame=infinity::qaStage::sampled(s);\n        infinity::qaStage::Cursor qaSample(qaFrame,infinity::qaStage::GlobalControl);\n        const auto& scalar=scalarFrame.next(readScalarFrame);')
s=once(s,'        for(size_t workSlot=0;workSlot<voiceWork.count;){','        qaSample.next(infinity::qaStage::VoiceLoop);\n        for(size_t workSlot=0;workSlot<voiceWork.count;){\n            infinity::qaStage::Cursor qaVoice(qaFrame,infinity::qaStage::NoteSetup);')
s=once(s,'            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;','            qaVoice.next(infinity::qaStage::Source);\n            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;')
s=once(s,'                auto& phase=phaseBank.main();auto extras=phaseBank.extras();','                infinity::qaStage::Cursor qaStack(qaFrame,infinity::qaStage::Stack);\n                auto& phase=phaseBank.main();auto extras=phaseBank.extras();')
s=once(s,'            if(v.source==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f){','            qaVoice.next(infinity::qaStage::MixerColour);\n            if(v.source==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f){')
s=once(s,'            float filtered;\n            float filteredSide=0.0f;','            qaVoice.next(infinity::qaStage::Filter);\n            float filtered;\n            float filteredSide=0.0f;')
s=once(s,'            const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*','            qaVoice.next(infinity::qaStage::Vca);\n            const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*')
s=once(s,'#if defined(__x86_64__) || defined(_M_X64)\n        if(batchPost){\n            // Deferred stage','        qaSample.next(infinity::qaStage::DeferredPost);\n#if defined(__x86_64__) || defined(_M_X64)\n        if(batchPost){\n            // Deferred stage')
s=once(s,'        const float matched=studioFlow?filterLevelMatch.process','        qaSample.next(infinity::qaStage::GlobalOutput);\n        const float matched=studioFlow?filterLevelMatch.process')
s=once(s,'    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase[lfo].store','    qaRender.next(infinity::qaStage::RenderAfter);\n    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase[lfo].store')
s=once(s,'            const float voiceSubLevel=','            qaVoice.detail(infinity::qaStage::NoteControls);\n            const float voiceSubLevel=')
s=once(s,'            const auto& kinetics=','            qaVoice.detail(infinity::qaStage::FilterEnvelope);\n            const auto& kinetics=')
s=once(s,'            v.lifePhase+=1.7/sr;','            qaVoice.detail(infinity::qaStage::Cutoff);\n            v.lifePhase+=1.7/sr;')
s=once(s,'            const float voiceRes=','            qaVoice.detail(infinity::qaStage::VoiceMix);\n            const float voiceRes=')
s=once(s,'            if(v.released&&declick&&(v.musicalTail.active','            qaVoice.detail(infinity::qaStage::AmpEnvelope);\n            if(v.released&&declick&&(v.musicalTail.active')
s=once(s,'            const auto driftRatios=','            qaVoice.detail(infinity::qaStage::SourcePitch);\n            const auto driftRatios=')
s=once(s,'            const float scanA=sharedScan?','            qaVoice.detail(infinity::qaStage::SourceScanSub);\n            const float scanA=sharedScan?')
s=once(s,'            v.idleRateA=freq*tune1*driftA/sr;','            qaVoice.detail(infinity::qaStage::SourceModulator);\n            v.idleRateA=freq*tune1*driftA/sr;')
s=once(s,'            stack(v.phaseA,','            qaVoice.detail(infinity::qaStage::SourceStacksRouting);\n            stack(v.phaseA,')
s=once(s,'                                infinity::compactmip::renderWide(compactFrame,','                                infinity::qaStage::route(qaFrame,tier>=0?infinity::qaStage::CompactUniform:infinity::qaStage::CompactHeterogeneous);\n                                infinity::compactmip::renderWide(compactFrame,')
s=once(s,'                                infinity::compactmip::renderPositiveStack16Avx2(compactFrame,','                                infinity::qaStage::route(qaFrame,infinity::qaStage::CompactFour);\n                                infinity::compactmip::renderPositiveStack16Avx2(compactFrame,')
s=once(s,'                    const auto renderTap=[&](size_t tap,double& position){\n                        const double increment=rate*rates[tap]*(1.0+detuneOffset*geometry.spread[tap]);','                    infinity::qaStage::route(qaFrame,infinity::qaStage::CompactScalar);\n                    const auto renderTap=[&](size_t tap,double& position){\n                        const double increment=rate*rates[tap]*(1.0+detuneOffset*geometry.spread[tap]);')
s=once(s,'                if(compactFrame&&sharedUnison&&count>1){','                if(compactFrame&&!(sharedUnison&&count>1))infinity::qaStage::route(qaFrame,infinity::qaStage::CompactOther);\n                if(compactFrame&&sharedUnison&&count>1){')
s=once(s,'                    sparseOscWork.render(','                    if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacySparse);\n                    sparseOscWork.render(')
s=once(s,'                        infinity::renderPositiveSaw16(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacySaw16);\n                        infinity::renderPositiveSaw16(')
s=once(s,'                        infinity::renderSawContiguous(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacySawContiguous);\n                        infinity::renderSawContiguous(')
s=once(s,'                        infinity::renderPositivePulse16(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyPulse16);\n                        infinity::renderPositivePulse16(')
s=once(s,'                        infinity::renderPulseContiguous(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyPulseContiguous);\n                        infinity::renderPulseContiguous(')
s=once(s,'                        infinity::renderAdjacentTable16(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyAdjacentTable);\n                        infinity::renderAdjacentTable16(')
s=once(s,'                        infinity::renderTableContiguous(','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyTableContiguous);\n                        infinity::renderTableContiguous(')
s=once(s,'                    infinity::renderDynamicBuiltinStack(','                    if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyDynamicScalar);\n                    infinity::renderDynamicBuiltinStack(')
s=once(s,'                    infinity::renderWarpedBuiltinStack(','                    if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyWarpScalar);\n                    infinity::renderWarpedBuiltinStack(')
s=once(s,'                        if(diagnosticCountLegacyLod&&diagnosticGuardedLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[0];','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,infinity::qaStage::LegacyDynamicVector);\n                        if(diagnosticCountLegacyLod&&diagnosticGuardedLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[0];')
s=once(s,'                        if(diagnosticCountLegacyLod&&diagnosticGuardedLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[size_t(warp)];','                        if(renderOversampling==4)infinity::qaStage::route(qaFrame,static_cast<infinity::qaStage::Route>(infinity::qaStage::LegacyWarpFm+warp-1));\n                        if(diagnosticCountLegacyLod&&diagnosticGuardedLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[size_t(warp)];')
src.write_text(s,encoding='utf-8')
s=test.read_text(encoding='utf-8')
s=once(s,'#include "../Source/PluginProcessor.h"','#include "../Source/PluginProcessor.h"\n#include "../Source/QaStageProfile0928.h"')
s=once(s,'    auto set=[&](const juce::String& id,float value){','    const int qaStageMode=std::getenv("INFINITY_STAGE_PROFILE")?std::atoi(std::getenv("INFINITY_STAGE_PROFILE")):0;\n    auto set=[&](const juce::String& id,float value){')
s=once(s,'        std::vector<CallbackTrace> traces;if(trace)traces.reserve(size_t(blocks));','        std::vector<CallbackTrace> traces;if(trace)traces.reserve(size_t(blocks));\n        std::vector<infinity::qaStage::Record> qaRows;if(qaStageMode)qaRows.reserve(size_t(blocks));')
s=once(s,'            const auto begin=std::chrono::steady_clock::now();{rtalloc::Scope allocationScope(allocationCounts);p->processBlock(audio,midi);}','            infinity::qaStage::begin(qaStageMode,i&15);\n            const auto begin=std::chrono::steady_clock::now();{rtalloc::Scope allocationScope(allocationCounts);p->processBlock(audio,midi);}')
s=once(s,'            const double cpuMs=cpuBegin>=0&&cpuEnd>=cpuBegin?cpuEnd-cpuBegin:-1.;\n            times.push_back(ms);if(ms>deadline)++misses;','            const double cpuMs=cpuBegin>=0&&cpuEnd>=cpuBegin?cpuEnd-cpuBegin:-1.;\n            if(qaStageMode)qaRows.push_back(infinity::qaStage::record);\n            times.push_back(ms);if(ms>deadline)++misses;')
s=once(s,'            if(!log)throw std::runtime_error("callback trace write");','''            if(!log)throw std::runtime_error("callback trace write");
            if(qaStageMode){
                if(qaRows.size()!=traces.size())throw std::runtime_error("stage row mismatch");
                auto stageFile=traceFile.getSiblingFile("stage-"+traceFile.getFileName());
                std::ofstream stageLog(stageFile.getFullPathName().toStdString());
                stageLog<<"index,active,released,midi_events,wall_ms,deadline_ms,thread_cycles";
                for(auto name:infinity::qaStage::names)stageLog<<','<<name<<"_ns,"<<name<<"_calls";
                for(auto name:infinity::qaStage::routeNames)stageLog<<','<<name<<"_route_calls";
                stageLog<<'\\n';
                for(size_t n=0;n<qaRows.size();++n){
                    const auto& c=traces[n];const auto& q=qaRows[n];
                    stageLog<<c.index<<','<<c.active<<','<<c.released<<','<<c.eventCount<<','<<c.milliseconds<<','<<deadline<<','<<c.threadCycles;
                    for(int k=0;k<infinity::qaStage::Count;++k)stageLog<<','<<q.ns[size_t(k)]<<','<<q.calls[size_t(k)];
                    for(auto count:q.routes)stageLog<<','<<count;
                    stageLog<<'\\n';
                }
                if(!stageLog)throw std::runtime_error("stage profile write");
            }''')
test.write_text(s,encoding='utf-8')
print("All stage profile instrumentation anchors verified.")


"""Inject clean-warp QA-only sampled clocks after the F dependency injection.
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
 Filter, Vca, DeferredPost, GlobalOutput, NoteControls, FilterEnvelope, Cutoff, VoiceMix, AmpEnvelope, SourcePitch, SourceScanSub, SourceModulator, SourceStacksRouting, WarpPrepared, WarpPhase, WarpLookup, WarpMix, Count };
inline constexpr const char* names[]{"host_total","render_setup","sample_loop","render_after",
 "global_control","voice_loop","note_setup","source","stack_nested","mixer_colour",
 "filter","vca","deferred_post","global_output","note_controls","filter_envelope","cutoff","voice_mix","amp_envelope","source_pitch","source_scan_sub","source_modulator","source_stacks_routing","warp_prepared_nested","warp_phase_nested","warp_lookup_nested","warp_mix_nested"};
enum Route { CleanMirror16, CleanPwm16, CleanScalar, WarpDisjointGroup, WarpOverlapGroup, RouteCount };
inline constexpr const char* routeNames[]{"clean_mirror16","clean_pwm16","clean_scalar","warp_disjoint_group","warp_overlap_group"};
struct Record {
 std::array<uint64_t,Count> ns{}, calls{};
 std::array<uint64_t,RouteCount> routes{};
 uint64_t hostChunks=0,renderedFrames=0,sampledFrames=0;
 int mode=0,offset=0;
};
inline thread_local Record record{};
inline thread_local bool warpSample=false;
inline void begin(int mode,int offset) noexcept {record={};record.mode=mode;record.offset=offset;}
inline bool enabled() noexcept {return record.mode!=0;}
inline bool sampled(int frame) noexcept {return (record.mode==2||record.mode==3||record.mode==4)&&(frame&15)==record.offset;}
inline void route(bool sampled,Route r) noexcept {if(sampled&&record.mode>=3)++record.routes[r];}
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
 void detail(Stage s) noexcept {if(record.mode>=3)next(s);}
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
s=once(s,'        hostChunkSeconds=double(offset)*renderOversampling/sr;renderBlock(high,highRateMidi);','        if(infinity::qaStage::enabled())++infinity::qaStage::record.hostChunks;\n        hostChunkSeconds=double(offset)*renderOversampling/sr;renderBlock(high,highRateMidi);')
s=once(s,'void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){','void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){\n    infinity::qaStage::Cursor qaRender(infinity::qaStage::enabled(),infinity::qaStage::RenderSetup);\n    if(infinity::qaStage::enabled())infinity::qaStage::record.renderedFrames+=uint64_t(b.getNumSamples());')
s=once(s,'    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);','    qaRender.next(infinity::qaStage::SampleLoop);\n    for(int s=0;s<b.getNumSamples();++s){\n        const bool qaFrame=infinity::qaStage::sampled(s);\n        if(qaFrame)++infinity::qaStage::record.sampledFrames;\n        infinity::qaStage::Cursor qaSample(qaFrame,infinity::qaStage::GlobalControl);\n        const auto& scalar=scalarFrame.next(readScalarFrame);')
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

# Only the injected clean warp route: classify and pass sampling state.
s=once(s,'                    warpprobe::render(phaseBank.data(),','''                    infinity::qaStage::route(qaFrame,warp==2?infinity::qaStage::CleanMirror16:infinity::qaStage::CleanPwm16);
                    infinity::qaStage::warpSample=qaFrame;
                    warpprobe::render(phaseBank.data(),''')
s=once(s,'                        rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);','''                        rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);
                    infinity::qaStage::warpSample=false;''')
s=once(s,'                        if(probeWarp)return warpprobe::sample(warp,tapAmount,tapPhase,increment);','''                        if(probeWarp){infinity::qaStage::route(qaFrame,infinity::qaStage::CleanScalar);return warpprobe::sample(warp,tapAmount,tapPhase,increment);}''')
# Extra inner clocks only mode 4; count branch geometry without dropping events.
probe=root/"Source/WarpProbe.cpp"
w=probe.read_text(encoding='utf-8')
w='#include "QaStageProfile0928.h"\n'+w
w=once(w,'    if(count)++vectorCalls[mode==3];','''    if(count)++vectorCalls[mode==3];
    const bool detail=infinity::qaStage::warpSample&&infinity::qaStage::record.mode==4;
    infinity::qaStage::Cursor warpCursor(detail,infinity::qaStage::WarpPrepared);''')
w=once(w,'    for(int i=0;i<16;i+=4){','''    for(int i=0;i<16;i+=4){
        warpCursor.next(infinity::qaStage::WarpPhase);''')
w=once(w,'        _mm256_storeu_pd(ph+i,p);alignas(16)float x[4];','''        _mm256_storeu_pd(ph+i,p);alignas(16)float x[4];
        if(detail){
            const auto ext=_mm256_mul_pd(step,_mm256_set1_pd(warpstudy::Ramp::radius));
            const bool disjoint=_mm256_movemask_pd(_mm256_cmp_pd(ext,_mm256_set1_pd(.5),_CMP_LE_OQ))==15;
            infinity::qaStage::route(true,disjoint?infinity::qaStage::WarpDisjointGroup:infinity::qaStage::WarpOverlapGroup);
        }
        warpCursor.next(infinity::qaStage::WarpLookup);''')
w=once(w,'        for(int k=0;k<4;++k){const float gain=level*w[i+k];','''        warpCursor.next(infinity::qaStage::WarpMix);
        for(int k=0;k<4;++k){const float gain=level*w[i+k];''')
probe.write_text(w,encoding='utf-8')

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
                stageLog<<"index,active,released,midi_events,wall_ms,deadline_ms,thread_cycles,host_chunks,rendered_frames,sampled_frames";
                for(auto name:infinity::qaStage::names)stageLog<<','<<name<<"_ns,"<<name<<"_calls";
                for(auto name:infinity::qaStage::routeNames)stageLog<<','<<name<<"_route_calls";
                stageLog<<'\\n';
                for(size_t n=0;n<qaRows.size();++n){
                    const auto& c=traces[n];const auto& q=qaRows[n];
                    stageLog<<c.index<<','<<c.active<<','<<c.released<<','<<c.eventCount<<','<<c.milliseconds<<','<<deadline<<','<<c.threadCycles<<','<<q.hostChunks<<','<<q.renderedFrames<<','<<q.sampledFrames;
                    for(int k=0;k<infinity::qaStage::Count;++k)stageLog<<','<<q.ns[size_t(k)]<<','<<q.calls[size_t(k)];
                    for(auto count:q.routes)stageLog<<','<<count;
                    stageLog<<'\\n';
                }
                if(!stageLog)throw std::runtime_error("stage profile write");
            }''')
test.write_text(s,encoding='utf-8')
print("All stage profile instrumentation anchors verified.")



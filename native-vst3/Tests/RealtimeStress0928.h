#pragma once
#include "../Source/PluginProcessor.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <fstream>
#include <iomanip>
#include <future>
#include <thread>
#include <atomic>
#if defined(__APPLE__)
#include <time.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace realtime0928 {
// CPU time on the benchmark thread (Mac only). Wall-clock misses remain the
// required release criterion, even if another process preempted the runner.
inline double callbackThreadCpuMs() noexcept {
#if defined(__APPLE__) && defined(CLOCK_THREAD_CPUTIME_ID)
    struct timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0)return 1000.*double(t.tv_sec)+double(t.tv_nsec)*1.e-6;
#endif
    return -1.;
}
// Windows reports scheduled-thread cycles (not elapsed milliseconds). Keep
// these raw, as varying clock frequencies make a conversion unreliable.
inline int64_t callbackThreadCycles() noexcept {
#if defined(_WIN32)
    ULONG64 cycles=0;
    if(QueryThreadCycleTime(GetCurrentThread(),&cycles))return static_cast<int64_t>(cycles);
#endif
    return -1;
}
inline int run(const juce::File& out,int rateMultiplier=4,bool rateArchitecture=false){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-RT-0928",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();out.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
    p->useRateArchitectureForTesting(rateMultiplier);
    const bool nativeEdgeExperiment=rateArchitecture&&std::getenv("INFINITY_EDGE_EXPERIMENT")!=nullptr;
    p->useNativeEdgeQualityForTesting(nativeEdgeExperiment&&rateMultiplier==1&&std::getenv("INFINITY_EDGE_HQ")!=nullptr);
    p->useRawTriangleSlopeForTesting(std::getenv("INFINITY_RAW_TRIANGLE_PREVIOUS")==nullptr);
    p->useRawTriangleVectorForTesting(std::getenv("INFINITY_TRIANGLE_VECTOR_PREVIOUS")==nullptr);
    p->usePreparedNativeEdgeForTesting(std::getenv("INFINITY_EDGE_PREVIOUS")==nullptr);
    p->useCompactWideForTesting(std::getenv("INFINITY_COMPACT_WIDE_PREVIOUS")==nullptr);
    p->useCompactMixedForTesting(std::getenv("INFINITY_COMPACT_MIXED_PREVIOUS")==nullptr);
    p->useNoteDependenciesForTesting(std::getenv("INFINITY_NOTE_DEPENDENCIES_PREVIOUS")==nullptr);
    p->useAttackDependencyForTesting(std::getenv("INFINITY_ATTACK_DEPENDENCY_PREVIOUS")==nullptr);
    p->useGuardedLegacyLodForTesting(rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_GUARDED_LEGACY_LOD")!=nullptr);
    p->useLegacyDependenciesForTesting(rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_LEGACY_DEPENDENCIES")!=nullptr);
    const bool countLegacyDependencies=rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_COUNT_LEGACY_DEPENDENCIES")!=nullptr;
    p->countLegacyDependenciesForTesting(countLegacyDependencies);
    std::ofstream legacyDependenciesRoutes;
    if(countLegacyDependencies){legacyDependenciesRoutes.open(out.getChildFile("legacy-dependencies-routes.csv").getFullPathName().toStdString());legacyDependenciesRoutes<<"scenario,wave,shared_frames,local_cutoff_frames,prepared_note_visits,cutoff_cohort_hits\n";}
    const bool countGuardedLegacy=rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_COUNT_GUARDED_LEGACY_LOD")!=nullptr;
    p->countGuardedLegacyLodForTesting(countGuardedLegacy);
    std::ofstream guardedRoutes;
    if(countGuardedLegacy){guardedRoutes.open(out.getChildFile("guarded-routes.csv").getFullPathName().toStdString());guardedRoutes<<"scenario,wave,plain,fm,mirror,pwm,subfm\n";}
    p->useCompactVectorForTesting(std::getenv("INFINITY_COMPACT_VECTOR_PREVIOUS")==nullptr);
    p->useCompactNativeMipForTesting(nativeEdgeExperiment&&rateMultiplier==1&&std::getenv("INFINITY_COMPACT_MIP")!=nullptr);
    p->useAdjacentNativeEdgeForTesting(std::getenv("INFINITY_EDGE_LOOKUP_PREVIOUS")==nullptr);
    auto set=[&](const juce::String& id,float value){
        auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());
        par->setValueNotifyingHost(par->convertTo0to1(value));
    };
    const auto fixture=folder.getChildFile("sample-fixture.wav");
    {juce::AudioBuffer<float> data(2,27119);for(int i=0;i<data.getNumSamples();++i){data.setSample(0,i,.15f*std::sin(.045f*i)+.05f);data.setSample(1,i,.13f*std::sin(.041f*i)-.03f);}
     auto stream=fixture.createOutputStream();juce::WavAudioFormat fmt;std::unique_ptr<juce::AudioFormatWriter> w;
     if(stream){w.reset(fmt.createWriterFor(stream.get(),48000,2,24,{},0));if(w)stream.release();}
     if(!w||!w->writeFromAudioSampleBuffer(data,0,data.getNumSamples()))throw std::runtime_error("sample fixture");
    }
    auto setup=[&](int voices,int wave,float detune){
        p->loadPreset(0);p->suiteFx().reset();
        for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife"})set(id,0);
        for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
        set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
        set("wave",float(wave));set("osc2Wave",float(wave==0?0:wave==37?3:1));
        set("osc1Unison",float(voices));set("osc2Unison",float(voices));
        set("osc1Detune",detune);set("osc2Detune",detune);set("osc1Width",.9f);set("osc2Width",.9f);
        set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
        set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("filterEnvAmount",0);set("ampVelocity",0);
        for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
    };
    std::ofstream csv(out.getChildFile("callbacks.csv").getFullPathName().toStdString());
    csv<<"rate,block,voices,notes,scenario,wave,detune,mean_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms,deadline_ms,p999_slack_ms,worst_slack_ms,misses,callbacks,rms,peak,correlation,max_step,peak_active,peak_released,final_active,final_released,new_calls,new_bytes,delete_calls\n";
    std::ofstream tailCsv(out.getChildFile("tail-windows.csv").getFullPathName().toStdString());
    tailCsv<<"rate,block,voices,notes,wave,window,callbacks,mean_ms,p99_ms,max_ms,deadline_ms,misses,min_active,max_active,max_released,rms\n";
    const int chord[]{48,51,55,58,60,63,67,70,36,43,72,74,75,79,82,84};
    unsigned traceOrdinal=0;
    auto measure=[&](int rate,int block,int voices,int notes,int scenario,int wave,float detune,bool audioFile){
        setup(voices,wave<0?0:wave,detune);
        const bool overlap=scenario==23||scenario==37||scenario==38||scenario==39||scenario==40||scenario==41||scenario==42||scenario==43||scenario==44||scenario==45;
        p->useAdaptiveReleaseBudgetForTesting(scenario!=13&&scenario!=20&&!overlap&&scenario!=32);
        if(wave<0){if(p->importSample(fixture,true).failed())throw std::runtime_error("sample import");set("sampleLoop",wave==-1?1.f:0.f);set("sampleLoopFade",0);set("sampleReverse",scenario==2?1.f:0.f);set("declickEnabled",1);}
        // Additional sample click diagnostics; no change to the original
        // four archived fixtures or production controls. Explicitly exercise
        // the accurate sample playback mode with nonzero trimmed endpoints.
        if(wave<0&&((scenario>=29&&scenario<=32)||scenario==35||scenario==36)){
            set("sampleFidelity",1);set("sampleStart",.13f);set("sampleEnd",.85f);
            set("sampleReverse",scenario==30?1.f:0.f);
            set("sampleLoop",scenario>=31?1.f:wave==-1?1.f:0.f);
            set("sampleLoopFade",0);set("attack",.001f);
            set("release",scenario==32?.6f:.035f);
            set("sampleGain",scenario==32||scenario==36?-24.f:-6.f);
            if(scenario==36){set("sampleOscEnabled",1);set("sampleGain",-18.f);set("osc2Enabled",1);set("osc2Wave",0);set("mix",.5f);}
        }
        // Supplementary tests explicitly choose one independent stress axis.
        if(wave>=0){
            if(scenario==3){set("osc1Warp",1);set("osc1WarpAmount",.4f);}
            if(scenario==4){set("osc1Warp",wave==1?3.f:2.f);set("osc1WarpAmount",.55f);}
            if(scenario==5){set("reverbEnabled",1);set("reverb",.35f);set("chorusEnabled",1);set("chorus",.3f);}
            if(scenario==6){set("attack",.16f);set("release",1.f);set("padEnvelopeRange",1);}
            if(scenario==7){set("osc2Enabled",0);set("mix",0);}
            if(scenario==8){set("osc1Enabled",0);set("mix",1);}
            if(scenario==9){set("osc1Enabled",0);set("osc2Enabled",0);set("subEnabled",1);set("subLevel",.6f);}
            if(scenario==10){set("osc1Enabled",0);set("osc2Enabled",0);set("noiseLevel",.25f);}
            if(scenario==11){set("routeA",0);set("routeB",0);}
            if(scenario==12){set("signatureVoicing",0);set("analogueCharacter",0);set("engineMode",1);}
            if(scenario==14){for(int lfo=0;lfo<3;++lfo){set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),1);set(SpaceInfinityProcessor::lfoParameterId(lfo,"CurveEnabled"),1);}}
            if(scenario==15){set("tranceArpEnabled",1);set("tranceArpCustom",1);for(int i=0;i<16;++i){set("stepOn"+juce::String(i),1);set("stepVelocity"+juce::String(i),.8f);set("stepPitch"+juce::String(i),0);}}
            if(scenario==16){set("tranceArpEnabled",1);for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),1);
                const int target=p->flexibleTargetIndex("cutoff");if(target<0)throw std::runtime_error("flexible cutoff target");
                p->assignFlexibleMacro(0,0,target);set("freeMacro0",.2f);set(SpaceInfinityProcessor::flexibleDepthId(0,0),.15f);}
            if(scenario==17){set("wavetableScan",.35f);set("osc2Wave",38);set("independentWTPos",1);set("osc2WTPos",.67f);}
            if(scenario==18)set("osc2Wave",2); // explicit Pulse (0 means Follow A)
            if(scenario==19)set("osc2Wave",3); // explicit Sine
            if(overlap){set("attack",.025f);set("release",.9f);set("osc2Wave",0);}
            if(scenario==37||scenario==38||scenario==39||scenario==40){set("masterOctave",1);if(scenario!=37)set("cleanVCO",0);}
            if(scenario==40||scenario==41||scenario==42||scenario==43){
                for(int src=4;src<8;++src)for(int slot=0;slot<3;++slot){
                    set("modRoute"+juce::String(src)+"_"+juce::String(slot),0);
                    set("modDepth"+juce::String(src)+"_"+juce::String(slot),0);
                }
                set(SpaceInfinityProcessor::lfoParameterId(0,"Enabled"),1);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Mode"),1);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Mono"),0);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Sync"),0);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Speed"),.7f);
                set("modRoute4_0",2);set("modDepth4_0",.14f);
                if(scenario==41||scenario==42||scenario==43){
                    set("wave",37);set("osc2Wave",38);set("independentWTPos",1);
                    set("wavetableScan",.35f);set("osc2WTPos",.67f);
                    set("modRoute4_1",23);set("modDepth4_1",.14f);
                    if(scenario>=42){set("modRoute4_2",4);set("modDepth4_2",.25f);}
                    if(scenario==43){set(SpaceInfinityProcessor::lfoParameterId(1,"Enabled"),1);set(SpaceInfinityProcessor::lfoParameterId(1,"Mode"),1);set(SpaceInfinityProcessor::lfoParameterId(1,"Mono"),0);set(SpaceInfinityProcessor::lfoParameterId(1,"Sync"),0);set("modRoute5_0",1);set("modDepth5_0",.15f);}
                }
            }
            if(scenario==44||scenario==45){
                set("wave",37);set("osc2Wave",38);set("independentWTPos",1);
                set("wavetableScan",.35f);set("osc2WTPos",.67f);set("masterOctave",1);
                set("osc1Warp",scenario==44?2.f:1.f);set("osc2Warp",scenario==44?3.f:4.f);
                set("osc1WarpAmount",.42f);set("osc2WarpAmount",.37f);
                set("osc1WarpSpread",0);set("osc2WarpSpread",0);
                if(scenario==45){set("subEnabled",1);set("subLevel",.18f);set("subOctave",-1);set("subWave",0);}
                for(int src=4;src<8;++src)for(int slot=0;slot<3;++slot){
                    set("modRoute"+juce::String(src)+"_"+juce::String(slot),0);
                    set("modDepth"+juce::String(src)+"_"+juce::String(slot),0);
                }
                set(SpaceInfinityProcessor::lfoParameterId(0,"Enabled"),1);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Mode"),1);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Mono"),0);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Sync"),0);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Speed"),.72f);
                set("modRoute4_0",26);set("modDepth4_0",.18f);
                set("modRoute4_1",27);set("modDepth4_1",.14f);
                set("modRoute4_2",2);set("modDepth4_2",.14f);
            }
            if(scenario==20){set("attack",.025f);set("release",.9f);set("filterRelease",.005f);set("filterEnvAmount",.18f);set("osc2Wave",0);}
            if(scenario==24||scenario==25||scenario==34){
                // Route the original dynamic matrix, either shared free LFO
                // or note-local retrigger + amp envelope. Clear any old route.
                set("osc2Wave",0);
                for(int src=4;src<8;++src)for(int slot=0;slot<3;++slot){
                    set("modRoute"+juce::String(src)+"_"+juce::String(slot),0);
                    set("modDepth"+juce::String(src)+"_"+juce::String(slot),0);
                }
                for(int lfo=0;lfo<3;++lfo){
                    set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),1);
                    set(SpaceInfinityProcessor::lfoParameterId(lfo,"Mode"),scenario==25||scenario==34?1.f:0.f);
                    set(SpaceInfinityProcessor::lfoParameterId(lfo,"Mono"),0);
                    set(SpaceInfinityProcessor::lfoParameterId(lfo,"Sync"),0);
                    set(SpaceInfinityProcessor::lfoParameterId(lfo,"Speed"),.7f+float(lfo)*.33f);
                }
                const int targets[3][3]{{2,4,9},{8,12,13},{10,15,16}};
                for(int lfo=0;lfo<3;++lfo)for(int slot=0;slot<3;++slot){
                    set("modRoute"+juce::String(lfo+4)+"_"+juce::String(slot),float(targets[lfo][slot]));
                    set("modDepth"+juce::String(lfo+4)+"_"+juce::String(slot),.14f);
                }
                if(scenario==25||scenario==34){set("modRoute7_0",23);set("modDepth7_0",.18f);}
            }
            if(scenario==33||scenario==34){
                // Scanned classic saw/pulse/sine with two independent
                // frame positions: static vs voice-local detune and scan.
                set("osc2Wave",0);
                set("independentWTPos",1);set("wavetableScan",.35f);set("osc2WTPos",.67f);
            }
            if(scenario==26){
                set("wave",37);set("osc2Wave",38);set("independentWTPos",1);set("wavetableScan",.28f);set("osc2WTPos",.65f);
                set("oscTransition",.6f);set("oscTransitionDirection",1);set("oscTransitionTime",.45f);
                set("subEnabled",1);set("subLevel",.24f);set("noiseLevel",.19f);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Enabled"),1);
                set(SpaceInfinityProcessor::lfoParameterId(0,"Mode"),0);
                for(int slot=0;slot<4;++slot){const char* names[]{"noiseLevel","subLevel","wavetableScan","osc2WTPos"};
                    const int target=p->flexibleTargetIndex(names[slot]);if(target<0)throw std::runtime_error("flexible route missing");
                    p->assignFlexibleSource(3,slot,target);set(SpaceInfinityProcessor::flexibleDepthId(3,slot),.1f);
                }
            }
            if(scenario==27){set("osc1Warp",2);set("osc1WarpAmount",.55f);set("osc1WarpSpread",.3f);set("osc1WTSpread",.2f);set("wavetableScan",.32f);}
            if(scenario==28){set("osc1Warp",4);set("osc1WarpAmount",.57f);set("osc2Warp",3);set("osc2WarpAmount",.35f);set("osc2Wave",0);set("wavetableScan",.32f);}
            if(scenario==21||scenario==22){
                set("osc2Wave",0);set("filterMode",scenario==21?1.f:4.f);set("stereoFilterUpgrade",1);
                set("analogueLabEnabled",1);set("analogueLabRange",scenario==21?0.f:1.f);set("analogueVCADrive",.35f);
                set("analogueAsymmetry",.1f);set("analogueMemory",.2f);set("analogueCoupling",.2f);
            }
        }
        // Ordinary diagnostic/release runs remain 4x. Rate architecture
        // probes are prepared separately and never alter the active rate.
        p->resetGuardedLegacyLodCountsForTesting();
        p->resetLegacyDependenciesCountsForTesting();
        p->prepareToPlay(rate,block);
        if(p->rateArchitectureForTesting()!=rateMultiplier)throw std::runtime_error("wrong internal render rate");
        juce::AudioBuffer<float> audio(2,block);
        juce::MidiBuffer midi;midi.ensureSize(4096);
        int frames=(((scenario>=29&&scenario<=32)||scenario==35||scenario==36))?rate*3:overlap?rate*6:scenario==20?rate*5:scenario==6?rate*12:audioFile?rate*3:std::max(rate/4,block*48);
        int blocks=(frames+block-1)/block;
        std::vector<double> times;times.reserve(size_t(blocks));
        struct TailWindow {std::vector<double> times;int misses=0,minActive=24,maxActive=0,maxReleased=0;double energy=0;uint64_t samples=0;};
        std::array<TailWindow,3> tailWindows;
        if(scenario==20)for(auto& w:tailWindows)w.times.reserve(size_t(blocks));
        double sumL=0,sumR=0,cross=0;float peak=0,maxStep=0,prevL=0,prevR=0;
        int misses=0,shift=0,peakActive=0,peakReleased=0;std::array<int,2> counts{};const double deadline=1000.*block/rate;
        // Diagnostic-only callback traces. Allocation/reserve and file writes
        // happen outside the timed processBlock; do not instrument production.
        struct CallbackTrace {int index,eventCount,active,released;double milliseconds,threadCpuMs;int64_t threadCycles;};
        const bool trace=nativeEdgeExperiment||((scenario==1||scenario==13||scenario==20)&&voices==16&&notes==8)
            ||overlap||(((scenario>=29&&scenario<=32)||scenario==35||scenario==36));
        std::vector<CallbackTrace> traces;if(trace)traces.reserve(size_t(blocks));
        rtalloc::Counts allocationCounts;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(audioFile&&(!rateArchitecture||!std::getenv("INFINITY_RATE_NO_AUDIO"))){const juce::String prefix=((scenario>=29&&scenario<=32)||scenario==35||scenario==36)?juce::String("render-sample-")+juce::String(rate)+"-"+juce::String(block)+"-":juce::String("render-");const auto name=prefix+juce::String(wave)+"-"+juce::String(notes)+"-"+juce::String(scenario)+".wav";auto file=out.getChildFile(name);auto stream=file.createOutputStream();juce::WavAudioFormat fmt;if(stream){writer.reset(fmt.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}if(!writer)throw std::runtime_error("WAV writer");}
        for(int i=0;i<blocks;++i){
            midi.clear();
            if(i==0)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,scenario==32?36+n:chord[n],.8f),0);
            if((scenario==1||scenario==6||scenario==13)&&i>0&&(i==blocks/4||i==blocks/2||i==blocks*3/4)){
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),0);
                shift=(shift+2)%6;
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),block/2);
            }
            if((scenario==2||scenario==40||scenario==41||scenario==42||scenario==43)&&i%4==0){set("osc1Detune",float(i%32)/31.f);set("osc2Detune",1.f-float(i%32)/31.f);}
            if((scenario==44||scenario==45)&&i%4==0){
                set("osc1Detune",float(i%32)/31.f);set("osc2Detune",1.f-float(i%32)/31.f);
                set("osc1WarpAmount",.1f+.7f*float(i%32)/31.f);set("osc2WarpAmount",.8f-.7f*float(i%32)/31.f);
            }
            if(overlap&&i>0&&i%std::max(1,rate/(block*8))==0){
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),0);
                shift=(shift+2)%6;
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),block/2);
            }
            if(scenario==20&&i*block<=rate/2&&rate/2<(i+1)*block)
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]),rate/2-i*block);
            if(wave<0&&((scenario>=29&&scenario<=32)||scenario==35||scenario==36)){
                const auto at=[&](int frame){return i*block<=frame&&frame<(i+1)*block;};
                const auto offset=[&](int frame){return frame-i*block;};
                if(scenario==29||scenario==30){
                    for(int event:{rate/4,3*rate/4,rate,3*rate/2,2*rate}){
                        if(!at(event))continue;
                        const bool on=event==3*rate/4||event==3*rate/2;
                        for(int n=0;n<notes;++n){
                            if(on)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n],.8f),offset(event));
                            else midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]),offset(event));
                        }
                    }
                }else if(scenario==31){
                    // Trim edits force a live cursor clamp and crossfade, not
                    // merely another repetition of natural looping seams.
                    if(i==(rate/4)/block)set("sampleStart",.65f);
                    if(i==(rate/2)/block){set("sampleStart",.13f);set("sampleEnd",.33f);}
                    if(i==(rate*3/4)/block){set("sampleEnd",.85f);set("sampleReverse",1);}
                    if(at(rate))for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]),offset(rate));
                }else if(scenario==35||scenario==36){
                    // Isolate the live direction switch, without moving loop
                    // trims. Exercise a second switch after 100 ms as well.
                    if(i==(rate/4)/block)set("sampleReverse",1);
                    if(i==(7*rate/20)/block)set("sampleReverse",0);
                    if(i==(3*rate/4)/block)set("sampleReverse",1);
                    if(at(rate))for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]),offset(rate));
                }else{
                    // 32 note-ons with no note-offs until after the fourth
                    // chord; genuine stealing at the 24-note cap.
                    for(int group=1;group<=3;++group){const int frame=group*rate/8;if(at(frame))for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,36+group*8+n,.8f),offset(frame));}
                    if(at(rate*3/2))for(int group=0;group<=3;++group)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,36+group*8+n),offset(rate*3/2));
                }
            }
            const int eventCount=trace?midi.getNumEvents():0;
            const double cpuBegin=nativeEdgeExperiment?callbackThreadCpuMs():-1.;
            const auto cycleBegin=nativeEdgeExperiment?callbackThreadCycles():-1;
            const auto begin=std::chrono::steady_clock::now();{rtalloc::Scope allocationScope(allocationCounts);p->processBlock(audio,midi);}
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            const auto cycleEnd=nativeEdgeExperiment?callbackThreadCycles():-1;
            const auto cycles=cycleBegin>=0&&cycleEnd>=cycleBegin?cycleEnd-cycleBegin:-1;
            const double cpuEnd=nativeEdgeExperiment?callbackThreadCpuMs():-1.;
            const double cpuMs=cpuBegin>=0&&cpuEnd>=cpuBegin?cpuEnd-cpuBegin:-1.;
            times.push_back(ms);if(ms>deadline)++misses;
            counts=p->activeVoiceCountsForTesting();peakActive=std::max(peakActive,counts[0]);peakReleased=std::max(peakReleased,counts[1]);
            if(trace)traces.push_back({i,eventCount,counts[0],counts[1],ms,cpuMs,cycles});
            TailWindow* window=nullptr;
            if(scenario==20){
                const double t=double(i*block)/rate;
                // Before release, after the short filter envelope has ended,
                // and during a much later still-audible amp release.
                int wi=(t>=.3&&t<.48)?0:(t>=.75&&t<1.25)?1:(t>=3&&t<4)?2:-1;
                if(wi>=0){window=&tailWindows[size_t(wi)];window->times.push_back(ms);window->misses+=ms>deadline;
                    window->minActive=std::min(window->minActive,counts[0]);window->maxActive=std::max(window->maxActive,counts[0]);window->maxReleased=std::max(window->maxReleased,counts[1]);}
            }
            for(int n=0;n<block;++n){const float l=audio.getSample(0,n),r=audio.getSample(1,n);
                if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("nonfinite audio");
                peak=std::max({peak,std::abs(l),std::abs(r)});maxStep=std::max({maxStep,std::abs(l-prevL),std::abs(r-prevR)});
                prevL=l;prevR=r;sumL+=double(l)*l;sumR+=double(r)*r;cross+=double(l)*r;
                if(window){window->energy+=double(l)*l+double(r)*r;window->samples+=2;}
            }
            if(writer&&!writer->writeFromAudioSampleBuffer(audio,0,block))throw std::runtime_error("WAV write");
        }
        if(trace){
            if(traces.size()!=size_t(blocks))throw std::runtime_error("incomplete callback traces");
            auto traceFile=out.getChildFile("callback-trace-"+juce::String(rate)+"-"+juce::String(block)+"-"+juce::String(voices)+"-"+juce::String(notes)+"-"+juce::String(scenario)+"-"+juce::String(wave)+"-"+juce::String(audioFile?1:0)+"-"+juce::String(int(detune*1000.f))+"-"+juce::String(int(traceOrdinal++))+".csv");
            std::ofstream log(traceFile.getFullPathName().toStdString());
            log<<std::setprecision(17);
            log<<"index,midi_events,active,released,milliseconds,deadline_ms,thread_cpu_ms,thread_cycles\n";
            for(const auto& c:traces)log<<c.index<<','<<c.eventCount<<','<<c.active<<','<<c.released<<','<<c.milliseconds<<','<<deadline<<','<<c.threadCpuMs<<','<<c.threadCycles<<'\n';
            if(!log)throw std::runtime_error("callback trace write");
        }
        if(peak<1.e-6f)throw std::runtime_error("silent test");
        if(scenario==20){
            constexpr const char* labels[]{"sustain","filter-finished","late-amp-tail"};
            for(size_t wi=0;wi<tailWindows.size();++wi){
                auto& w=tailWindows[wi];if(w.times.empty()||!w.samples||w.minActive!=notes||w.energy<=1.e-12)throw std::runtime_error("tail window not audible/full polyphony");
                std::sort(w.times.begin(),w.times.end());
                tailCsv<<rate<<','<<block<<','<<voices<<','<<notes<<','<<wave<<','<<labels[wi]<<','<<w.times.size()<<','<<std::accumulate(w.times.begin(),w.times.end(),0.)/w.times.size()<<','<<w.times[size_t(std::ceil(.99*w.times.size()))-1]<<','<<w.times.back()<<','<<deadline<<','<<w.misses<<','<<w.minActive<<','<<w.maxActive<<','<<w.maxReleased<<','<<std::sqrt(w.energy/w.samples)<<'\n';
            }
            tailCsv.flush();
        }
        if(scenario==32&&peakActive!=24)throw std::runtime_error("sample steal fixture missed the voice cap");
        if(rateArchitecture){
            if(allocationCounts.allocations||allocationCounts.deallocations||allocationCounts.bytes)
                throw std::runtime_error("rate architecture callback allocated");
            if(peakActive<notes||peak<=1.e-7f)throw std::runtime_error("rate architecture voice/audio coverage");
            if((scenario==23||scenario==39||scenario==40||scenario==41||scenario==42||scenario==43)&&(peakActive!=24||peakReleased<16))
                throw std::runtime_error("rate architecture full overlap coverage");
        }
        std::sort(times.begin(),times.end());auto percentile=[&](double x){return times[size_t(std::ceil(x*times.size()))-1];};
        if(countGuardedLegacy){const auto counts=p->guardedLegacyLodCountsForTesting();guardedRoutes<<scenario<<','<<wave;for(auto n:counts)guardedRoutes<<','<<n;guardedRoutes<<'\n';}
        if(countLegacyDependencies){const auto counts=p->legacyDependenciesCountsForTesting();legacyDependenciesRoutes<<scenario<<','<<wave;for(auto n:counts)legacyDependenciesRoutes<<','<<n;legacyDependenciesRoutes<<'\n';}
        csv<<rate<<','<<block<<','<<voices<<','<<notes<<','<<scenario<<','<<wave<<','<<detune<<','<<std::accumulate(times.begin(),times.end(),0.)/times.size()<<','<<percentile(.50)<<','<<percentile(.95)<<','<<percentile(.99)<<','<<percentile(.999)<<','<<times.back()<<','<<deadline<<','<<deadline-percentile(.999)<<','<<deadline-times.back()<<','<<misses<<','<<times.size()<<','<<std::sqrt((sumL+sumR)/(2.*blocks*block))<<','<<peak<<','<<cross/std::sqrt(std::max(1.e-30,sumL*sumR))<<','<<maxStep<<','<<peakActive<<','<<peakReleased<<','<<counts[0]<<','<<counts[1]<<','<<allocationCounts.allocations<<','<<allocationCounts.bytes<<','<<allocationCounts.deallocations<<'\n';csv.flush();
    };
    // Paced native callback experiment, separate from offline compute timing.
    // A closed editor, a live offscreen-painted editor, and two serial instances
    // exercise sustained chords and overlapping tails; no audio device or DAW.
    auto paced=[&]{
        std::ofstream report(out.getChildFile("paced-host.csv").getFullPathName().toStdString());
        report<<"rate,block,instances,offscreen_editor,paint_frames,callbacks,mean_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms,deadline_ms,p999_slack_ms,worst_slack_ms,compute_misses,late_start,late_completion,peak_active,peak_released,new_calls,new_bytes,delete_calls\n";
        constexpr int rate=48000,block=128,blocks=1800;
        const auto period=std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(double(block)/rate));
        const double deadline=1000.*block/rate;
        for(int mode:{0,1,2}){
            setup(16,0,.75f);p->useAdaptiveReleaseBudgetForTesting(false);p->prepareToPlay(rate,block);
            std::unique_ptr<SpaceInfinityProcessor> second;
            if(mode==2){
                const auto secondFolder=folder.getChildFile("second-instance");
                if(secondFolder.createDirectory().failed())throw std::runtime_error("second instance directory");
                second=std::make_unique<SpaceInfinityProcessor>(secondFolder,false);
                juce::MemoryBlock state;p->getStateInformation(state);
                second->setStateInformation(state.getData(),int(state.getSize()));
                second->useAdaptiveReleaseBudgetForTesting(false);second->prepareToPlay(rate,block);
            }
            std::unique_ptr<juce::AudioProcessorEditor> editor;
            juce::Image image;
            if(mode==1){
                editor.reset(p->createEditor());if(!editor)throw std::runtime_error("paced editor");
                editor->setSize(960,651);editor->setVisible(true);
                image=juce::Image(juce::Image::ARGB,editor->getWidth(),editor->getHeight(),true,juce::SoftwareImageType{});
            }
            std::atomic<bool> done{false};
            std::vector<double> times;times.reserve(blocks);
            rtalloc::Counts alloc;
            int misses=0,lateStart=0,lateCompletion=0,peakActive=0,peakReleased=0,painted=0;
            double power=0;
            auto audio=std::async(std::launch::async,[&]{
                struct Done{std::atomic<bool>& flag;~Done(){flag.store(true,std::memory_order_release);}} signal{done};
                juce::AudioBuffer<float> buffer(2,block),secondAudio(2,block);juce::MidiBuffer midi,secondMidi;midi.ensureSize(4096);secondMidi.ensureSize(4096);
                const auto start=std::chrono::steady_clock::now()+std::chrono::milliseconds(50);
                int shift=0;
                for(int i=0;i<blocks;++i){
                    const auto scheduled=start+period*i;
                    std::this_thread::sleep_until(scheduled);
                    midi.clear();
                    if(i==0){for(int n=0;n<8;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n],.8f),0);}
                    if(i>0&&i%375==0){
                        for(int n=0;n<8;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),0);
                        shift=(shift+2)%6;
                        for(int n=0;n<8;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),block/2);
                    }
                    if(second){secondMidi.clear();secondMidi.addEvents(midi,0,block,0);}
                    const auto begin=std::chrono::steady_clock::now();
                    if(begin>scheduled+period)++lateStart;
                    {rtalloc::Scope count(alloc);p->processBlock(buffer,midi);}
                    // Native host serial scheduling: two full requested
                    // instances must fit in one deadline, no extra threads.
                    if(second){rtalloc::Scope count(alloc);second->processBlock(secondAudio,secondMidi);}
                    const auto finish=std::chrono::steady_clock::now();
                    const double ms=std::chrono::duration<double,std::milli>(finish-begin).count();
                    times.push_back(ms);if(ms>deadline)++misses;
                    if(finish>scheduled+period)++lateCompletion;
                    const auto count=p->activeVoiceCountsForTesting();
                    peakActive=std::max(peakActive,count[0]);peakReleased=std::max(peakReleased,count[1]);
                    for(int n=0;n<block;++n)for(int c=0;c<2;++c){
                        const auto x=buffer.getSample(c,n);if(!std::isfinite(x))throw std::runtime_error("paced nonfinite");
                        power+=double(x)*x;
                        if(second&&!std::isfinite(secondAudio.getSample(c,n)))throw std::runtime_error("second paced nonfinite");
                    }
                }
            });
            if(editor)while(!done.load(std::memory_order_acquire)){
                juce::Timer::callPendingTimersSynchronously();
                juce::Graphics graphics(image);editor->paintEntireComponent(graphics,true);
                ++painted;std::this_thread::sleep_for(std::chrono::milliseconds(33));
            }
            audio.get();editor.reset();
            if(second)second->releaseResources();
            p->releaseResources();
            if(!(power>1e-9)||times.size()!=blocks||(mode==1&&painted==0))throw std::runtime_error("paced evidence incomplete");
            std::sort(times.begin(),times.end());auto percentile=[&](double q){return times[size_t(std::ceil(q*times.size()))-1];};
            report<<rate<<','<<block<<','<<(mode==2?2:1)<<','<<(mode==1?1:0)<<','<<painted<<','<<times.size()<<','<<std::accumulate(times.begin(),times.end(),0.)/times.size()<<','<<percentile(.50)<<','<<percentile(.95)<<','<<percentile(.99)<<','<<percentile(.999)<<','<<times.back()<<','<<deadline<<','<<deadline-percentile(.999)<<','<<deadline-times.back()<<','<<misses<<','<<lateStart<<','<<lateCompletion<<','<<peakActive<<','<<peakReleased<<','<<alloc.allocations<<','<<alloc.bytes<<','<<alloc.deallocations<<'\n';
            report.flush();
        }
    };
    // Isolated dry single-note captures: coherent one-second analysis window
    // after the attack; output at actual host sample rates. Only native audio
    // output is captured; no external EQ or normalization.
    auto captureTones=[&]{
    auto toneDir=out.getChildFile("tone");toneDir.createDirectory();
    for(int rate:{44100,48000,96000})for(int note:{45,57,69,81})for(int shape:{0,1,3,37,40})for(int mode:{0,1,2}){
        if(shape>=37&&(!std::getenv("INFINITY_COMPACT_SUITE")||mode!=0||note<69))continue; // 12 extra isolated clean-family fixtures
        setup(1,shape,0.f);p->useAdaptiveReleaseBudgetForTesting(true);
        for(auto id:{"osc2Enabled","subEnabled","noiseLevel","sampleOscEnabled","routeA","routeB","osc1Width","osc2Width",
            "masterOctave","osc1Octave","osc1Semitone","osc1Tune","osc1DriftCents","osc2DriftCents",
            "analogueLabEnabled","bodyDensity","lowWeight","drive","filterInputDrive","presetTrim","presetReferenceGain",
            "filterEnvAmount","filterVelocity","ampVelocity","oscMelt","vibratoEnabled","motionDepth","soundLife","mix","osc1Pan","osc2Pan"})set(id,0);
        set("engineMode",mode==2?0.f:1.f);set("cleanVCO",mode==1?0.f:1.f);
        set("signatureVoicing",mode==2?.65f:0.f);set("analogueCharacter",mode==2?.35f:0.f);
        set("outputSafety",1);set("osc1Gain",0);set("gain",.1f);set("attack",.002f);set("ampSustain",1);
        constexpr int block=256;p->prepareToPlay(rate,block);
        if(p->rateArchitectureForTesting()!=rateMultiplier)throw std::runtime_error("wrong tone render rate");
        juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(2048);
        auto file=toneDir.getChildFile("tone-"+juce::String(rate)+"-"+juce::String(note)+"-"+juce::String(shape)+"-"+juce::String(mode)+".wav");
        auto stream=file.createOutputStream();juce::WavAudioFormat fmt;std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}
        if(!writer)throw std::runtime_error("tone WAV writer");
        const int frames=rate*5/4;
        for(int start=0;start<frames;start+=block){
            midi.clear();if(start==0)midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);
            p->processBlock(audio,midi);
            const int count=std::min(block,frames-start);
            for(int n=0;n<count;++n)for(int c=0;c<2;++c)if(!std::isfinite(audio.getSample(c,n)))throw std::runtime_error("tone waveform nonfinite");
            if(!writer->writeFromAudioSampleBuffer(audio,0,count))throw std::runtime_error("tone WAV write");
        }
    }
    };
    // Separate controlled stationary dry source/warp/nonlinear research.
    // Existing musical/overlap audio and timing fixtures remain unchanged.
    auto captureWarpReference=[&]{
        auto toneDir=out.getChildFile("warp-reference");toneDir.createDirectory();
        for(int rate:{48000,96000}){
            if(rateMultiplier==1&&rate==96000)continue;
            for(int note:{57,69,81})for(int shape:{0,37})for(int clean:{0,1})for(int test=0;test<7;++test){
                setup(1,shape,0.f);p->useAdaptiveReleaseBudgetForTesting(true);
                for(auto id:{"osc2Enabled","subEnabled","noiseLevel","sampleOscEnabled","routeA","routeB","osc1Width","osc2Width",
                    "masterOctave","osc1Octave","osc1Semitone","osc1Tune","osc2Octave","osc2Semitone","osc2Tune","osc1DriftCents","osc2DriftCents",
                    "analogueLabEnabled","bodyDensity","lowWeight","drive","filterInputDrive","presetTrim","presetReferenceGain",
                    "filterEnvAmount","filterVelocity","ampVelocity","oscMelt","vibratoEnabled","motionDepth","soundLife","mix","osc1Pan","osc2Pan",
                    "tranceArpEnabled","labWarmth","labMovement","labVariation","labVoiceStereo","analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift",
                    "analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling","subLevel","filter2Mode","filterKeyTrack","osc1LayerEnv","osc2LayerEnv","pitchBend"})set(id,0);
                set("concertPitch",440);
                for(int source=0;source<8;++source)for(int slot=0;slot<3;++slot){
                    set(SpaceInfinityProcessor::modulationRouteId(source,slot,false),0);
                    set(SpaceInfinityProcessor::modulationRouteId(source,slot,true),0);
                }
                for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)
                    set(SpaceInfinityProcessor::flexibleDepthId(source,slot),0);
                set("engineMode",1);set("cleanVCO",float(clean));
                set("signatureVoicing",0);set("analogueCharacter",0);set("outputSafety",1);
                set("osc1Gain",0);set("gain",.1f);set("attack",.002f);set("ampSustain",1);
                set("osc1WarpEnvelope",0);set("osc1WarpLayer",0);
                if(test>=1&&test<=4){
                    set("osc1Warp",float(test));set("osc1WarpAmount",test==1?.4f:.55f);
                    if(test==1){
                        // A stationary integer-ratio modulator; both source
                        // phases continue, B is audible at fixed mix.
                        set("osc2Enabled",1);set("osc2Wave",3);set("osc2Octave",1);set("osc2Gain",0);set("mix",.25f);
                    }
                    if(test==4){set("subOctave",-1);set("subWave",0);}
                }
                if(test==5||test==6){
                    // Explicit routed filter and separately enabled nonlinear
                    // stages; no FX rack, identical input gain and cutoff.
                    set("engineMode",0);set("routeA",1);set("filterMode",test==5?1.f:4.f);set("cutoff",4000);
                    set("filterInputDrive",.35f);set("drive",.25f);
                    set("stereoFilterUpgrade",1);
                    set("analogueLabEnabled",1);set("analogueLabRange",test==5?0.f:1.f);
                    set("analogueVCADrive",.35f);set("analogueAsymmetry",.1f);
                    set("analogueMemory",.2f);set("analogueCoupling",.2f);
                }
                constexpr int block=256;p->prepareToPlay(rate,block);
                if(p->rateArchitectureForTesting()!=rateMultiplier)throw std::runtime_error("wrong warp reference rate");
                juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(2048);
                auto file=toneDir.getChildFile("probe-"+juce::String(rate)+"-"+juce::String(note)+"-"+juce::String(shape)+"-"+juce::String(clean)+"-"+juce::String(test)+".wav");
                auto stream=file.createOutputStream();juce::WavAudioFormat fmt;std::unique_ptr<juce::AudioFormatWriter> writer;
                if(stream){writer.reset(fmt.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}
                if(!writer)throw std::runtime_error("warp reference WAV writer");
                const int frames=rate*5/4;
                for(int start=0;start<frames;start+=block){
                    midi.clear();if(start==0)midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);
                    p->processBlock(audio,midi);
                    const int count=std::min(block,frames-start);
                    for(int n=0;n<count;++n)for(int c=0;c<2;++c)
                        if(!std::isfinite(audio.getSample(c,n)))throw std::runtime_error("warp reference nonfinite");
                    if(!writer->writeFromAudioSampleBuffer(audio,0,count))throw std::runtime_error("warp reference WAV write");
                }
                writer.reset();
            }
        }
    };
    if(rateArchitecture&&std::getenv("INFINITY_WARP_REFERENCE_ONLY")){captureWarpReference();return 0;}

    // Rate-only test: precisely the same notes, controls, waveforms,
    // detune and full release count at each rate. Never pass release gates
    // solely because the quicker candidate's timing is good.
    if(rateArchitecture){
        for(int wave:{0,37}){
            measure(48000,128,16,8,0,wave,.75f,true);
            measure(48000,128,16,8,2,wave,.75f,true);
            measure(48000,128,16,8,23,wave,.75f,true);
            measure(48000,128,16,8,20,wave,.75f,true);
            measure(96000,128,16,8,0,wave,.75f,false);
            measure(44100,64,16,8,13,wave,.75f,false);
        }
        // High-register dense sustained/releasing chords, clean saw and raw pulse.
        if(nativeEdgeExperiment){measure(48000,128,16,8,37,0,.75f,true);measure(48000,128,16,8,38,1,.75f,true);if(std::getenv("INFINITY_TRIANGLE_SUITE")){measure(48000,128,16,8,39,3,.75f,true);if(std::getenv("INFINITY_TRIANGLE_MOTION_SUITE"))measure(48000,128,16,8,40,3,.75f,true);}}
        // Stress nonlinear modes, which may need full-rate quality.
        for(int scenario:{3,4,21,22,28})measure(48000,128,16,8,scenario,0,.75f,true);
        if(nativeEdgeExperiment&&std::getenv("INFINITY_COMPACT_SUITE")){measure(48000,128,16,8,17,37,.75f,true);measure(48000,128,16,8,26,37,.75f,true);}
        if(nativeEdgeExperiment&&std::getenv("INFINITY_COMPACT_MIXED_SUITE")){
            measure(48000,128,16,8,41,37,.75f,true);
            if(std::getenv("INFINITY_NOTE_DEPENDENCY_SUITE"))measure(48000,128,16,8,42,37,.75f,true);
            if(std::getenv("INFINITY_ATTACK_DEPENDENCY_SUITE"))measure(48000,128,16,8,43,37,.75f,true);
            // Additional buffer/note/unison points in the requested matrix.
            // No changes to the existing full-overlap or audio gates.
            measure(44100,256,4,4,0,37,0.f,false);
            measure(48000,512,8,16,2,37,.5f,false);
            measure(96000,256,16,16,0,0,1.f,false);
        }
        if(rateMultiplier>=2&&nativeEdgeExperiment&&std::getenv("INFINITY_LEGACY_LOD_SUITE")){
            measure(48000,128,16,8,44,37,.75f,true);
            measure(48000,128,16,8,45,37,.75f,true);
        }
        for(int scenario:{0,2})measure(48000,128,1,1,scenario,-1,0.f,true);
        if(!std::getenv("INFINITY_RATE_NO_AUDIO"))captureTones();return 0;
    }
    // Compact repeated ABBA harness. Two separate baseline and candidate
    // binaries tested in alternating order to expose runner clock/load noise.
    if(std::getenv("INFINITY_RT_INTERLEAVE")){
        for(int rate:{48000,96000})for(int wave:{0,37}){
            measure(rate,128,1,1,0,wave,.75f,false);
            measure(rate,128,16,8,0,wave,.75f,false);
            measure(rate,128,16,8,13,wave,.75f,false);
        }
        for(int scenario:{3,4,18,19,24,25})measure(48000,128,16,8,scenario,scenario==18?1:scenario==19?2:0,.75f,false);
        return 0;
    }
    // Explicit allocation-sensitive cases, with identical baseline/candidate harness.
    for(int scenario:{14,15,16})for(int block:{64,256})measure(48000,block,4,4,scenario,0,.5f,false);
    // Target the new pulse and upper-mip two-frame morph kernels.
    for(int rate:{48000,96000})for(int block:{64,256}){
        measure(rate,block,16,8,18,1,.75f,false);
        measure(rate,block,16,8,17,37,.75f,false);
        measure(rate,block,16,8,19,2,.75f,false);
    }
    measure(48000,256,16,8,18,1,.75f,true);
    measure(48000,256,16,8,17,37,.75f,true);
    measure(48000,256,16,8,19,2,.75f,true);
    for(int rate:{48000,96000})
        for(int wave:{0,37})measure(rate,128,16,8,20,wave,.75f,false);
    measure(48000,256,16,8,20,0,.75f,true);
    for(int scenario:{21,22})for(int wave:{0,37})measure(48000,256,16,8,scenario,wave,.75f,true);
    for(int count:{8,16})for(int wave:{0,37})measure(48000,128,count,8,23,wave,.75f,false);
    for(int scenario:{3,4,24,25,28})for(int wave:{0,37})measure(48000,256,16,8,scenario,wave,.75f,true);
    for(int scenario:{26,27})measure(48000,256,16,8,scenario,37,.75f,true);

    for(int rate:{48000,96000})for(int scenario:{33,34})for(int wave:{0,1,2})
        measure(rate,256,16,8,scenario,wave,.75f,rate==48000);

    // Extra sample start, release, looping/trim/reversal and actual
    // stealing cases. Run native with identical baseline/candidate harness;
    // output filenames encode rate and buffer. 48k/128 renders plus
    // one-shot/loop note-off at the 44.1/96k extremes.
    for(int rate:{44100,48000,96000}){
        const int block=rate==44100?64:rate==96000?256:128;
        for(int scenario:{29,30})for(int wave:{-1,-2})
            measure(rate,block,1,1,scenario,wave,0.f,true);
    }
    measure(48000,128,1,1,31,-1,0.f,true);
    measure(48000,128,1,8,32,-1,0.f,true);
    for(int rate:{44100,48000,96000})
        measure(rate,rate==44100?64:rate==96000?256:128,1,1,35,-1,0.f,true);
    measure(48000,128,16,4,36,-1,.75f,true);

    // Quick candidate-to-candidate diagnostic; complete matrix remains the
    // required release acceptance test, without this environment setting.
    if(std::getenv("INFINITY_RT_TARGETED")){
        for(int rate:{48000,96000})for(int block:{64,128,256}){
            for(int wave:{0,37})for(int count:{1,16})for(int notes:{1,8})
                measure(rate,block,count,notes,0,wave,.75f,false);
            for(int wave:{0,37})for(int scenario:{1,2,13})
                measure(rate,block,16,8,scenario,wave,.75f,false);
        }
        for(int wave:{0,1,37})for(int scenario:{0,1,2,3,4,5,11,12})
            measure(48000,256,16,8,scenario,wave,.75f,false);
        for(int scenario:{7,8,9,10})measure(48000,128,16,8,scenario,0,.75f,false);
        for(int wave:{0,37})measure(48000,256,16,8,6,wave,.75f,false);
        for(int wave:{0,37})for(int scenario:{0,1,2})
            measure(48000,256,16,8,scenario,wave,.75f,true);
        for(int wave:{-1,-2})for(int scenario:{0,2})
            measure(48000,256,1,1,scenario,wave,0.f,true);
        paced();return 0;
    }
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512}){
        for(int count:{1,2,4,7,8,12,16})for(int notes:{1,4,8})for(float detune:{0.f,.75f})
            measure(rate,block,count,notes,0,0,detune,false);
        for(int wave:{0,1,37})for(int scenario:{1,2})measure(rate,block,16,8,scenario,wave,.75f,false);
    }
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512})for(int wave:{-1,-2})for(int scenario:{0,2})measure(rate,block,1,4,scenario,wave,0.f,false);
    // Selected further scenarios cover 16 MIDI notes, maximum detune, FM,
    // warp and enabled FX without multiplying the entire matrix's build cost.
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512}){
        for(int notes:{4,8,16})measure(rate,block,16,notes,0,0,1.f,false);
        for(int wave:{0,1,37})for(int scenario:{3,4,5})measure(rate,block,16,8,scenario,wave,1.f,false);
    }
    for(int rate:{44100,48000,96000})for(int block:{128,256})measure(rate,block,16,8,6,0,.75f,false);
    for(int rate:{44100,48000,96000})for(int block:{128,256})for(int wave:{0,37})measure(rate,block,16,8,13,wave,.75f,false);
    for(int voices:{1,4,8,16})for(int scenario:{7,8,9,10,11,12})measure(48000,256,voices,8,scenario,0,.75f,false);
    for(int wave:{-1,-2})for(int scenario:{0,2})measure(48000,256,1,1,scenario,wave,0.f,true);
    for(int wave:{0,37})for(int notes:{1,4,8})for(int scenario:{0,1,2})measure(48000,256,16,notes,scenario,wave,.75f,true);
    paced();
    captureTones();
    return 0;
 }catch(const std::exception& e){std::cerr<<"0928 stress: "<<e.what()<<'\n';return 1;}
}
}


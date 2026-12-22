#pragma once
#include "../Source/PluginProcessor.h"
#include "RtAllocationProbe.h"
#include "../Source/UnisonSawAvx2.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
namespace candidate15Packet0928 {
struct Result {
 std::vector<float> samples;
 std::vector<double> timings;
 double energy=0,peak=0;
 uint64_t rendered=0;std::array<uint64_t,2> packetFrames{};
 int misses=0,peakActive=0,peakReleased=0;
};
inline int run(const juce::File& dir){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityCandidate15",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();dir.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);p->useCandidate17ForTesting(1); // isolate the original research mode
    auto set=[&](const juce::String& id,float value){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(value));};
    std::ofstream csv(dir.getChildFile("note-packet-native.csv").getFullPathName().toStdString());
    csv<<std::setprecision(12)<<"rate,block,wave,taps_per_osc,notes,scenario,mode,prior_mean_ms,new_mean_ms,prior_p50_ms,new_p50_ms,prior_p95_ms,new_p95_ms,prior_p99_ms,new_p99_ms,prior_p999_ms,new_p999_ms,prior_max_ms,new_max_ms,prior_misses,new_misses,deadline_ms,prior_active,new_active,prior_released,new_released,mode_baseline_sparse,packed_stack_frames,saw_packet_stack_frames,table_packet_stack_frames,actual_packet_tap_frames,prior_min_slack_ms,new_min_slack_ms,max_abs_error,repeat_max_abs_error,relative_null_db,repeat_relative_null_db,max_step_error,repeat_max_step_error,peak_change_db,repeat_peak_change_db,coverage,parity\n";
    const int chord[]{36,43,48,51,55,58,60,63,67,70,72,74,75,79,82,84};
    auto capture=[&](int rate,int block,int wave,int taps,int notes,int scenario,int mode,bool sparse,bool save){
      p->loadPreset(0);p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
      for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","analogueLabEnabled","analoguePulseDrift"})set(id,0);
      for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
      set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
      set("wave",float(wave));set("osc2Wave",0); // Follow A: same waveform on both.
      set("osc1Unison",float(taps));set("osc2Unison",float(taps));
      if(p->state.getRawParameterValue("osc1Unison")->load()!=float(taps)||
         p->state.getRawParameterValue("osc2Unison")->load()!=float(taps))
        throw std::runtime_error("probe requested unison count was not applied");
      set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);set("osc1Width",.9f);set("osc2Width",.9f);
      set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
      set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("filterEnvAmount",0);set("levelMatch",0);set("filterInputDrive",0);set("ampVelocity",0);
      for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
      p->useCandidate14ForTesting(mode);p->prepareToPlay(rate,block);p->useSparseUnisonForTesting(sparse);
      juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
      const int frames=rate*(scenario==0?1:2),blocks=(frames+block-1)/block;
      Result r;r.timings.reserve(blocks);if(save)r.samples.reserve(size_t(blocks)*block*2);
      rtalloc::Counts allocations;
      const double deadline=1000.*block/rate;
      int shift=0;const int baseOffset=wave==37&&scenario==2?24:0;
      for(int b=0;b<blocks;++b){
       midi.clear();
       if(b==0)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+baseOffset,.8f),0);
       if(scenario&&b>0&&(b==blocks/8||b==blocks/4||b==3*blocks/8||b==blocks/2)){
        for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+baseOffset+shift),block/4);
        shift=(shift+2)%7;
        for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+baseOffset+shift,.8f),block/2);
       }
       if(scenario==2){
        // Switch optimization eligibility without phase reset: detune ramp,
        // width, scan, cross-FM and zero gain (with smoothing), then return.
        if(b==blocks/9){set("osc1Detune",.32f);set("osc2Detune",.4f);}
        if(b==2*blocks/9)set("osc1Width",0);
        if(b==3*blocks/9){set("osc1Width",.9f);set("wavetableScan",.4f);}
        if(b==4*blocks/9){set("wavetableScan",0);set("osc1Warp",1);set("osc1WarpAmount",.24f);}
        if(b==5*blocks/9){set("osc1Warp",0);set("mix",1);}
        if(b==6*blocks/9){set("mix",.5f);set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);}
        if(b==7*blocks/9)set("osc1Unison",taps==8?16.f:8.f);
        if(b==8*blocks/9)set("osc1Unison",float(taps));
       }
       auto start=std::chrono::steady_clock::now();
       {rtalloc::Scope count(allocations);p->processBlock(audio,midi);}
       double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
       r.timings.push_back(ms);r.misses+=ms>deadline;
       // Actual processor voice counts; no reduction in requested tap count.
       const auto actual=p->activeVoiceCountsForTesting();
       r.peakActive=std::max(r.peakActive,actual[0]);r.peakReleased=std::max(r.peakReleased,actual[1]);
       for(int i=0;i<block;++i)for(int c=0;c<2;++c){
        float x=audio.getSample(c,i);if(!std::isfinite(x))throw std::runtime_error("nonfinite kernel probe render");
        r.energy+=double(x)*x;r.peak=std::max(r.peak,std::abs(double(x)));if(save)r.samples.push_back(x);
       }
      }
      r.rendered=p->candidate14CountsForTesting();r.packetFrames=p->candidate15PacketCountsForTesting();p->useCandidate14ForTesting(0);p->useSparseUnisonForTesting(true);p->releaseResources();
      if(allocations.allocations!=0||allocations.deallocations!=0||allocations.bytes!=0)throw std::runtime_error("kernel probe audio-thread allocation");
      return r;
    };
    auto pct=[](std::vector<double> x,double p){std::sort(x.begin(),x.end());return x[std::min(x.size()-1,size_t(std::ceil(p*x.size())-1))];};
    auto mean=[](const std::vector<double>& x){return std::accumulate(x.begin(),x.end(),0.)/x.size();};
#if defined(__x86_64__) || defined(_M_X64)
    if(!infinity::sawAvx2Available()){std::cout<<"CPU lacks AVX2, retaining prior kernels\n";return 0;}
#else
    std::cout<<"x64 cross-note packet diagnostic not applicable on ARM; existing complete native suite still runs\n";return 0;
#endif
    struct Difference {double max=0,relDb=0,maxStep=0,peakDb=0;};
    const auto difference=[](const Result& a,const Result& b){
     if(a.samples.size()!=b.samples.size())throw std::runtime_error("packet PCM size mismatch");
     Difference d;double e=0;std::array<double,2> prev{};
     for(size_t i=0;i<a.samples.size();++i){
       double v=double(a.samples[i])-b.samples[i];d.max=std::max(d.max,std::abs(v));e+=v*v;
       if(i>=2)d.maxStep=std::max(d.maxStep,std::abs(v-prev[i%2]));
       prev[i%2]=v;
     }
     d.relDb=10*std::log10(std::max(1.e-300,e)/std::max(1.e-300,a.energy));
     d.peakDb=20*std::log10(std::max(1.e-300,b.peak)/std::max(1.e-300,a.peak));return d;
    };
    int failures=0;
    // All exact scalar-vs-packet comparisons, and a separate comparison
    // against the existing tolerance-tested sparse default on saws.
    for(int rate:{44100,48000,96000})for(int wave:{0,37})for(int scenario:{0,1,2})for(bool sparse:{false,true}){
     if(sparse&&wave!=0)continue;
     const int taps=16,notes=8,mode=4;
     const int block=rate==44100?64:rate==48000?128:256;
     auto a=capture(rate,block,wave,taps,notes,scenario,1,sparse,true);
     auto b=capture(rate,block,wave,taps,notes,scenario,mode,false,true);
     auto b2=capture(rate,block,wave,taps,notes,scenario,mode,false,true);
     auto a2=capture(rate,block,wave,taps,notes,scenario,1,sparse,true);
     const auto d=difference(a,b),d2=difference(a2,b2);
     const double err=d.max,repeatErr=d2.max;
     const size_t family=wave==0?0:1;
     const bool coverage=a.packetFrames[0]==0&&a.packetFrames[1]==0&&a2.packetFrames[0]==0&&a2.packetFrames[1]==0&&
       b.packetFrames[family]>0&&b2.packetFrames[family]>0;
     // Exact positive16 prior by default. Existing sparse mode uses
     // mathematically equivalent, non-bit-identical reassociation, so its
     // independent gate is the already existing sparse native tolerance,
     // not a changed threshold for the exact scalar-vs-packet gate.
     const auto sparsePass=[](const Difference& x){return x.max<=1.e-5&&x.relDb<=-105&&x.maxStep<=2.e-5&&std::abs(x.peakDb)<=.001;};
     const bool quality=sparse?(sparsePass(d)&&sparsePass(d2)):(err==0&&repeatErr==0);
     const bool parity=quality&&a.peakActive==b.peakActive&&a.peakReleased==b.peakReleased&&
         a2.peakActive==b2.peakActive&&a2.peakReleased==b2.peakReleased&&b.peakActive>=notes&&
         (scenario!=1||(b.peakActive==24&&b.peakReleased>=16));
     a.timings.insert(a.timings.end(),a2.timings.begin(),a2.timings.end());
     b.timings.insert(b.timings.end(),b2.timings.begin(),b2.timings.end());
     const double deadline=1000.*block/rate;
     csv<<rate<<','<<block<<','<<wave<<','<<taps<<','<<notes<<','<<scenario<<','<<mode<<','<<mean(a.timings)<<','<<mean(b.timings);
     for(double q:{.5,.95,.99,.999,1.})csv<<','<<pct(a.timings,q)<<','<<pct(b.timings,q);
     csv<<','<<a.misses+a2.misses<<','<<b.misses+b2.misses<<','<<deadline<<','<<a.peakActive<<','<<b.peakActive
       <<','<<a.peakReleased<<','<<b.peakReleased<<','<<sparse<<','<<b.rendered+b2.rendered<<','<<b.packetFrames[0]+b2.packetFrames[0]<<','<<b.packetFrames[1]+b2.packetFrames[1]<<','<<16*(b.packetFrames[0]+b2.packetFrames[0]+b.packetFrames[1]+b2.packetFrames[1])
       <<','<<deadline-pct(a.timings,1)<<','<<deadline-pct(b.timings,1)<<','<<err<<','<<repeatErr<<','<<d.relDb<<','<<d2.relDb<<','<<d.maxStep<<','<<d2.maxStep<<','<<d.peakDb<<','<<d2.peakDb<<','<<coverage<<','<<parity<<'\n';
     csv.flush();
     if(!coverage||!parity){++failures;std::cerr<<"Note packet exact/tolerance gate FAILED: rate="<<rate<<" scenario="<<scenario<<" mode="<<mode<<" coverage="<<coverage<<" parity="<<parity<<" error="<<err<<" repeat="<<repeatErr<<'\n';}
    }
    return failures?1:0;
 }catch(const std::exception& e){std::cerr<<"candidate 15 native note packet probe: "<<e.what()<<'\n';return 1;}
}
}

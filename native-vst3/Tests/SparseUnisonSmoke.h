#pragma once
#include "../Source/PluginProcessor.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
namespace sparseUnison0928 {
struct Result {
 std::vector<float> samples;
 std::vector<double> timings;
 double energy=0,peak=0;
 uint64_t rendered=0;
 int misses=0,peakActive=0;
};
inline int run(const juce::File& dir){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinitySparseUnison",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();dir.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);p->useCandidate17ForTesting(1); // isolate the original research mode
    auto set=[&](const juce::String& id,float value){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(value));};
    std::ofstream csv(dir.getChildFile("sparse-native.csv").getFullPathName().toStdString());
    csv<<std::setprecision(12)<<"rate,block,wave,notes,scenario,baseline_p99_ms,sparse_p99_ms,baseline_mean_ms,sparse_mean_ms,baseline_max_ms,sparse_max_ms,baseline_misses,sparse_misses,deadline_ms,baseline_active,sparse_active,processed_stack_frames,max_abs_error,error_relative_db,max_step_error,peak_change_db\n";
    const int chord[]{36,43,48,51,55,58,60,63,67,70,72,74,75,79,82,84};
    auto capture=[&](int rate,int block,int wave,int notes,int scenario,bool enable,bool save){
      p->loadPreset(0);p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
      for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","analogueLabEnabled","analoguePulseDrift"})set(id,0);
      for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
      set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
      set("wave",float(wave));set("osc2Wave",0);set("osc1Unison",16);set("osc2Unison",16);
      set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);set("osc1Width",.9f);set("osc2Width",.9f);
      set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
      set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("filterEnvAmount",0);set("ampVelocity",0);
      for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
      p->prepareToPlay(rate,block);p->useSparseUnisonForTesting(enable);
      juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
      const int frames=rate*(scenario==0?1:2),blocks=(frames+block-1)/block;
      Result r;r.timings.reserve(blocks);if(save)r.samples.reserve(size_t(blocks)*block*2);
      rtalloc::Counts allocations;
      const double deadline=1000.*block/rate;
      int shift=0;
      for(int b=0;b<blocks;++b){
       midi.clear();
       if(b==0)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n],.8f),0);
       if(scenario&&b>0&&(b==blocks/8||b==blocks/4||b==3*blocks/8||b==blocks/2)){
        for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),block/4);
        shift=(shift+2)%7;
        for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),block/2);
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
        if(b==7*blocks/9)set("osc1Unison",8);
        if(b==8*blocks/9)set("osc1Unison",16);
       }
       auto start=std::chrono::steady_clock::now();
       {rtalloc::Scope count(allocations);p->processBlock(audio,midi);}
       double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
       r.timings.push_back(ms);r.misses+=ms>deadline;
       // Actual processor voice counts; no reduction in requested tap count.
       const auto actual=p->activeVoiceCountsForTesting();
       r.peakActive=std::max(r.peakActive,actual[0]);
       for(int i=0;i<block;++i)for(int c=0;c<2;++c){
        float x=audio.getSample(c,i);if(!std::isfinite(x))throw std::runtime_error("nonfinite sparse render");
        r.energy+=double(x)*x;r.peak=std::max(r.peak,std::abs(double(x)));if(save)r.samples.push_back(x);
       }
      }
      r.rendered=p->sparseUnisonFramesForTesting();p->useSparseUnisonForTesting(false);p->releaseResources();
      if(allocations.allocations!=0||allocations.deallocations!=0||allocations.bytes!=0)throw std::runtime_error("sparse audio-thread allocation");
      return r;
    };
    auto pct=[](std::vector<double> x,double p){std::sort(x.begin(),x.end());return x[std::min(x.size()-1,size_t(std::ceil(p*x.size())-1))];};
    auto mean=[](const std::vector<double>& x){return std::accumulate(x.begin(),x.end(),0.)/x.size();};
    for(int rate:{44100,48000,96000})for(int wave:{0,1})for(int scenario:{0,1,2}){
     const int block=rate==44100?64:rate==48000?128:256,notes=scenario==0?4:8;
     auto a=capture(rate,block,wave,notes,scenario,false,true),b=capture(rate,block,wave,notes,scenario,true,true);
     if(a.samples.size()!=b.samples.size()||a.rendered!=0||b.rendered==0)throw std::runtime_error("sparse path coverage");
     double err=0,energy=0,maxStep=0;std::array<double,2> prior{};
     for(size_t i=0;i<a.samples.size();++i){
      double d=double(a.samples[i])-b.samples[i];err=std::max(err,std::abs(d));energy+=d*d;
      maxStep=std::max(maxStep,std::abs(d-prior[i%2]));prior[i%2]=d;
     }
     const double db=10*std::log10(std::max(1e-40,energy)/std::max(a.energy,1e-40)),peak=20*std::log10(b.peak/a.peak);
     // Reverse order second pair (ABBA); do not count offline comparison work.
     auto b2=capture(rate,block,wave,notes,scenario,true,false),a2=capture(rate,block,wave,notes,scenario,false,false);
     if(b2.rendered==0||a2.rendered!=0)throw std::runtime_error("sparse ABBA coverage");
     a.timings.insert(a.timings.end(),a2.timings.begin(),a2.timings.end());b.timings.insert(b.timings.end(),b2.timings.begin(),b2.timings.end());
     csv<<rate<<','<<block<<','<<wave<<','<<notes<<','<<scenario<<','<<pct(a.timings,.99)<<','<<pct(b.timings,.99)<<','<<mean(a.timings)<<','<<mean(b.timings)<<','<<pct(a.timings,1)<<','<<pct(b.timings,1)<<','<<a.misses+a2.misses<<','<<b.misses+b2.misses<<','<<1000.*block/rate<<','<<a.peakActive<<','<<b.peakActive<<','<<b.rendered<<','<<err<<','<<db<<','<<maxStep<<','<<peak<<'\n';
     csv.flush();
     if(a.peakActive!=b.peakActive||b.peakActive<notes||err>1e-5||db>-105||maxStep>2e-5||std::abs(peak)>.001)
       throw std::runtime_error("sparse native phase or audio parity gate failed");
    }
    return 0;
 }catch(const std::exception& e){std::cerr<<"sparse native probe: "<<e.what()<<'\n';return 1;}
}
}

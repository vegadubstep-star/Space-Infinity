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
namespace candidate13Unison0928 {
struct Result {
 std::vector<float> samples;
 std::vector<double> timings;
 double energy=0,peak=0;
 uint64_t rendered=0,tapFrames=0;
 int misses=0,peakActive=0,peakReleased=0;
 std::array<uint64_t,3> family{};
};
inline int run(const juce::File& dir){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityCandidate13",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();dir.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);p->useCandidate17ForTesting(1); // isolate the original research mode
    auto set=[&](const juce::String& id,float value){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(value));};
    std::ofstream csv(dir.getChildFile("kernel-native.csv").getFullPathName().toStdString());
    csv<<std::setprecision(12)<<"rate,block,wave,taps_per_osc,notes,scenario,prior_mean_ms,new_mean_ms,prior_p50_ms,new_p50_ms,prior_p95_ms,new_p95_ms,prior_p99_ms,new_p99_ms,prior_p999_ms,new_p999_ms,prior_max_ms,new_max_ms,prior_misses,new_misses,deadline_ms,prior_active,new_active,prior_released,new_released,processed_stack_frames,processed_tap_frames,prior_min_slack_ms,new_min_slack_ms,max_abs_error,repeat_max_abs_error,saw8_frames,pulse8_frames,packed_frames,coverage_ok,parity_ok,first_mismatch_sample_channel,null_rms\n";
    const int chord[]{36,43,48,51,55,58,60,63,67,70,72,74,75,79,82,84};
    auto capture=[&](int rate,int block,int wave,int taps,int notes,int scenario,int mode,bool save){
      p->loadPreset(0);p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
      for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","analogueLabEnabled","analoguePulseDrift"})set(id,0);
      for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
      set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
      set("wave",float(wave));set("osc2Wave",0);set("osc1Unison",float(taps));set("osc2Unison",float(taps));
      set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);set("osc1Width",.9f);set("osc2Width",.9f);
      set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
      set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("filterEnvAmount",0);set("ampVelocity",0);
      for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
      p->prepareToPlay(rate,block);p->useSparseUnisonForTesting(false);p->useCandidate13ForTesting(mode);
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
      const auto processed=p->candidate13CountsForTesting();r.rendered=processed[0];r.tapFrames=processed[1];r.family=p->candidate13FamilyCountsForTesting();p->useCandidate13ForTesting(0);p->useSparseUnisonForTesting(true);p->releaseResources();
      if(allocations.allocations!=0||allocations.deallocations!=0||allocations.bytes!=0)throw std::runtime_error("kernel probe audio-thread allocation");
      return r;
    };
    auto pct=[](std::vector<double> x,double p){std::sort(x.begin(),x.end());return x[std::min(x.size()-1,size_t(std::ceil(p*x.size())-1))];};
    auto mean=[](const std::vector<double>& x){return std::accumulate(x.begin(),x.end(),0.)/x.size();};
    std::vector<std::array<int,2>> configurations;
#if defined(__x86_64__) || defined(_M_X64)
    if(!infinity::sawAvx2Available()){std::cout<<"CPU lacks AVX2, retaining prior x64 kernels\n";return 0;}
    configurations={{0,8}};
#elif defined(__aarch64__) || defined(_M_ARM64)
    configurations={{0,8},{1,8},{37,8},{37,16}};
    // Prepare full diagnostic bank once before all timed comparisons.
    p->useCandidate13ForTesting(5);p->useCandidate13ForTesting(1);
#endif
    const auto maxError=[](const Result& a,const Result& b){
     if(a.samples.size()!=b.samples.size())throw std::runtime_error("kernel PCM size mismatch");
     double err=0;for(size_t i=0;i<a.samples.size();++i)err=std::max(err,std::abs(double(a.samples[i])-b.samples[i]));return err;
    };
    int failures=0;
    for(int rate:{44100,48000,96000})for(auto config:configurations)for(int scenario:{0,1,2}){
     const int wave=config[0],taps=config[1],notes=scenario==0?4:8;
     const int block=rate==44100?64:rate==48000?128:256;
     const int mode=wave==0?3:wave==1?4:5;const int family=mode-3;
     auto a=capture(rate,block,wave,taps,notes,scenario,1,true);
     auto b=capture(rate,block,wave,taps,notes,scenario,mode,true);
     auto b2=capture(rate,block,wave,taps,notes,scenario,mode,true);
     auto a2=capture(rate,block,wave,taps,notes,scenario,1,true);
     const double err=maxError(a,b),repeatErr=maxError(a2,b2);
     bool coverage=a.rendered==0&&a2.rendered==0&&b.rendered!=0&&b2.rendered!=0&&
         b.tapFrames>=8*b.rendered&&b.tapFrames<=16*b.rendered&&b2.tapFrames>=8*b2.rendered&&b2.tapFrames<=16*b2.rendered&&
         b.family[size_t(family)]==b.rendered&&b2.family[size_t(family)]==b2.rendered;
     bool parity=err==0&&repeatErr==0&&a.peakActive==b.peakActive&&a.peakReleased==b.peakReleased&&
         a2.peakActive==b2.peakActive&&a2.peakReleased==b2.peakReleased&&b.peakActive>=notes;
     long long first=-1;double nullEnergy=0;
     for(size_t i=0;i<a.samples.size();++i){
         const double d=double(a.samples[i])-b.samples[i];nullEnergy+=d*d;
         if(d!=0&&first<0)first=static_cast<long long>(i);
     }
     const double nullRms=std::sqrt(nullEnergy/std::max(size_t(1),a.samples.size()));
     a.timings.insert(a.timings.end(),a2.timings.begin(),a2.timings.end());
     b.timings.insert(b.timings.end(),b2.timings.begin(),b2.timings.end());
     const double deadline=1000.*block/rate;
     csv<<rate<<','<<block<<','<<wave<<','<<taps<<','<<notes<<','<<scenario<<','<<mean(a.timings)<<','<<mean(b.timings);
     for(double q:{.5,.95,.99,.999,1.})csv<<','<<pct(a.timings,q)<<','<<pct(b.timings,q);
     csv<<','<<a.misses+a2.misses<<','<<b.misses+b2.misses<<','<<deadline<<','<<a.peakActive<<','<<b.peakActive
       <<','<<a.peakReleased<<','<<b.peakReleased<<','<<b.rendered+b2.rendered<<','<<b.tapFrames+b2.tapFrames
       <<','<<deadline-pct(a.timings,1)<<','<<deadline-pct(b.timings,1)<<','<<err<<','<<repeatErr<<','<<b.family[0]+b2.family[0]<<','<<b.family[1]+b2.family[1]<<','<<b.family[2]+b2.family[2]<<','<<coverage<<','<<parity<<','<<first<<','<<nullRms<<'\n';
     csv.flush();
     if(!coverage||!parity){
       ++failures;
       std::cerr<<"Kernel gate FAILURE rate="<<rate<<" wave="<<wave<<" taps="<<taps
          <<" scenario="<<scenario<<" mode="<<mode<<" coverage="<<coverage<<" parity="<<parity
          <<" max_abs="<<err<<" repeat_max_abs="<<repeatErr<<" first="<<first<<" null_rms="<<nullRms
          <<" family_counts="<<b.family[0]<<"/"<<b.family[1]<<"/"<<b.family[2]<<"\n";
     }
    }
    return failures?1:0;
 }catch(const std::exception& e){std::cerr<<"candidate 13 native probe: "<<e.what()<<'\n';return 1;}
}
}

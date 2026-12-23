#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/UnisonSawAvx2.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
namespace candidate25Diagnostic0928 {
struct Fixture{int rate,block,wave,filter;};
struct Render{
    std::vector<float> audio;std::vector<double> times;
    std::array<uint64_t,9> c24{};
    uint64_t c25=0;int active=0,released=0,misses=0;
};
inline int run(const juce::File& dir){
 try{
    dir.createDirectory();
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityCandidate25",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
    auto set=[&](const juce::String& id,float x){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(x));};
    std::ofstream csv(dir.getChildFile("native-temporal-paired.csv").getFullPathName().toStdString());
    std::ofstream raw(dir.getChildFile("native-temporal-raw.csv").getFullPathName().toStdString());
    if(!csv||!raw)throw std::runtime_error("Cannot open paired timing logs");
    csv<<std::setprecision(12)<<"rate,block,wave,filter,comparison,pair,method,mean,p50,p95,p99,p999,max,deadline,slack,misses,blocks,active,released,c24tiles,c24full,c24frames,c24pairnotes,c24fullpairnotes,c24fallback,c24retire,c24immediate,c24peak,c25stacks,c25taps,exact_and_coverage\n";
    raw<<std::setprecision(12)<<"rate,block,wave,filter,comparison,pair,method,callback,ms,active,released\n";
    constexpr int chord[]{48,52,55,57,60,64,67,69};
    const auto capture=[&](const Fixture& f,int mode,int pair,int comparison){
       p->loadPreset(0);p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
       for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","analogueLabEnabled","analoguePulseDrift","analogueCharacter","analogueFilterSpread","filterKeyTrack","filterEnvAmount","filterInputDrive","levelMatch","ampVelocity","characterFilterMode","motionDepth","drive","filterVelocity"})set(id,0);
       for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled","stereoFilterUpgrade"})set(id,1);
       set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
       set("wave",float(f.wave));set("osc2Wave",f.wave==0?0:38);
       set("independentWTPos",1);set("wavetableScan",f.wave==0?0.f:.37f);set("osc2WTPos",f.wave==0?0.f:.63f);
       set("osc1Unison",16);set("osc2Unison",16);
       if(p->state.getRawParameterValue("osc1Unison")->load()!=16.f||p->state.getRawParameterValue("osc2Unison")->load()!=16.f)
          throw std::runtime_error("Requested 16+16 taps not applied");
       set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);set("osc1Width",.9f);set("osc2Width",.9f);
       set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
       set("attack",.025f);set("release",3.5f);set("ampSustain",1);set("cutoff",12000);set("res",.42f);set("filterMode",float(f.filter));
       for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
       p->useCandidate14ForTesting(0);p->useEconomyOversamplingForTesting(false);
       p->prepareToPlay(f.rate,f.block);p->useSparseUnisonForTesting(false);
       p->useCandidate16ForTesting(0);p->useCandidate17ForTesting(0);
       p->useCandidate24ForTesting(mode!=0);p->useCandidate25ForTesting(mode==2);
       juce::AudioBuffer<float> audio(2,f.block);juce::MidiBuffer midi;midi.ensureSize(4096);
       const int blocks=(f.rate*6+f.block-1)/f.block;
       Render r;r.audio.reserve(size_t(blocks)*f.block*2);r.times.reserve(blocks);
       rtalloc::Counts allocations;int shift=0;int event=0;
       const double deadline=1000.*f.block/f.rate;
       for(int b=0;b<blocks;++b){
          midi.clear();
          if(b==0)for(int n:chord)midi.addEvent(juce::MidiMessage::noteOn(1,n,.8f),0);
          if(event<7&&b>0&&int64_t(b)*f.block>=int64_t(event+1)*f.rate/2){
             for(int n:chord)midi.addEvent(juce::MidiMessage::noteOff(1,n+shift),f.block/4);
             shift=(++event*3)%12;
             for(int n:chord)midi.addEvent(juce::MidiMessage::noteOn(1,n+shift,.8f),f.block/2);
          }
          auto t=std::chrono::steady_clock::now();
          {rtalloc::Scope count(allocations);p->processBlock(audio,midi);}
          const auto dt=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
          const auto voices=p->activeVoiceCountsForTesting();
          r.active=std::max(r.active,voices[0]);r.released=std::max(r.released,voices[1]);
          r.times.push_back(dt);r.misses+=dt>deadline;
          raw<<f.rate<<','<<f.block<<','<<f.wave<<','<<f.filter<<','<<comparison<<','<<pair<<','<<mode<<','<<b<<','<<dt<<','<<voices[0]<<','<<voices[1]<<'\n';
          for(int i=0;i<f.block;++i)for(int c=0;c<2;++c){const float v=audio.getSample(c,i);if(!std::isfinite(v))throw std::runtime_error("Nonfinite output");r.audio.push_back(v);}
       }
       r.c24=p->candidate24CountsForTesting();r.c25=p->candidate25StackFramesForTesting();
       p->useCandidate25ForTesting(false);p->useCandidate24ForTesting(false);p->releaseResources();
       if(allocations.allocations||allocations.deallocations||allocations.bytes)throw std::runtime_error("Audio callback allocated or deallocated");
       return r;
    };
    auto row=[&](const Fixture& f,const Render& r,int pair,int mode,int comparison,bool exact){
        auto t=r.times;std::sort(t.begin(),t.end());auto q=[&](double p){return t[std::min(t.size()-1,size_t(std::ceil(p*t.size())-1))];};
        const double deadline=1000.*f.block/f.rate;
        csv<<f.rate<<','<<f.block<<','<<f.wave<<','<<f.filter<<','<<comparison<<','<<pair<<','<<mode<<','<<std::accumulate(t.begin(),t.end(),0.)/t.size();
        for(double p:{.5,.95,.99,.999,1.})csv<<','<<q(p);
        csv<<','<<deadline<<','<<deadline-t.back()<<','<<r.misses<<','<<t.size()<<','<<r.active<<','<<r.released;
        for(auto v:r.c24)csv<<','<<v;
        csv<<','<<r.c25<<','<<16*r.c25<<','<<exact<<'\n';csv.flush();
    };
    int failures=0;
    for(int rate:{44100,48000,96000})for(int wave:{0,37}){
       Fixture f{rate,128,wave,1};
       for(int compare=1;compare<=(wave==0?1:2);++compare)for(int pair=0;pair<4;++pair){
          const int baseline=compare-1;
          Render a,b;
          if(pair%2==0){a=capture(f,baseline,pair,compare);b=capture(f,compare,pair,compare);}
          else{b=capture(f,compare,pair,compare);a=capture(f,baseline,pair,compare);}
          const bool exact=a.audio.size()==b.audio.size()&&std::memcmp(a.audio.data(),b.audio.data(),a.audio.size()*sizeof(float))==0&&a.active==b.active&&a.released==b.released&&
            a.active==24&&a.released>=16&&b.c24[4]>0&&b.c24[8]==24&&
            (baseline!=0||a.c24[0]==0)&&a.c25==0&&
            (compare==1?b.c25==0:b.c25>0);
          row(f,a,pair,baseline,compare,exact);row(f,b,pair,compare,compare,exact);
          if(!exact)++failures;
       }
    }
    return failures?1:0;
 }catch(const std::exception& e){std::cerr<<"C25 temporal diagnostic: "<<e.what()<<'\n';return 1;}
}
}

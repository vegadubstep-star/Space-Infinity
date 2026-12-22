#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/UnisonSawAvx2.h"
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
namespace candidate17Dispatch0928 {
struct Render {
    std::vector<float> audio;
    std::vector<double> times;
    std::array<uint64_t,2> counts{};
    int misses=0,active=0,released=0;
};
struct Fixture {int rate,block,wave,scenario,filter;};
inline int run(const juce::File& dir){
 try {
    dir.createDirectory();
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityCandidate17",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
    const auto set=[&](const juce::String& id,float x){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());par->setValueNotifyingHost(par->convertTo0to1(x));};
    std::ofstream csv(dir.getChildFile("specialization-native.csv").getFullPathName().toStdString());
    if(!csv)throw std::runtime_error("Cannot create pipeline report");
    csv<<std::setprecision(12)<<"rate,block,wave,taps_per_osc,notes,scenario,initial_filter,mode,prior_mean_ms,new_mean_ms,prior_p50_ms,new_p50_ms,prior_p95_ms,new_p95_ms,prior_p99_ms,new_p99_ms,prior_p999_ms,new_p999_ms,prior_max_ms,new_max_ms,prior_misses,new_misses,deadline_ms,prior_active,new_active,prior_released,new_released,specialized_internal_frames,generic_internal_frames,prior_min_slack_ms,new_min_slack_ms,max_abs_error,repeat_max_abs_error,coverage,parity\n";
    constexpr int chord[]{36,43,48,51,55,58,60,63};
    const auto capture=[&](const Fixture& f,int mode){
       p->loadPreset(0);p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
       for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","analogueLabEnabled","analoguePulseDrift","analogueCharacter","analogueFilterSpread","filterKeyTrack","filterEnvAmount","filterInputDrive","levelMatch","ampVelocity","characterFilterMode","motionDepth","drive","filterVelocity"})set(id,0);
       for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled","stereoFilterUpgrade"})set(id,1);
       set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
       set("wave",float(f.wave));set("osc2Wave",0);
       set("osc1Unison",16);set("osc2Unison",16);
       if(p->state.getRawParameterValue("osc1Unison")->load()!=16.f||p->state.getRawParameterValue("osc2Unison")->load()!=16.f)
          throw std::runtime_error("Requested 16+16 taps not applied");
       set("osc1Blend",.75f);set("osc2Blend",.75f);set("osc1Detune",.75f);set("osc2Detune",.75f);set("osc1Width",.9f);set("osc2Width",.9f);
       set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
       set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("res",.42f);set("filterMode",float(f.filter));
       for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
       p->useCandidate14ForTesting(0);p->useEconomyOversamplingForTesting(false);p->prepareToPlay(f.rate,f.block);p->useSparseUnisonForTesting(true);p->useCandidate16ForTesting(0);p->useCandidate17ForTesting(mode);
       juce::AudioBuffer<float> audio(2,f.block);juce::MidiBuffer midi;midi.ensureSize(4096);
       const int blocks=(f.rate*(f.scenario?2:1)+f.block-1)/f.block;
       Render r;r.audio.reserve(size_t(blocks)*f.block*2);r.times.reserve(blocks);
       rtalloc::Counts allocations;const double deadline=1000.*f.block/f.rate;int shift=0;
       for(int b=0;b<blocks;++b){
          midi.clear();
          if(b==0)for(int n:chord)midi.addEvent(juce::MidiMessage::noteOn(1,n,.8f),0);
          if(f.scenario&&f.scenario!=4&&b>0&&(b==blocks/8||b==blocks/4||b==3*blocks/8||b==blocks/2)){
            for(int n:chord)midi.addEvent(juce::MidiMessage::noteOff(1,n+shift),f.block/4);
            shift=(shift+2)%7;
            for(int n:chord)midi.addEvent(juce::MidiMessage::noteOn(1,n+shift,.8f),f.block/2);
          }
          // Controlled cutoff automation: no parameter or voice reset; the
          // memo must not share independently acquired filter anchors.
          if(f.scenario)set("cutoff",float(7500+5800*std::sin(double(b)*.023)));
          if(f.scenario==3){
            if(b==blocks/10){set("osc1Warp",1);set("osc1WarpAmount",.45f);}
            if(b==3*blocks/10)set("osc1Warp",0);
            if(b==4*blocks/10){set("osc2Warp",2);set("osc2WarpAmount",.35f);}
            if(b==6*blocks/10)set("osc2Warp",0);
          }
          if(f.scenario==4){
            // Existing synth and sample notes overlap. A parameter-only
            // guard would wrongly enter specialization when source returns to synth.
            if(b==blocks/10){set("source",1);for(int n:chord)midi.addEvent(juce::MidiMessage::noteOn(1,n+12,.35f),f.block/3);}
            if(b==3*blocks/10){set("source",0);for(int n:chord)midi.addEvent(juce::MidiMessage::noteOff(1,n+12),f.block/4);}
            if(b==blocks/2){for(int n:chord)midi.addEvent(juce::MidiMessage::noteOff(1,n+12),f.block/3);}
          }
          if(f.scenario==2){
            if(b==blocks/10)set("filterMode",4);
            if(b==2*blocks/10)set("stereoFilterUpgrade",0);
            if(b==3*blocks/10){set("stereoFilterUpgrade",1);set("filterMode",2);}
            if(b==4*blocks/10){set("analogueCharacter",.35f);set("filterMode",0);}
            if(b==5*blocks/10){set("analogueCharacter",0);set("filterInputDrive",.2f);}
            if(b==6*blocks/10){set("filterInputDrive",0);set("filterMode",6);}
            if(b==7*blocks/10){set("filterMode",3);set("filterKeyTrack",.5f);}
            if(b==8*blocks/10){set("filterKeyTrack",0);set("filterMode",1);set("osc1Detune",.32f);}
            if(b==9*blocks/10)set("osc1Detune",.75f);
          }
          const auto start=std::chrono::steady_clock::now();
          {rtalloc::Scope count(allocations);p->processBlock(audio,midi);}
          const double dt=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
          r.times.push_back(dt);r.misses+=dt>deadline;
          const auto voices=p->activeVoiceCountsForTesting();r.active=std::max(r.active,voices[0]);r.released=std::max(r.released,voices[1]);
          for(int i=0;i<f.block;++i)for(int c=0;c<2;++c){const float v=audio.getSample(c,i);if(!std::isfinite(v))throw std::runtime_error("Nonfinite pipeline output");r.audio.push_back(v);}
       }
       r.counts=p->candidate17CountsForTesting();p->useCandidate17ForTesting(0);p->releaseResources();
       if(allocations.allocations||allocations.deallocations||allocations.bytes)throw std::runtime_error("Pipeline callback allocated or deallocated");
       return r;
    };
    const auto maxError=[](const Render& a,const Render& b){
       if(a.audio.size()!=b.audio.size())throw std::runtime_error("Pipeline sample count mismatch");
       double err=0;for(size_t i=0;i<a.audio.size();++i)err=std::max(err,std::abs(double(a.audio[i])-b.audio[i]));return err;
    };
    const auto pct=[](std::vector<double> t,double q){std::sort(t.begin(),t.end());return t[std::min(t.size()-1,size_t(std::ceil(q*t.size())-1))];};
    const auto mean=[](const std::vector<double>& t){return std::accumulate(t.begin(),t.end(),0.)/t.size();};
    const Fixture fixtures[]{
        {44100,64,0,0,0},{44100,128,37,1,1},
        {48000,128,0,1,1},{48000,128,37,1,4},{48000,256,0,2,1},{48000,128,0,3,1},{48000,128,37,4,1},
        {96000,128,0,1,4},{96000,128,37,1,0},{96000,256,37,2,1}
    };
    int failures=0;
    constexpr int mode=2;
    for(auto fixture:fixtures){
       auto a=capture(fixture,1),b=capture(fixture,mode),b2=capture(fixture,mode),a2=capture(fixture,1);
       const double e=maxError(a,b),e2=maxError(a2,b2);
       const bool mixed=fixture.scenario>=3;
       const bool counts=a.counts[0]==0&&a2.counts[0]==0&&
           a.counts[1]==2*a.audio.size()&&a2.counts[1]==2*a2.audio.size()&&b.counts[0]>0&&b2.counts[0]>0&&
           (b.counts[0]+b.counts[1]==a.counts[1])&&(b2.counts[0]+b2.counts[1]==a2.counts[1])&&
           (!mixed||(b.counts[1]>0&&b2.counts[1]>0))&&
           (mixed||(b.counts[1]==0&&b2.counts[1]==0));
       const bool parity=e==0&&e2==0&&a.active==b.active&&a.released==b.released&&
            a2.active==b2.active&&a2.released==b2.released&&b.active>=8&&(!fixture.scenario||fixture.scenario==4||(b.active==24&&b.released>=16))&&(fixture.scenario!=4||b.active>=16);
       a.times.insert(a.times.end(),a2.times.begin(),a2.times.end());b.times.insert(b.times.end(),b2.times.begin(),b2.times.end());
       const double deadline=1000.*fixture.block/fixture.rate;
       csv<<fixture.rate<<','<<fixture.block<<','<<fixture.wave<<",16,8,"<<fixture.scenario<<','<<fixture.filter<<','<<mode<<','<<mean(a.times)<<','<<mean(b.times);
       for(double q:{.5,.95,.99,.999,1.})csv<<','<<pct(a.times,q)<<','<<pct(b.times,q);
       csv<<','<<a.misses+a2.misses<<','<<b.misses+b2.misses<<','<<deadline<<','<<a.active<<','<<b.active<<','<<a.released<<','<<b.released
          <<','<<b.counts[0]+b2.counts[0]<<','<<b.counts[1]+b2.counts[1]<<','<<deadline-pct(a.times,1)<<','<<deadline-pct(b.times,1)<<','<<e<<','<<e2<<','<<counts<<','<<parity<<'\n';
       csv.flush();
       if(!counts||!parity){++failures;std::cerr<<"C17 specialization diagnostic failure "<<fixture.rate<<' '<<fixture.wave<<' '<<fixture.scenario<<" mode "<<mode<<" coverage "<<counts<<" parity "<<parity<<" error "<<e<<" / "<<e2<<'\n';}
    }
    return failures?1:0;
 }catch(const std::exception& e){std::cerr<<"C17 specialization diagnostic: "<<e.what()<<'\n';return 1;}
}
}

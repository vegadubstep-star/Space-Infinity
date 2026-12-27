#pragma once
#include "CurrentFactoryFixture.h"
#include "../Source/FilterMatchTrace0928.h"
#include "RtAllocationProbe.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <memory>
#include <stdexcept>
namespace filtermatch0928 {
inline int run(const juce::File& output){
 try{
  output.createDirectory();
  const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityFilterMatch0928",{});
  struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{root};root.createDirectory();
  auto init=std::make_unique<SpaceInfinityProcessor>(root,false);currentfactoryfixture::install(*init);
  const auto entries=init->presetBank().entries();std::vector<int> indices;
  for(size_t i=0;i<entries.size();++i)if(entries[i].bankId==PresetLibrary::currentFactoryBankId&&entries[i].file.isNotEmpty())indices.push_back(int(i));
  if(indices.size()!=119)throw std::runtime_error("expected 119 exact installed factory inputs");init.reset();
  std::ofstream csv(output.getChildFile("match-windows.csv").getFullPathName().toStdString()),summary(output.getChildFile("match-summary.csv").getFullPathName().toStdString());
  csv<<std::setprecision(17)<<"pair,match,mode,voiceMode,upgrade,rate,block,window,frames,enabledFrames,visits,shared,invalid,primaryHash,input,output,pre,post,gainMean,gainMin,gainMax,targetMin,targetMax,smoothMin,smoothMax\n";
  summary<<std::setprecision(17)<<"pair,match,mode,voiceMode,upgrade,rate,block,ages,visits,invalid,active,callbacks,misses,p99,maxMs,alloc,frees,peak,rms,step\n";
  int pairs=0,cases=0,hardFails=0;
  auto runPair=[&](int mode,int voiceMode,int upgrade,int rate,int block){
   ++pairs;
   for(int on:{0,1}){
    auto p=std::make_unique<SpaceInfinityProcessor>(root,false);
    if(p->presetBank().entries().size()<=size_t(indices.front())||p->presetBank().entries()[size_t(indices.front())].key!=entries[size_t(indices.front())].key)throw std::runtime_error("bank identity changed");
    if(p->loadBankPreset(indices.front()).failed())throw std::runtime_error("state load failed");
    auto set=[&](const juce::String& id,float v){auto* a=p->state.getParameter(id);if(!a)throw std::runtime_error(id.toStdString());a->setValueNotifyingHost(a->convertTo0to1(v));};
    p->suiteFx().reset();
    for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","patternMode","filterEnvAmount","filterVelocity","filterKeyTrack","motionDepth","soundLife","analogueFilterSpread","designerLfo1Enabled","designerLfo2Enabled","designerLfo3Enabled","vibratoEnabled","analogueCharacter","analogueLabEnabled","pitchEnvAmount","glideTime","source","wave","osc2Enabled","noiseLevel","subLevel","subEnabled","filter2Mode","filterInputDrive","drive","masterOctave","osc1Octave","osc1Semitone","ensembleUnison","sampleOscEnabled"})set(id,0);
    for(int i=0;i<8;++i)for(int j=0;j<3;++j)set(SpaceInfinityProcessor::modulationRouteId(i,j,false),0);
    for(int i=0;i<11;++i)for(int j=0;j<16;++j)p->assignFlexibleSource(i,j,-1);
    if(p->hasFlexibleModulationRoutes())throw std::runtime_error("flexible routes remain");
    set("osc1Enabled",1);set("routeA",1);set("osc1Unison",1);set("manualUnison",1);set("modernUnison",1);set("cleanVCO",1);set("osc1Gain",0);
    set("osc1Warp",0);set("osc1PhaseReset",1);set("ampTimed",1);set("ampSustain",1);set("attack",.003f);set("release",.03f);set("declickEnabled",1);
    set("cutoff",450);set("res",.2f);set("voiceMode",float(voiceMode));set("analogueUpgrade",float(upgrade));set("levelMatch",float(on));
    set("filterMode",float(mode));set("characterFilterMode",0);
    p->prepareToPlay(rate,block);
    if(p->rateArchitectureForTesting()!=1)throw std::runtime_error("wrong shipped native rate");
    juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
    struct Message{int at,note;bool on;};std::vector<Message> events;
    auto add=[&](double sec,int note,bool held){events.push_back({int(sec*rate),note,held});};
    // Learn at a high note, descend to low note, return; repeated same
    // note, articulated short notes, then overlapping legato/chord changes.
    add(.05,81,true);add(1.15,81,false);add(1.18,45,true);add(2.28,45,false);add(2.31,81,true);add(3.41,81,false);
    for(int k=0;k<8;++k){const int note=k<4?57:(k%2?45:81);add(3.5+.13*k,note,true);add(3.555+.13*k,note,false);}
    add(4.62,81,true);add(4.80,45,true);add(5.10,81,false);add(5.25,69,true);add(5.45,45,false);add(5.65,69,false);
    add(5.75,48,true);add(5.75,55,true);add(5.85,60,true);add(6.05,48,false);add(6.1,55,false);add(6.15,60,false);
    std::stable_sort(events.begin(),events.end(),[](const Message& a,const Message& b){return a.at<b.at;});
    const int callbacks=(rate*7+block-1)/block;Trace t(uint64_t(callbacks)*block,uint64_t(rate/100));
    std::vector<double> times;times.reserve(size_t(callbacks));rtalloc::Counts rt;size_t next=0;int misses=0,active=0,nonfinite=0;
    float peak=0,step=0,priorL=0,priorR=0;double energy=0;
    for(int k=0;k<callbacks;++k){
      const int start=k*block;midi.clear();while(next<events.size()&&events[next].at<start+block){const auto e=events[next++];midi.addEvent(e.on?juce::MidiMessage::noteOn(1,e.note,.78f):juce::MidiMessage::noteOff(1,e.note),e.at-start);}
      audio.clear();const auto begin=std::chrono::steady_clock::now();
      {Scope scope(t);rtalloc::Scope allocations(rt);p->processBlock(audio,midi);}
      const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();times.push_back(ms);misses+=ms>1000.*block/rate;active=std::max(active,p->figBugActiveNotesForTesting());
      for(int s=0;s<block;++s){const float l=audio.getSample(0,s),r=audio.getSample(1,s);if(!std::isfinite(l)||!std::isfinite(r)){++nonfinite;continue;}peak=std::max({peak,std::abs(l),std::abs(r)});step=std::max({step,std::abs(l-priorL),std::abs(r-priorR)});priorL=l;priorR=r;energy+=double(l)*l+double(r)*r;}
    }
    uint64_t visits=0,enabledFrames=0,invalid=t.overflow+nonfinite;
    for(size_t i=0;i<t.windows.size();++i){const auto& w=t.windows[i];visits+=w.visits;enabledFrames+=w.enabledFrames;invalid+=w.invalid;
      csv<<pairs<<','<<on<<','<<mode<<','<<voiceMode<<','<<upgrade<<','<<rate<<','<<block<<','<<i<<','<<w.frames<<','<<w.enabledFrames<<','<<w.visits<<','<<w.shared<<','<<w.invalid<<','<<w.hash<<','<<w.input<<','<<w.output<<','<<w.pre<<','<<w.post<<','<<w.gainSum/std::max(uint64_t(1),w.frames)<<','<<w.loGain<<','<<w.hiGain<<','<<(w.visits?w.loTarget:0)<<','<<w.hiTarget<<','<<(w.visits?w.loSmooth:0)<<','<<w.hiSmooth<<'\n';}
    std::sort(times.begin(),times.end());
    summary<<pairs<<','<<on<<','<<mode<<','<<voiceMode<<','<<upgrade<<','<<rate<<','<<block<<','<<t.age<<','<<visits<<','<<invalid<<','<<active<<','<<callbacks<<','<<misses<<','<<times[std::min(times.size()-1,size_t(times.size()*.99))]<<','<<times.back()<<','<<rt.allocations<<','<<rt.deallocations<<','<<peak<<','<<std::sqrt(energy/(2.*callbacks*block))<<','<<step<<'\n';csv.flush();summary.flush();
    if(enabledFrames!=(on?t.age:0)||invalid||!visits||!active||next!=events.size()||t.age!=uint64_t(callbacks)*block)++hardFails;
    ++cases;std::cout<<"FILTER_MATCH "<<cases<<" pair="<<pairs<<" match="<<on<<" mode="<<mode<<" voiceMode="<<voiceMode<<" upgrade="<<upgrade<<" rate="<<rate<<" block="<<block<<" visits="<<visits<<" invalid="<<invalid<<std::endl;
   }
  };
  for(int mode:{0,1,4,5,6})for(int voiceMode:{0,1,2})for(int upgrade:{0,1})runPair(mode,voiceMode,upgrade,48000,128);
  for(int rate:{44100,96000})for(int mode:{0,5,6})for(int voiceMode:{0,2})runPair(mode,voiceMode,1,rate,rate==44100?256:512);
  std::cout<<"FILTER_MATCH_RESULT pairs="<<pairs<<" cases="<<cases<<" hardFails="<<hardFails<<std::endl;
  return pairs==42&&cases==84&&hardFails==0?0:1;
 }catch(const std::exception& e){std::cerr<<"FILTER_MATCH_ERROR "<<e.what()<<std::endl;return 1;}
}
}

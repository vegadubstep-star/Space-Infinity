#pragma once
#include "CurrentFactoryFixture.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
namespace padbank0928 {
inline int run(){
 try {
  const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityPadBank0928",{});
  struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{root};root.createDirectory();
  const auto original=juce::File(juce::String(std::getenv("PAD_BANK_BASELINE")));
  const auto revised=currentfactoryfixture::root().getChildFile("Space-Infinity-Factory-Batch.zip");
  if(!original.existsAsFile()||!revised.existsAsFile())throw std::runtime_error("pad migration inputs");
  {
   auto p=std::make_unique<SpaceInfinityProcessor>(root,false);auto& lib=p->presetBank();int n=0;
   if(lib.importBank(original,n,nullptr,true).failed()||n!=119)throw std::runtime_error("old bank import");
   auto before=lib.entries();
   if(lib.importBank(revised,n,nullptr,true).failed()||n!=26)throw std::runtime_error("pad migration must replace exactly 26 states");
   if(lib.entries().size()!=before.size())throw std::runtime_error("preset count changed");
   for(const auto& e:before){
     if(e.file.isNotEmpty()&&!root.getChildFile(e.file).existsAsFile())throw std::runtime_error("missing preset file");
     if(std::none_of(lib.entries().begin(),lib.entries().end(),[&](const auto& newEntry){return e.key==newEntry.key&&e.name==newEntry.name&&e.category==newEntry.category;}))throw std::runtime_error("preset identity changed");
   }
   int back=root.getChildFile("Backups").findChildFiles(juce::File::findFiles,false,"*.sipreset").size();
   if(back!=26)throw std::runtime_error("old pad backup count");
   std::cout<<"PAD_MIGRATION_PASS old=119 replaced=26 backups="<<back<<" unchanged=93"<<std::endl;
  }
  auto probe=std::make_unique<SpaceInfinityProcessor>(root,false);
  std::vector<juce::String> names;
  for(const auto& e:probe->presetBank().entries())if(e.category=="Pads")names.push_back(e.name);
  if(names.size()!=26)throw std::runtime_error("Expected 26 pads");
  probe.reset();
  constexpr int rate=48000,block=512,blocks=480;
  constexpr int transition=120,off=270;
  constexpr double budget=1000.*block/rate;
  int failed=0;
  for(const auto& name:names)for(bool wet:{false,true}){
   auto p=std::make_unique<SpaceInfinityProcessor>(root,false);
   int index=-1;const auto& entries=p->presetBank().entries();
   for(size_t i=0;i<entries.size();++i)if(entries[i].name==name){index=int(i);break;}
   if(index<0||p->loadBankPreset(index).failed())throw std::runtime_error("Pad load failed");
   auto val=[&](const char* id){auto* v=p->state.getRawParameterValue(id);if(!v)throw std::runtime_error(id);return v->load();};
   auto set=[&](const char* id,float value){auto* v=p->state.getParameter(id);if(!v)throw std::runtime_error(id);v->setValueNotifyingHost(v->convertTo0to1(value));};
   const int ua=int(val("osc1Unison")),ub=int(val("osc2Unison"));
   if(ua<1||ub<1||ua>8||ub>8)throw std::runtime_error("pad unison out of scope");
   if(!wet){p->suiteFx().reset();for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","patternMode"})set(id,0);}
   p->prepareToPlay(rate,block);
   if(p->rateArchitectureForTesting()!=1)throw std::runtime_error("not the qualified native-rate default");
   juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
   // Two original four-note chords, overlapping the actual release tails, no voice cap or detune overrides.
   const int a[]={48,55,60,63},b[]={50,57,62,65};
   const float da=val("osc1Detune"),db=val("osc2Detune");
   std::vector<double> times;times.reserve(blocks);rtalloc::Counts rt;
   int misses=0,fullMiss=0,active=0,overlap=0;
   float peak=0,step=0,prevL=0,prevR=0;
   double el=0,er=0,lr=0,motion[6]{},meanL=0,meanR=0;
   juce::AudioBuffer<float> audition(2,block*blocks);
   for(int k=0;k<blocks;++k){
    midi.clear();
    if(k==0)for(int n:a)midi.addEvent(juce::MidiMessage::noteOn(1,n,.78f),0);
    if(k==transition){for(int n:a)midi.addEvent(juce::MidiMessage::noteOff(1,n),0);for(int n:b)midi.addEvent(juce::MidiMessage::noteOn(1,n,.78f),64);}
    if(k==off)for(int n:b)midi.addEvent(juce::MidiMessage::noteOff(1,n),0);
    // Small performance detune edits in wet pass; dry pass is authored, untouched.
    if(wet&&k%16==0&&k<off){
      const float v=.025f*std::sin(float(k)*.061f);
      if(ua>1)set("osc1Detune",juce::jlimit(0.f,1.f,da+v));
      if(ub>1)set("osc2Detune",juce::jlimit(0.f,1.f,db-v));
    }
    audio.clear();const auto start=std::chrono::steady_clock::now();
    {rtalloc::Scope scope(rt);p->processBlock(audio,midi);}
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    times.push_back(ms);misses+=ms>budget;
    const int n=p->figBugActiveNotesForTesting();active=std::max(active,n);
    if(n>=8){++overlap;fullMiss+=ms>budget;}
    for(int j=0;j<block;++j){
     const float l=audio.getSample(0,j),r=audio.getSample(1,j);
     if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("non-finite pad audio");
     peak=std::max({peak,std::abs(l),std::abs(r)});step=std::max({step,std::abs(l-prevL),std::abs(r-prevR)});
     prevL=l;prevR=r;el+=l*l;er+=r*r;lr+=l*r;meanL+=l;meanR+=r;
     motion[k/(blocks/6)]+=l*l+r*r;
    }
    if(wet)for(int ch=0;ch<2;++ch)audition.copyFrom(ch,k*block,audio,ch,0,block);
   }
   std::sort(times.begin(),times.end());
   const double rms=std::sqrt((el+er)/(2.*blocks*block)),corr=lr/std::max(1e-15,std::sqrt(el*er));
   const double mono=std::sqrt(std::max(0.,(el+er+2*lr)/(2*std::max(1e-15,el+er))));
   const double balance=10*std::log10(std::max(1e-15,el)/std::max(1e-15,er));
   const auto tap=p->figBugTapSamplesByOscillatorForTesting();
   const bool pass=active==8&&overlap>0&&misses==0&&fullMiss==0&&rt.allocations==0&&rt.deallocations==0&&rms>.006&&peak<.99f&&step<.8f&&mono>.45&&std::abs(balance)<4.5&&std::abs(meanL/(blocks*block))<.01&&std::abs(meanR/(blocks*block))<.01;
   std::cout<<"PAD_BANK "<<(wet?"wet":"dry")<<" | "<<name<<" | taps="<<ua<<","<<ub<<" max_active="<<active<<" overlap="<<overlap<<" p50="<<times[times.size()/2-1]<<" p99="<<times[size_t(times.size()*.99)-1]<<" max="<<times.back()<<" budget="<<budget<<" misses="<<misses<<"/"<<blocks<<" overlap_misses="<<fullMiss<<" alloc="<<rt.allocations<<" frees="<<rt.deallocations<<" peak="<<peak<<" rms="<<rms<<" step="<<step<<" mono="<<mono<<" corr="<<corr<<" balance_db="<<balance<<" tapA="<<tap[0]<<" tapB="<<tap[1]<<" motion=";
   for(int i=0;i<6;++i)std::cout<<(i?",":"")<<std::sqrt(motion[i]/(2.*(blocks/6)*block));
   std::cout<<" pass="<<pass<<std::endl;
   if(!pass)++failed;
   if(wet){
    if(const char* output=std::getenv("PAD_AUDITION_DIR")){
     const auto dir=juce::File(juce::String(output));dir.createDirectory();
     const auto file=dir.getChildFile(name+".wav");file.deleteFile();
     auto stream=file.createOutputStream();juce::WavAudioFormat wav;
     auto writer=std::unique_ptr<juce::AudioFormatWriter>(wav.createWriterFor(stream.get(),rate,2,24,{},0));
     if(!writer)throw std::runtime_error("Cannot create pad audition WAV");
     stream.release();if(!writer->writeFromAudioSampleBuffer(audition,0,audition.getNumSamples()))throw std::runtime_error("Cannot write pad audition");
    }
   }
  }
  std::cout<<"PAD_BANK_RESULT cases=52 failures="<<failed<<std::endl;
  return failed?1:0;
 }catch(const std::exception& e){std::cerr<<"PAD_BANK_ERROR "<<e.what()<<std::endl;return 1;}
}
}

#pragma once
#include "CurrentFactoryFixture.h"
#include "../Source/FilterContinuityTrace0928.h"
#include "RtAllocationProbe.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <memory>
#include <vector>
#include <algorithm>
#include <stdexcept>
namespace filteraudit0928 {
inline void emitPoint(std::ostream& out,const Point& p){
 out<<','<<p.age<<','<<p.generation<<','<<p.slot<<','<<p.note<<','<<p.mode<<','<<p.stage<<','<<p.released<<','<<p.shared<<','<<p.target<<','<<p.smooth<<','<<p.base<<','<<p.env<<','<<p.mod<<','<<p.amount<<','<<p.amp<<','<<p.res;
}
inline void pointHeader(std::ostream& out,const char* prefix){
 for(auto k:{"age","generation","slot","note","mode","stage","released","shared","target","smooth","base","env","mod","amount","amp","res"})out<<','<<prefix<<'_'<<k;
}
inline int run(const juce::File& output){
 try{
  output.createDirectory();
  const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityFilterAudit0928",{});
  struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{root};root.createDirectory();
  auto init=std::make_unique<SpaceInfinityProcessor>(root,false);currentfactoryfixture::install(*init);
  const auto entries=init->presetBank().entries();std::vector<int> indices;
  for(size_t i=0;i<entries.size();++i)if(entries[i].bankId==PresetLibrary::currentFactoryBankId&&entries[i].file.isNotEmpty())indices.push_back(int(i));
  if(indices.size()!=119)throw std::runtime_error("expected exactly 119 installed factory states");
  init.reset();
  std::ofstream csv(output.getChildFile("filter-audit.csv").getFullPathName().toStdString());
  csv<<std::setprecision(9)<<"index,name,category,case,rate,block,mode,filter2,voiceMode,ages,visits,sameGeneration,newGeneration,shared,invalid,staticVisits,maxStaticTarget,maxTarget,maxSmooth,target025,target10,smooth025,smooth10,inputStep,primaryStep,bypassStep,postStep,peak,rms,active,callbacks,misses,p99,maxMs,alloc,frees";
  pointHeader(csv,"target_before");pointHeader(csv,"target_after");pointHeader(csv,"smooth_before");pointHeader(csv,"smooth_after");csv<<"\n";
  int cases=0,hardFails=0,staticExcursions=0;
  auto test=[&](int index,int variant,int rate,int block,int forceMode){
   auto p=std::make_unique<SpaceInfinityProcessor>(root,false);
   if(p->presetBank().entries().size()<=size_t(index)||p->presetBank().entries()[size_t(index)].key!=entries[size_t(index)].key)throw std::runtime_error("preset index identity changed");
   if(p->loadBankPreset(index).failed())throw std::runtime_error("preset state load failed");
   auto val=[&](const char* id){auto* v=p->state.getRawParameterValue(id);if(!v)throw std::runtime_error(id);return v->load();};
   auto set=[&](const char* id,float v){auto* a=p->state.getParameter(id);if(!a)throw std::runtime_error(id);a->setValueNotifyingHost(a->convertTo0to1(v));};
   // 0 = actual untouched wet, 1 = actual dry, 2 = dry frozen cutoff
   // (deliberate diagnostic variant only), 3 = dry frozen + controlled cutoff automation.
   if(variant!=0){p->suiteFx().reset();for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","patternMode"})set(id,0);}
   if(variant>=2){
    for(auto id:{"filterEnvAmount","filterVelocity","filterKeyTrack","motionDepth","soundLife","analogueFilterSpread","designerLfo1Enabled","designerLfo2Enabled","designerLfo3Enabled","vibratoEnabled","levelMatch"})set(id,0);
    for(int i=4;i<8;++i)for(int j=0;j<3;++j){const auto id="modRoute"+std::to_string(i)+"_"+std::to_string(j);set(id.c_str(),0);}
   }
   if(forceMode>=0){set("filterMode",float(std::min(forceMode,6)));set("characterFilterMode",float(std::max(0,forceMode-6)) );}
   const int mode=int(val("characterFilterMode"))>0?int(val("characterFilterMode"))+6:int(val("filterMode"));
   const int secondary=int(val("filter2Mode")),voiceMode=int(val("voiceMode"));
   p->prepareToPlay(rate,block);
   if(p->rateArchitectureForTesting()!=1||p->nativeEdgeQualityRequestedForTesting())throw std::runtime_error("not actual private native rate/edge baseline");
   juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
   struct Message{int at,note;bool on;};
   std::vector<Message> events;
   auto add=[&](double sec,int note,bool on){events.push_back({int(sec*rate),note,on});};
   // Initial distinct short notes, one long note, followed by overlapping
   // chords and fresh retriggers. Exact sample ages independent of host block.
   for(int n=0;n<12;++n){add(.04+n*.095,48+n%5,true);add(.095+n*.095,48+n%5,false);}
   add(1.25,55,true);add(2.30,55,false);
   for(int n:{48,55,60,63}){add(2.32,n,true);add(2.61,n,false);}
   for(int n:{50,57,62,65}){add(2.62,n,true);add(2.92,n,false);}
   for(int n=0;n<4;++n){add(2.96+.08*n,55+n,true);add(3.01+.08*n,55+n,false);}
   std::stable_sort(events.begin(),events.end(),[](const Message& a,const Message& b){return a.at<b.at;});
   const int total=int(rate*4.0),callbacks=(total+block-1)/block;
   Trace t;t.staticAfter=uint64_t(rate/10);
   std::vector<double> ms;ms.reserve(size_t(callbacks));rtalloc::Counts rt;
   size_t next=0;int misses=0,active=0;float peak=0,postStep=0,priorL=0,priorR=0;double energy=0;
   for(int k=0;k<callbacks;++k){
    const int start=k*block;midi.clear();
    while(next<events.size()&&events[next].at<start+block){const auto e=events[next++];midi.addEvent(e.on?juce::MidiMessage::noteOn(1,e.note,.78f):juce::MidiMessage::noteOff(1,e.note),e.at-start);}
    if(variant==3){const float fc=100.f+1800.f*(.5f+.5f*std::sin(float(start)/rate*3.f));set("cutoff",fc);}
    audio.clear();const auto begin=std::chrono::steady_clock::now();
    {Scope scope(t);rtalloc::Scope allocations(rt);p->processBlock(audio,midi);}
    const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();ms.push_back(elapsed);misses+=elapsed>1000.*block/rate;
    active=std::max(active,p->figBugActiveNotesForTesting());
    for(int s=0;s<block;++s){const float l=audio.getSample(0,s),r=audio.getSample(1,s);
     if(!std::isfinite(l)||!std::isfinite(r)){++t.invalid;continue;}
     peak=std::max({peak,std::abs(l),std::abs(r)});postStep=std::max({postStep,std::abs(l-priorL),std::abs(r-priorR)});priorL=l;priorR=r;energy+=double(l)*l+double(r)*r;
    }
   }
   std::sort(ms.begin(),ms.end());
   // Trace overhead means timing is diagnostic only (not CPU qualification).
   std::string name=entries[size_t(index)].name.toStdString(),category=entries[size_t(index)].category.toStdString();
   std::replace(name.begin(),name.end(),',',';');std::replace(category.begin(),category.end(),',',';');
   csv<<index<<','<<name<<','<<category<<','<<variant<<','<<rate<<','<<block<<','<<mode<<','<<secondary<<','<<voiceMode<<','<<t.age<<','<<t.visits<<','<<t.sameGeneration<<','<<t.newGeneration<<','<<t.sharedVisits<<','<<t.invalid<<','<<t.staticVisits<<','<<t.maxStaticTarget<<','<<t.maxTarget<<','<<t.maxSmooth<<','<<t.positiveTarget025<<','<<t.positiveTarget10<<','<<t.positiveSmooth025<<','<<t.positiveSmooth10<<','<<t.maxInputStep<<','<<t.maxPrimaryStep<<','<<t.maxBypassStep<<','<<postStep<<','<<peak<<','<<std::sqrt(energy/(2.*callbacks*block))<<','<<active<<','<<callbacks<<','<<misses<<','<<ms[std::min(ms.size()-1,size_t(ms.size()*.99))]<<','<<ms.back()<<','<<rt.allocations<<','<<rt.deallocations;
   emitPoint(csv,t.targetEvent.before);emitPoint(csv,t.targetEvent.after);emitPoint(csv,t.smoothEvent.before);emitPoint(csv,t.smoothEvent.after);csv<<"\n";csv.flush();
   if(t.invalid||t.visits==0||t.sameGeneration==0||active==0||next!=events.size())++hardFails;
   if(variant==2&&t.maxStaticTarget>1.e-5f)++staticExcursions;
   ++cases;
   std::cout<<"FILTER_AUDIT "<<cases<<' '<<name<<" variant="<<variant<<" mode="<<mode<<" rate="<<rate<<" block="<<block<<" visits="<<t.visits<<" staticExcursions="<<staticExcursions<<" hardFails="<<hardFails<<std::endl;
  };
  // Every byte-exact imported factory preset, original wet and dry, and
  // independent frozen-cutoff diagnostic. No claim full CPU qualification.
  for(int index:indices){test(index,0,48000,512,-1);test(index,1,48000,128,-1);test(index,2,48000,256,-1);}
  // Every primary filter mode, independently at 3 sample rates x 3 buffers.
  // Force only the diagnostic variant on one genuine source preset.
  for(int mode=0;mode<15;++mode)for(int rate:{44100,48000,96000})for(int block:{128,256,512})test(indices.front(),3,rate,block,mode);
  std::cout<<"FILTER_AUDIT_RESULT cases="<<cases<<" hard_fails="<<hardFails<<" static_excursions="<<staticExcursions<<std::endl;
  return cases==492&&hardFails==0?0:1;
 }catch(const std::exception& e){std::cerr<<"FILTER_AUDIT_ERROR "<<e.what()<<std::endl;return 1;}
}
}

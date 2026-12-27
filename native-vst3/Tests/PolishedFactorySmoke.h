#pragma once
#include "CurrentFactoryFixture.h"
#include "../Source/MacroCutoffCue.h"
#include <iostream>
#include <memory>
#include <stdexcept>
namespace polishedfactorytest {
inline int run(){
 try{
  const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityFactory200",{});
  struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{root};root.createDirectory();
  auto p=std::make_unique<SpaceInfinityProcessor>(root,false);
  currentfactoryfixture::install(*p);auto& bank=p->presetBank();
  const auto require=[](bool yes,const char* msg){if(!yes)throw std::runtime_error(msg);};
  juce::String oldKey,editedKey;for(const auto& e:bank.entries())if(e.bankId==PresetLibrary::currentFactoryBankId){if(oldKey.isEmpty())oldKey=e.key;else if(editedKey.isEmpty())editedKey=e.key;}
  require(oldKey.isNotEmpty()&&editedKey.isNotEmpty(),"old fixture absent");
  require(p->loadBankPreset(bank.indexForKey(oldKey)).wasOk(),"old state load");
  juce::MemoryBlock saved;p->getStateInformation(saved);
  const auto cutoff=p->state.getRawParameterValue("cutoff")->load();
  juce::String userKey;require(bank.add("Owner sentinel",saved,userKey).wasOk(),"owner state save");
  require(bank.rename(bank.indexForKey(editedKey),"Owner edited predecessor").wasOk(),"edit old");
  require(p->ensureBundledPresets().wasOk(),"real resource factory import / retirement");
  const auto verify=[&]{int n=0,old=0;for(const auto& e:bank.entries()){n+=e.bankId==PresetLibrary::polishedFactoryBankId;old+=e.bankId==PresetLibrary::currentFactoryBankId;}
   require(n==200&&old==0,"exact visible factory count");require(bank.indexForKey(oldKey)<0&&bank.indexForKey(editedKey)>=0&&bank.indexForKey(userKey)>=0,"only verified shipped predecessors retired");};
  verify();require(p->ensureBundledPresets().wasOk(),"repeat startup");verify();
  p->setStateInformation(saved.getData(),int(saved.getSize()));require(p->state.getRawParameterValue("cutoff")->load()==cutoff,"old saved parameter recall");
  auto set=[&](const juce::String& k,float v){auto* a=p->state.getParameter(k);require(a!=nullptr,"route parameter");a->setValueNotifyingHost(a->convertTo0to1(v));};
  for(int i=0;i<11;++i)for(int j=0;j<16;++j)p->assignFlexibleSource(i,j,-1);
  for(int i=0;i<3;++i)for(int j=0;j<3;++j)set(p->macroRouteId(i,j,false),0);
  const int cf=p->flexibleTargetIndex("cutoff");require(cf>=0,"main cutoff target");
  for(int i=0;i<7;++i){
   require(!mainCutoffMacroAssigned(*p,i),"false purple before routing");
   const int source=i<3?i+6:i==6?10:i-3;
   for(int j=0;j<16;++j){p->assignFlexibleSource(source,j,cf);set(p->flexibleDepthId(source,j),-.4f);require(mainCutoffMacroAssigned(*p,i),"negative active cutoff route");
    set(p->flexibleDepthId(source,j),0);require(!mainCutoffMacroAssigned(*p,i),"zero depth");p->assignFlexibleSource(source,j,-1);}
   if(i<3){set(p->macroRouteId(i,0,false),1);set(p->macroRouteId(i,0,true),.4f);require(mainCutoffMacroAssigned(*p,i),"legacy positive cutoff route");set(p->macroRouteId(i,0,false),0);}
  }
  std::cout<<"POLISHED_FACTORY_TEST 200 factory, verified old retirement, owner preservation, old project cutoff, repeated startup and 7x16 actual route cues passed"<<std::endl;return 0;
 }catch(const std::exception& e){std::cerr<<"POLISHED_FACTORY_TEST_ERROR "<<e.what()<<std::endl;return 1;}
}
}

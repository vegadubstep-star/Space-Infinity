#include "../Source/PluginProcessor.h"
#include <iostream>
#include <stdexcept>
int runInstalledBankSmoke(const juce::File& catalogue){try{
 const auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
 const auto plan=juce::JSON::parse(catalogue);require(plan.isObject()&&int(plan["active_presets"])==0&&plan["retired"].size()>250,"Missing factory retirement catalogue");
 const auto directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityInitOnly",{},false);
 auto p=std::make_unique<SpaceInfinityProcessor>(directory,true);auto& bank=p->presetBank();
 require(p->bundledPresetError.isEmpty()&&p->presetNames().size()==1&&bank.entries().size()==1&&bank.entries()[0].name=="Init","Fresh install contains retired factory presets");
 require(p->ensureBundledPresets().wasOk()&&bank.entries().size()==1,"Repeated startup reinstalls retired sounds");
 require(directory.findChildFiles(juce::File::findFiles,false,"bundled_*").isEmpty(),"Fresh startup stages an old bank");
 p->state.getParameter("cutoff")->setValueNotifyingHost(p->state.getParameter("cutoff")->convertTo0to1(1234));juce::MemoryBlock saved;p->getStateInformation(saved);
 require(p->saveNewPreset("My new bass").wasOk(),"Cannot save into empty bank");const auto userKey=p->selectedPresetKey();require(bank.restoreFactory().wasOk()&&bank.entries().size()==2,"Restore loses personal sound or revives retired presets");
 require(p->ensureBundledPresets().wasOk()&&bank.indexForKey(userKey)>=0,"Reload drops personal sound");
 // Recreate a previous installation with all old automatically imported banks.
 const auto previous=directory.getChildFile("Previous install");PresetLibrary old({"Init","Untouched bass","My edited factory lead"},{"Init","Bass","Lead"},previous,-1,1000);
 require(old.replace(old.indexForKey("F1002"),saved).wasOk(),"Cannot create edited factory fixture");
 juce::String personal;require(old.add("Personal pad",saved,personal).wasOk(),"Cannot create ordinary user fixture");
 for(const auto& archive:std::array<std::pair<const char*,const char*>,3>{{{"Heritage200","SPACE_INFINITY_Heritage_200.zip"},{"Lush20","SPACE_INFINITY_Lush_Trance_20.zip"},{"UserVoices093","SPACE_INFINITY_Orbit_Voices.zip"}}}){
  int count=0;require(old.importBank(catalogue.getSiblingFile(archive.first).getChildFile(archive.second),count).wasOk()&&count>0,"Cannot create old bundled-bank fixture");
 }
 const juce::String edited="Uuser_heritage200_H001",renamed="Uuser_heritage200_H002";
 require(old.replace(old.indexForKey(edited),saved).wasOk()&&old.updateDetails(old.indexForKey(renamed),"My renamed sound","Owner","Personal").wasOk(),"Cannot create personal bank changes");
 auto upgraded=std::make_unique<SpaceInfinityProcessor>(previous,true);auto& upgradedBank=upgraded->presetBank();
 require(upgradedBank.entries().size()==5&&upgradedBank.indexForKey("F1001")==-1&&upgradedBank.indexForKey("F1002")==-1,"Old untouched presets remain after upgrade");
 require(upgradedBank.indexForKey(personal)>=0&&upgradedBank.indexForKey(edited)>=0&&upgradedBank.indexForKey(renamed)>=0,"Upgrade removed personal sounds or metadata edits");
 juce::String retained;for(const auto& e:upgradedBank.entries())if(e.key.startsWith("Uuser_retired_F1002_"))retained=e.key;
 require(retained.isNotEmpty()&&upgraded->loadBankPreset(upgradedBank.indexForKey(retained)).wasOk()&&std::abs(upgraded->state.getRawParameterValue("cutoff")->load()-1234)<.01f,"Edited factory sound was not retained as a personal preset");
 juce::MemoryBlock original;require(previous.getChildFile("factory_1002.sipreset").loadFileAsData(original)&&original==saved,"Migration changed original edited file");
 require(upgradedBank.sortByName().wasOk()&&upgraded->ensureBundledPresets().wasOk()&&upgradedBank.entries().size()==5&&upgradedBank.indexForKey(retained)>=0,"Persisted migration duplicates or drops sounds");
 upgraded.reset();upgraded=std::make_unique<SpaceInfinityProcessor>(previous,true);require(upgraded->presetBank().entries().size()==5,"Reopening restores retired sounds");
 auto project=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));project->setAttribute("presetKey","F1110");juce::MemoryBlock oldProject;juce::AudioProcessor::copyXmlToBinary(*project,oldProject);upgraded->setStateInformation(oldProject.getData(),int(oldProject.getSize()));require(std::abs(upgraded->state.getRawParameterValue("cutoff")->load()-1234)<.01f,"Saved project state with retired key no longer recalls");
 require(upgraded->presetBank().restoreFactory().wasOk()&&upgraded->presetBank().entries().size()==5,"Restore factory loses retained user changes");
 upgraded.reset();p.reset();directory.deleteRecursively();std::cout<<"Init-only factory bank: fresh/repeated startup, old-bank retirement, personal saves/edits, factory-replacement migration and project recall passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Installed bank: "<<e.what()<<'\n';return 94;}}

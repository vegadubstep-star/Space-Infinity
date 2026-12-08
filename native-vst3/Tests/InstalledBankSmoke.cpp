#include "../Source/PluginProcessor.h"
#include <iostream>
#include <stdexcept>
#include <map>
#include <set>
int runInstalledBankSmoke(const juce::File& catalogue){try{
 const auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
 const auto plan=juce::JSON::parse(catalogue);require(plan.isObject()&&int(plan["active_presets"])==0&&plan["retired"].size()>250,"Missing factory retirement catalogue");
 const auto directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityInitOnly",{},false);
 auto p=std::make_unique<SpaceInfinityProcessor>(directory,true);auto& bank=p->presetBank();
 require(p->bundledPresetError.isEmpty()&&p->presetNames().size()==1&&bank.entries().size()==401&&bank.entries()[0].name=="Init","Fresh install must contain Init plus 400 new sounds");
 require(p->ensureBundledPresets().wasOk()&&bank.entries().size()==401,"Repeated startup reinstalls retired sounds");
 require(directory.findChildFiles(juce::File::findFiles,false,"bundled_anthem400.sha256").size()==1,"Factory installation marker is missing");
 const auto recipes=juce::JSON::parse(catalogue.getSiblingFile("Factory400").getChildFile("Recipes.json"));require(recipes.isArray()&&recipes.size()==400,"Missing shipping recipes");
 const auto instruments=juce::JSON::parse(catalogue.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("docs/preset-refresh/INSTRUMENTS.json"));require(instruments.isArray()&&instruments.size()==73,"Missing refreshed instrument maps");
 std::map<juce::String,int> regionCounts{{"Nylon",48}};for(const auto& instrument:*instruments.getArray())regionCounts[instrument["id"].toString()]=instrument["zones"].size();
 const auto shipping=juce::JSON::parse(catalogue.getSiblingFile("Factory400").getChildFile("Catalogue.json"));require(shipping["presets"].size()==400,"Missing shipping catalogue");std::map<juce::String,juce::var> expectedEntries;for(const auto& row:*shipping["presets"].getArray())expectedEntries[row["id"].toString()]=row;
 int expectedReferences=0;for(const auto& row:*recipes.getArray())if(row["factory_map"].toString().startsWith("Refresh_"))++expectedReferences;
 std::map<juce::String,int> categories;juce::String previousCategory;std::set<juce::String> blocks;int mappedGuitars=0,mappedReferences=0,capturedReferences=0,arps=0,makinaArps=0;
 const auto initial=bank.entries();
 for(size_t index=1;index<initial.size();++index){const auto& entry=initial[index];++categories[entry.category];
  if(entry.category!=previousCategory){require(blocks.insert(entry.category).second,"Factory sections are scattered or repeated");previousCategory=entry.category;}
  require(entry.key.startsWith("Uuser_anthem400_A")&&directory.getChildFile(entry.file).existsAsFile(),"A factory preset needs manual importing");
  const auto id=entry.key.fromLastOccurrenceOf("_",false,false);const auto expected=expectedEntries.find(id);require(expected!=expectedEntries.end()&&entry.name==expected->second["name"].toString()&&juce::SHA256(directory.getChildFile(entry.file)).toHexString()==expected->second["sha256"].toString(),"Installed factory payload differs from shipping catalogue");
  require(p->loadBankPreset(int(index)).wasOk()&&p->selectedPresetKey()==entry.key,"Factory preset recall/key failure");
  require(p->refinedSoundEnabled(),"New factory sound does not select the refined engine");
  const auto program=recipes[id.getTrailingIntValue()-1]["factory_map"].toString();
  if(program.isNotEmpty()){const auto regions=regionCounts.find(program);require(regions!=regionCounts.end()&&p->importedSampleRegions()==regions->second,"Factory instrument map incomplete");if(program=="Nylon")++mappedGuitars;else ++mappedReferences;juce::MemoryBlock portable;p->getStateInformation(portable);auto xml=juce::AudioProcessor::getXmlFromBinary(portable.getData(),int(portable.getSize()));require(xml&&xml->getChildByName("SAMPLE_MAP")&&!xml->hasAttribute("factorySampleMap"),"User export relies on a factory resource reference");}
  else if(recipes[id.getTrailingIntValue()-1]["sample_state"].toString().isNotEmpty()){
   ++capturedReferences;require(p->importedSampleRegions()==1,"Captured factory voice must contain its playable sample region");
   juce::MemoryBlock portable;p->getStateInformation(portable);auto xml=juce::AudioProcessor::getXmlFromBinary(portable.getData(),int(portable.getSize()));
   require(xml&&xml->getChildByName("SAMPLE_MAP")&&!xml->hasAttribute("factorySampleMap"),"Captured factory voice export lost its embedded recording");
  }else require(p->importedSampleRegions()==0,"A previous instrument map leaked into another preset");
  if(entry.category=="Arps"){++arps;if(entry.tags.contains("Makina"))++makinaArps;require(p->state.getRawParameterValue("tranceArpCustom")->load()>.5f,"Arp phrase is not editable");}
  if(entry.category=="Bass")require(p->state.getRawParameterValue("tranceArpEnabled")->load()<.5f,"Bass plays an unwanted automatic pattern");
 }
 require(categories==std::map<juce::String,int>{{"Bass",75},{"Leads",110},{"Plucks",85},{"Pads",60},{"Stabs",30},{"Instruments",25},{"Arps",15}},"Factory category quotas incorrect");
 require(mappedGuitars==3&&capturedReferences==21&&mappedReferences==expectedReferences&&mappedReferences>0&&arps==15&&makinaArps==10,"Factory instrument/arp selection missing");
 require(p->getParameters().size()==10555,"Host parameter count changed");
 const auto replacementKey=initial[1].key;require(p->loadBankPreset(1).wasOk(),"Factory replacement fixture");auto* cutoff=p->state.getParameter("cutoff");cutoff->setValueNotifyingHost(cutoff->convertTo0to1(777));require(p->replaceBankPreset(1).wasOk(),"Cannot replace a new factory sound");
 require(bank.updateDetails(1,"My polished factory bass","Local producer","Personal Bass").wasOk(),"Cannot retag factory replacement");
 directory.getChildFile("bundled_anthem400.sha256").deleteFile();require(p->ensureBundledPresets().wasOk(),"Forced bundle revision check failed");
 const int replaced=bank.indexForKey(replacementKey);require(replaced>=0&&bank.entries()[size_t(replaced)].creator=="Local producer"&&p->loadBankPreset(replaced).wasOk()&&std::abs(p->state.getRawParameterValue("cutoff")->load()-777)<.01f,"Factory refresh overwrote a polished sound or metadata");
 p->state.getParameter("cutoff")->setValueNotifyingHost(p->state.getParameter("cutoff")->convertTo0to1(1234));juce::MemoryBlock saved;p->getStateInformation(saved);
 require(p->saveNewPreset("My new bass").wasOk(),"Cannot save into empty bank");const auto userKey=p->selectedPresetKey();require(bank.restoreFactory().wasOk()&&bank.entries().size()==402,"Restore loses personal sound or revives retired presets");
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
 require(upgradedBank.entries().size()==405&&upgradedBank.indexForKey("F1001")==-1&&upgradedBank.indexForKey("F1002")==-1,"Old untouched presets remain after upgrade");
 require(upgradedBank.indexForKey(personal)>=0&&upgradedBank.indexForKey(edited)>=0&&upgradedBank.indexForKey(renamed)>=0,"Upgrade removed personal sounds or metadata edits");
 juce::String retained;for(const auto& e:upgradedBank.entries())if(e.key.startsWith("Uuser_retired_F1002_"))retained=e.key;
 require(retained.isNotEmpty()&&upgraded->loadBankPreset(upgradedBank.indexForKey(retained)).wasOk()&&std::abs(upgraded->state.getRawParameterValue("cutoff")->load()-1234)<.01f,"Edited factory sound was not retained as a personal preset");
 juce::MemoryBlock original;require(previous.getChildFile("factory_1002.sipreset").loadFileAsData(original)&&original==saved,"Migration changed original edited file");
 require(upgradedBank.sortByName().wasOk()&&upgraded->ensureBundledPresets().wasOk()&&upgradedBank.entries().size()==405&&upgradedBank.indexForKey(retained)>=0,"Persisted migration duplicates or drops sounds");
 upgraded.reset();upgraded=std::make_unique<SpaceInfinityProcessor>(previous,true);require(upgraded->presetBank().entries().size()==405,"Reopening restores retired sounds");
 auto project=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));project->setAttribute("presetKey","F1110");juce::MemoryBlock oldProject;juce::AudioProcessor::copyXmlToBinary(*project,oldProject);upgraded->setStateInformation(oldProject.getData(),int(oldProject.getSize()));require(std::abs(upgraded->state.getRawParameterValue("cutoff")->load()-1234)<.01f,"Saved project state with retired key no longer recalls");
 require(upgraded->presetBank().restoreFactory().wasOk()&&upgraded->presetBank().entries().size()==405,"Restore factory loses retained user changes");
 // Real 0.9.9 sound bytes must upgrade by fingerprint, while personal edits
 // retain their exact state and the original sound algorithm.
 const auto revisionDirectory=directory.getChildFile("099 sound revision");
 auto revision=std::make_unique<SpaceInfinityProcessor>(revisionDirectory,false);int imported=0;
 const auto oldArchive=catalogue.getParentDirectory().getSiblingFile("Tests").getChildFile("fixtures/Factory400_099.zip");
 require(revision->presetBank().importBank(oldArchive,imported).wasOk()&&imported==400,"Cannot load released 099 fixture");
 const juce::String soundKey="Uuser_anthem400_A001",metadataKey="Uuser_anthem400_A002",untouchedKey="Uuser_anthem400_A003";
 require(revision->loadBankPreset(revision->presetBank().indexForKey(soundKey)).wasOk()&&!revision->refinedSoundEnabled(),"099 fixture no longer selects its original algorithm");
 auto* editedCutoff=revision->state.getParameter("cutoff");editedCutoff->setValueNotifyingHost(editedCutoff->convertTo0to1(432));
 require(revision->replaceBankPreset(revision->presetBank().indexForKey(soundKey)).wasOk(),"Cannot edit 099 fixture");
 require(revision->presetBank().updateDetails(revision->presetBank().indexForKey(metadataKey),"Owner title","Owner","Personal").wasOk(),"Cannot rename 099 fixture");
 revision.reset();revision=std::make_unique<SpaceInfinityProcessor>(revisionDirectory,true);
 require(revision->presetBank().entries().size()==401,"Sound revision duplicates factory entries");
 require(revision->loadBankPreset(revision->presetBank().indexForKey(untouchedKey)).wasOk()&&revision->refinedSoundEnabled(),"Untouched 099 sound did not receive the refined engine");
 require(revision->loadBankPreset(revision->presetBank().indexForKey(soundKey)).wasOk()&&!revision->refinedSoundEnabled()&&std::abs(revision->state.getRawParameterValue("cutoff")->load()-432)<.01f,"Sound revision overwrote an owner edit");
 const int renamedIndex=revision->presetBank().indexForKey(metadataKey);require(revision->presetBank().entries()[size_t(renamedIndex)].name=="Owner title"&&revision->loadBankPreset(renamedIndex).wasOk()&&!revision->refinedSoundEnabled(),"Sound revision overwrote an owner rename");
 require(revision->ensureBundledPresets().wasOk()&&revision->presetBank().entries().size()==401,"Sound revision is not idempotent");
 // Exercise the owner's actually released 0.9.12 library as well as the
 // historical 0.9.9 fixture. New ordering/names must not duplicate the bank,
 // overwrite user edits, or rewrite a saved old expression response.
 const auto releasedDirectory=directory.getChildFile("0912 factory upgrade");
 auto released=std::make_unique<SpaceInfinityProcessor>(releasedDirectory,false);int releasedCount=0;
 const auto releasedArchive=catalogue.getParentDirectory().getSiblingFile("Tests").getChildFile("fixtures/Factory400_0912.zip");
 require(released->presetBank().importBank(releasedArchive,releasedCount).wasOk()&&releasedCount==400,"Cannot load released 0912 fixture");
 require(released->loadBankPreset(released->presetBank().indexForKey(soundKey)).wasOk(),"Cannot load released owner-edit fixture");
 auto* releasedCutoff=released->state.getParameter("cutoff");releasedCutoff->setValueNotifyingHost(releasedCutoff->convertTo0to1(543));
 require(released->replaceBankPreset(released->presetBank().indexForKey(soundKey)).wasOk(),"Cannot edit released factory fixture");
 require(released->presetBank().updateDetails(released->presetBank().indexForKey(metadataKey),"Owner 0912 title","Owner","Personal").wasOk(),"Cannot rename released factory fixture");
 const auto ownerFile=releasedDirectory.getChildFile(released->presetBank().entries()[size_t(released->presetBank().indexForKey(soundKey))].file);
 const auto ownerHash=juce::SHA256(ownerFile).toHexString();released.reset();
 released=std::make_unique<SpaceInfinityProcessor>(releasedDirectory,true);
 require(released->presetBank().entries().size()==401,"0912 upgrade duplicated factory entries");
 std::set<juce::String> releasedBlocks;juce::String releasedRole;for(const auto& item:released->presetBank().entries())if(item.factory!=0){if(item.category!=releasedRole){require(releasedBlocks.insert(item.category).second,"0912 factory upgrade scattered the category sections");releasedRole=item.category;}}
 const int current=released->presetBank().indexForKey(untouchedKey);require(current>=0,"0912 upgrade lost untouched sound");
 const auto& currentEntry=released->presetBank().entries()[size_t(current)];
 require(currentEntry.name==expectedEntries.at("A003")["name"].toString()&&juce::SHA256(releasedDirectory.getChildFile(currentEntry.file)).toHexString()==expectedEntries.at("A003")["sha256"].toString(),"0912 untouched sound did not receive the exact new payload");
 require(released->loadBankPreset(current).wasOk(),"Cannot recall updated 0912 sound");juce::MemoryBlock response;released->getStateInformation(response);
 auto responseXml=juce::AudioProcessor::getXmlFromBinary(response.getData(),int(response.getSize()));require(responseXml&&responseXml->getIntAttribute("expressionRevision",0)==1,"Updated factory sound lost new expression response");
 require(released->loadBankPreset(released->presetBank().indexForKey(soundKey)).wasOk()&&std::abs(released->state.getRawParameterValue("cutoff")->load()-543)<.01f&&juce::SHA256(ownerFile).toHexString()==ownerHash,"0912 upgrade changed a personal edit");
 released->getStateInformation(response);responseXml=juce::AudioProcessor::getXmlFromBinary(response.getData(),int(response.getSize()));require(responseXml&&responseXml->getIntAttribute("expressionRevision",0)==0,"0912 personal edit acquired a different expression response");
 require(released->presetBank().entries()[size_t(released->presetBank().indexForKey(metadataKey))].name=="Owner 0912 title","0912 upgrade replaced personal metadata");
 require(released->ensureBundledPresets().wasOk()&&released->presetBank().entries().size()==401,"0912 repeated upgrade is not idempotent");released.reset();
 revision.reset();upgraded.reset();p.reset();directory.deleteRecursively();std::cout<<"Factory 400 bank: startup, migration, 099 fingerprint update, personal edit preservation and project recall passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Installed bank: "<<e.what()<<'\n';return 94;}}

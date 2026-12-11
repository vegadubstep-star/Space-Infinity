#include "../Source/PluginProcessor.h"
#include <iostream>
#include <stdexcept>
#include <map>
#include <set>
int runInstalledBankSmoke(const juce::File& catalogue){try{
 const auto need=[](bool b,const char* text){if(!b)throw std::runtime_error(text);};
 const auto root=catalogue.getParentDirectory();const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity60",{});
 struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{dir};
 auto p=std::make_unique<SpaceInfinityProcessor>(dir,true);auto& bank=p->presetBank();need(p->bundledPresetError.isEmpty()&&bank.entries().size()==62 ,"Fresh install is not Init plus 60 sounds");
 need(p->ensureBundledPresets().wasOk()&&bank.entries().size()==62 ,"Repeated startup duplicates factory sounds");
 const auto shipping=juce::JSON::parse(root.getChildFile("Factory60/Catalogue.json"));need(shipping["presets"].size()==60,"Missing 60-sound catalogue");
 std::map<juce::String,juce::var> expected;for(const auto& r:*shipping["presets"].getArray())expected[r["id"].toString()]=r;
 std::map<juce::String,int> categories;std::set<juce::String> blocks;juce::String previous;int pianos=0;
 const auto entries=bank.entries();for(size_t i=1;i<entries.size();++i){const auto& e=entries[i];if(e.name=="Ethereal Drift"&&e.factory>0){need(p->loadBankPreset(int(i)).wasOk()&&p->suiteProcessing(),"Ethereal Drift must recall the embedded rack");continue;}need(e.key.startsWith("Uuser_factory60_A"),"Retired sound remains in the fresh factory library");
  ++categories[e.category];if(previous!=e.category){need(blocks.insert(e.category).second,"Category is scattered");previous=e.category;}
  const auto id=e.key.fromLastOccurrenceOf("_",false,false);const auto row=expected[id];need(e.name==row["name"].toString(),"Installed name differs from catalogue");
  need(juce::SHA256(dir.getChildFile(e.file)).toHexString()==row["sha256"].toString(),"Installed bytes differ from catalogue");
  need(p->loadBankPreset(int(i)).wasOk(),"Factory preset is not loadable");juce::MemoryBlock sound;p->getStateInformation(sound);auto xml=juce::AudioProcessor::getXmlFromBinary(sound.getData(),int(sound.getSize()));
  need(xml&&xml->getIntAttribute("circuitVoicingRevision")==1&&p->state.getRawParameterValue("tranceArpNoteMode")->load()==1,"New voicing or chord lock missing");
  need(p->state.getRawParameterValue("ampLong")->load()==0,"Factory preset enables the long x3 tail");
  if(e.category=="Piano & Keys"){++pianos;auto* map=xml->getChildByName("SAMPLE_MAP");int assets=0,regions=0;if(map)for(auto* child:map->getChildIterator()){assets+=child->hasTagName("ASSET");regions+=child->hasTagName("REGION");}const int expected=e.name=="Ivory Coastline"?11:e.name=="Rave Conservatoire"?3:33;need(map&&assets==expected&&regions==expected,"Piano is not its portable multi-zone instrument");}
 }
 need(categories["Leads"]==28&&categories["Stabs"]==8&&categories["Piano & Keys"]==5&&categories["Instruments"]==19&&pianos==5,"Wrong bank/category balance");
 p->loadPreset(0);auto* cutoff=p->state.getParameter("cutoff");cutoff->setValueNotifyingHost(cutoff->convertTo0to1(1234));need(p->saveNewPreset("My saved sound").wasOk(),"Cannot save personal sound");const auto personal=p->selectedPresetKey();
 need(bank.restoreFactory().wasOk()&&bank.entries().size()==63 &&bank.indexForKey(personal)>=0,"Factory restore loses personal presets");
 // Exercise the released bytes, including local sound and metadata replacements.
 for(const auto& fixture:{"Factory400_099.zip","Factory400_0912.zip","Factory400_0913.zip"}){
  const auto folder=dir.getChildFile(fixture);auto old=std::make_unique<SpaceInfinityProcessor>(folder,false);int imported=0;
  need(old->presetBank().importBank(root.getSiblingFile("Tests").getChildFile("fixtures").getChildFile(fixture),imported).wasOk()&&imported==400,"Cannot import released library fixture");
  const juce::String edit="Uuser_anthem400_A001",rename="Uuser_anthem400_A002",remove="Uuser_anthem400_A003";
  need(old->loadBankPreset(old->presetBank().indexForKey(edit)).wasOk(),"Cannot load old sound");auto* value=old->state.getParameter("cutoff");value->setValueNotifyingHost(value->convertTo0to1(432));
  need(old->replaceBankPreset(old->presetBank().indexForKey(edit)).wasOk(),"Cannot save old local replacement");
  need(old->presetBank().updateDetails(old->presetBank().indexForKey(rename),"Owner title","Owner","Personal").wasOk(),"Cannot retain metadata edit");
  juce::MemoryBlock project;old->getStateInformation(project);const auto originalFile=folder.getChildFile("user_anthem400_A001.sipreset");const auto beforeHash=juce::SHA256(originalFile).toHexString();old.reset();
  // This helper uses today's processor to author the old owner's edits. Mark
  // its library as a prior release before simulating the first 0.9.14 startup;
  // a current marker intentionally protects deliberate later bank imports.
  need(folder.getChildFile("factory_retirement.sha256").replaceWithText("prior-release-"+juce::String(fixture)),"Cannot stage prior release marker");
  auto updated=std::make_unique<SpaceInfinityProcessor>(folder,true);auto& b=updated->presetBank();need(updated->bundledPresetError.isEmpty(),"Migration failed");
  need(b.entries().size()==64 &&b.indexForKey(remove)<0&&b.indexForKey(edit)>=0&&b.indexForKey(rename)>=0,"Old bank retirement removed an edit or retained untouched sounds");
  need(juce::SHA256(originalFile).toHexString()==beforeHash,"Migration modified the owner's original file");need(updated->loadBankPreset(b.indexForKey(edit)).wasOk()&&std::abs(updated->state.getRawParameterValue("cutoff")->load()-432)<.01,"Local sound edit lost");
  need(b.entries()[size_t(b.indexForKey(rename))].name=="Owner title","Owner rename lost");
  updated->setStateInformation(project.getData(),int(project.getSize()));need(std::abs(updated->state.getRawParameterValue("cutoff")->load()-432)<.01,"Old project snapshot does not recall");
  need(updated->ensureBundledPresets().wasOk()&&b.entries().size()==64 &&b.restoreFactory().wasOk()&&b.entries().size()==64 ,"Migration or restore is not idempotent");
  int deliberate=0;need(b.importBank(root.getSiblingFile("Tests").getChildFile("fixtures").getChildFile(fixture),deliberate).wasOk()&&deliberate==398,"Cannot deliberately restore a retired bank");
  need(updated->ensureBundledPresets().wasOk()&&b.entries().size()==462 ,"Startup removes a deliberate post-upgrade bank import");
 }
 std::cout<<"Factory 60: all shipping payloads, five multi-zone pianos, category grouping, fresh startup, personal presets, three released-library migrations, local replacements, owner names and project snapshots passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Factory 60: "<<e.what()<<'\n';return 94;}}

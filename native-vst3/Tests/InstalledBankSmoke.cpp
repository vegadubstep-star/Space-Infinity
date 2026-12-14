#include "../Source/PresetPanel.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>
#include <map>
#include <set>
int runInstalledBankSmoke(const juce::File& catalogue){try{
 const auto need=[](bool b,const char* text){if(!b)throw std::runtime_error(text);};
 const auto root=catalogue.getParentDirectory();const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity60",{});
 struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{dir};
 auto p=std::make_unique<SpaceInfinityProcessor>(dir,true);auto& bank=p->presetBank();need(p->bundledPresetError.isEmpty()&&bank.entries().size()==92 ,"Fresh install is not Init plus 91 sounds");
 need(p->ensureBundledPresets().wasOk()&&bank.entries().size()==92 ,"Repeated startup duplicates factory sounds");
 const auto shipping=juce::JSON::parse(root.getChildFile("Factory60/Catalogue.json"));need(shipping["presets"].size()==60,"Missing 60-sound catalogue");
 std::map<juce::String,juce::var> expected;for(const auto& r:*shipping["presets"].getArray())expected[r["id"].toString()]=r;
 std::map<juce::String,int> categories;std::set<juce::String> blocks;juce::String previous;int pianos=0;
 const auto pads=root.getChildFile("LiftAndLowEnd/Infinity_Lift_and_Low_End.zip");
 juce::ZipFile padArchive(pads);
 std::unique_ptr<juce::InputStream> padManifest(padArchive.createStreamForEntry(padArchive.getIndexOfFileName("Bank.json")));
 need(bool(padManifest),"Factory pad manifest missing");
 const auto padCatalogue=juce::JSON::parse(padManifest->readEntireStreamAsString());
 std::map<juce::String,juce::var> expectedPads;
 for(const auto& row:*padCatalogue["presets"].getArray())expectedPads[row["id"].toString()]=row;
 std::map<juce::String,int> padCategories;
 const auto entries=bank.entries();for(size_t i=1;i<entries.size();++i){const auto& e=entries[i];
 if(e.bankId==PresetLibrary::padBankId){
  const auto row=expectedPads[e.key.fromLastOccurrenceOf("_",false,false)];
  need(PresetLibrary::isFactoryEntry(e)&&e.name==row["name"].toString()&&e.category==row["category"].toString(),"Factory pad classification differs from the pack");
  need(juce::SHA256(dir.getChildFile(e.file)).toHexString()==row["sha256"].toString(),"Installed factory pad bytes differ from the shipped bank manifest");
  need(p->loadBankPreset(int(i)).wasOk(),"Factory pad could not be recalled");
  ++padCategories[e.category];
  continue;
 }
 if(e.name=="Ethereal Drift"&&e.factory>0){need(p->loadBankPreset(int(i)).wasOk()&&p->suiteProcessing(),"Ethereal Drift must recall the embedded rack");continue;}need(e.key.startsWith("Uuser_factory60_A"),"Retired sound remains in the fresh factory library");
  ++categories[e.category];if(previous!=e.category){need(blocks.insert(e.category).second,"Category is scattered");previous=e.category;}
  const auto id=e.key.fromLastOccurrenceOf("_",false,false);const auto row=expected[id];need(e.name==row["name"].toString(),"Installed name differs from catalogue");
  need(juce::SHA256(dir.getChildFile(e.file)).toHexString()==row["sha256"].toString(),"Installed bytes differ from catalogue");
  need(p->loadBankPreset(int(i)).wasOk(),"Factory preset is not loadable");juce::MemoryBlock sound;p->getStateInformation(sound);auto xml=juce::AudioProcessor::getXmlFromBinary(sound.getData(),int(sound.getSize()));
  need(xml&&xml->getIntAttribute("circuitVoicingRevision")==1&&p->state.getRawParameterValue("tranceArpNoteMode")->load()==1,"New voicing or chord lock missing");
  need(p->state.getRawParameterValue("ampLong")->load()==0,"Factory preset enables the long x3 tail");
  if(e.category=="Piano & Keys"){++pianos;auto* map=xml->getChildByName("SAMPLE_MAP");int assets=0,regions=0;if(map)for(auto* child:map->getChildIterator()){assets+=child->hasTagName("ASSET");regions+=child->hasTagName("REGION");}const int expected=e.name=="Ivory Coastline"?11:e.name=="Rave Conservatoire"?3:33;need(map&&assets==expected&&regions==expected,"Piano is not its portable multi-zone instrument");}
 }
 need(categories["Leads"]==28&&categories["Stabs"]==8&&categories["Piano & Keys"]==5&&categories["Instruments"]==19&&pianos==5,"Wrong bank/category balance");
 need(padCategories["Pads"]==20&&padCategories["Drones"]==10,"Factory pad bank balance is wrong");
 {
  PresetPanel panel(*p,[]{});
  juce::Component* button=nullptr;
  juce::Component* deletePreset=nullptr;
  juce::ComboBox* filter=nullptr;
  juce::ListBox* list=nullptr;
  for(auto* child:panel.getChildren()){
   if(child->getName()=="Load Bank")button=child;
   if(child->getName()=="Delete selected preset")deletePreset=child;
   if(child->getName()=="Preset bank filter")filter=dynamic_cast<juce::ComboBox*>(child);
   if(auto* candidate=dynamic_cast<juce::ListBox*>(child))list=candidate;
  }
  need(button&&button->isVisible()&&panel.getLocalBounds().contains(button->getBounds())&&filter&&list,"Load Bank is missing from the normal preset browser");
  need(deletePreset&&deletePreset->isVisible()&&panel.getLocalBounds().contains(deletePreset->getBounds()),"Delete is missing from normal preset browsing");
  need(!bank.canRemove(bank.indexForKey(bank.keyForFactory(0))),"Init must remain available");
  const auto title=padCatalogue["name"].toString();
  int item=-1;
  for(int i=0;i<filter->getNumItems();++i)if(filter->getItemText(i)==title)item=i;
  need(item>=0,"Expected the factory pads in the bank selector");
  panel.setViewOptions(1,0);
  filter->setSelectedItemIndex(item,juce::sendNotificationSync);
  need(list->getModel()->getNumRows()==30,"Factory-only view cannot browse the 30 pads and drones");
 }
 {
  const auto folder=dir.getChildFile("BeforeFactoryPads");
  auto old=std::make_unique<SpaceInfinityProcessor>(folder,false);
  auto& library=old->presetBank();
  int count=0;
  juce::String id;
  need(library.importBank(pads,count,&id).wasOk()&&count==30&&id==PresetLibrary::padBankId,"Standalone ZIP import failed");
  const auto key=juce::String("Uuser_")+PresetLibrary::padBankId+"_A01";
  need(library.updateDetails(library.indexForKey(key),"My edited pad","Owner","Test").wasOk(),"Cannot edit an imported pad");
  old.reset();
  auto updated=std::make_unique<SpaceInfinityProcessor>(folder,true);
  auto& upgraded=updated->presetBank();
  need(updated->bundledPresetError.isEmpty()&&upgraded.entries().size()==92,"Factory startup duplicates a previously imported pad bank");
  const int renamed=upgraded.indexForKey(key);
  need(renamed>=0&&upgraded.entries()[size_t(renamed)].name=="My edited pad","Factory startup erased a personal pad edit");
  need(upgraded.importBank(pads,count,&id).wasOk()&&count==0&&id==PresetLibrary::padBankId,"An already loaded ZIP must reopen without duplicates");
  need(upgraded.remove(renamed).wasOk()&&upgraded.reload().wasOk()&&upgraded.indexForKey(key)<0,
       "Deleted factory preset returned after reopening the library");
  need(updated->ensureBundledPresets(true).wasOk()&&upgraded.indexForKey(key)<0,
       "A factory bundle reinstall brought back the deleted sound");
  need(upgraded.restoreFactory().wasOk()&&updated->ensureBundledPresets(true).wasOk()
       &&upgraded.indexForKey(key)>=0&&upgraded.entries().size()==92,"Factory restore does not recover a removed pad");
 }

 {
  const auto key=juce::String("Uuser_factory60_A001");
  const auto other=juce::String(PresetLibrary::padBankId);
  const auto padKey="Uuser_"+other+"_A01";
  const auto index=bank.indexForKey(key);
  need(index>=0&&p->loadBankPreset(index).wasOk(),"Cannot load a preset to polish");
  const auto factoryFile=dir.getChildFile(bank.entries()[size_t(index)].file);
  const auto sealed=juce::SHA256(factoryFile).toHexString();
  const auto destination=dir.getChildFile("Polished presets");
  need(p->polishedPresetFolder()==juce::File{}&&p->exportPolishedPreset().failed(),"An export must require an existing folder");
  need(destination.createDirectory().wasOk()&&p->setPolishedPresetFolder(destination).wasOk(),"Cannot remember the polished export folder");
  {
   auto reopened=std::make_unique<SpaceInfinityProcessor>(dir,false);
   need(reopened->polishedPresetFolder()==destination,"The polished folder was lost across synth instances");
  }
  const auto output=destination.getChildFile(key+".sipreset");
  const auto setCutoff=[&](float value){auto* parameter=p->state.getParameter("cutoff");parameter->setValueNotifyingHost(parameter->convertTo0to1(value));};
  const auto checkOutput=[&](float value){
   juce::MemoryBlock bytes;
   need(output.loadFileAsData(bytes),"The exported file is missing");
   auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
   need(xml&&xml->getStringAttribute("polishedSourceKey")==key&&xml->getStringAttribute("presetKey")==key
       &&xml->getStringAttribute("presetDisplayName")==bank.entries()[size_t(index)].name,"Export lost its original factory identity or name");
   auto* filter=xml->getChildByAttribute("id","cutoff");
   need(filter&&std::abs(filter->getDoubleAttribute("value")-value)<.01,"Export lost the edited parameter");
  };
  setCutoff(1234);
  {
   auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());
   const auto component=[&](const juce::String& name)->juce::Component*{
    for(auto* child:editor->getChildren())if(child->getName()==name)return child;
    return nullptr;
   };
   auto* redo=component("Redo");
   auto* save=dynamic_cast<juce::TextButton*>(component("Save polished preset"));
   auto* folder=component("Choose polished preset folder");
   need(redo&&save&&folder,"The three preset header actions are missing");
   for(int width:{640,1024,1280,1600}){
    editor->setSize(width,juce::roundToInt(width*868.0/1280.0));
    for(auto* item:std::array<juce::Component*,3>{redo,save,folder})
     need(item->isVisible()&&editor->getLocalBounds().contains(item->getBoundsInParent()),"A preset header action is clipped");
    need(redo->getBoundsInParent().getRight()<save->getBoundsInParent().getX()
        &&save->getBoundsInParent().getRight()<folder->getBoundsInParent().getX(),"Preset header actions overlap");
   }
   save->onClick();
  }
  checkOutput(1234);
  setCutoff(675);
  p->compareOriginalPreset(true);
  need(p->comparingOriginalPreset()&&p->exportPolishedPreset().wasOk(),"Cannot save the edited sound while comparing");
  checkOutput(675);
  p->compareOriginalPreset(false);
  need(juce::SHA256(factoryFile).toHexString()==sealed,"Export modified the installed factory patch");
  need(p->loadBankPreset(bank.indexForKey(padKey)).wasOk()&&p->exportPolishedPreset().wasOk()
      &&destination.getChildFile(padKey+".sipreset").existsAsFile(),"A separate preset did not receive a separate export");
  {
   juce::XmlElement rack("SpaceStack");rack.setAttribute("schema",3);
   rack.setAttribute("quality",0);rack.setAttribute("qualityLock",0);
   auto* chain=rack.createNewChildElement("Chain");
   for(int type:{9,10}){
    auto* slot=chain->createNewChildElement("Slot");
    slot->setAttribute("id",type==9?0:1);slot->setAttribute("type",type);
   }
   juce::MemoryBlock xml,compressed,roundTrip;
   juce::AudioProcessor::copyXmlToBinary(rack,xml);
   juce::MemoryOutputStream stream(compressed,false);
   {juce::GZIPCompressorOutputStream gzip(stream,6);gzip.write(xml.getData(),xml.getSize());}
   need(p->suiteFx().restore(compressed),"An older rack with sparse delay and reverb settings did not restore");
   p->suiteFx().save(roundTrip);
   need(p->suiteFx().restore(roundTrip)&&p->suiteFx().order().size()==2,
        "Saving a rack with older time-effect settings broke its round trip");
  }
  need(output.replaceWithText("unrelated"),"Cannot make the collision fixture");
  need(p->loadBankPreset(index).wasOk()&&p->exportPolishedPreset().failed()
      &&output.loadFileAsString()=="unrelated","An unrelated file was overwritten");
 }
 p->loadPreset(0);auto* cutoff=p->state.getParameter("cutoff");cutoff->setValueNotifyingHost(cutoff->convertTo0to1(1234));need(p->saveNewPreset("My saved sound").wasOk(),"Cannot save personal sound");const auto personal=p->selectedPresetKey();
 need(bank.restoreFactory().wasOk()&&bank.entries().size()==93 &&bank.indexForKey(personal)>=0,"Factory restore loses personal presets");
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
  need(b.entries().size()==94 &&b.indexForKey(remove)<0&&b.indexForKey(edit)>=0&&b.indexForKey(rename)>=0,"Old bank retirement removed an edit or retained untouched sounds");
  need(juce::SHA256(originalFile).toHexString()==beforeHash,"Migration modified the owner's original file");need(updated->loadBankPreset(b.indexForKey(edit)).wasOk()&&std::abs(updated->state.getRawParameterValue("cutoff")->load()-432)<.01,"Local sound edit lost");
  need(b.entries()[size_t(b.indexForKey(rename))].name=="Owner title","Owner rename lost");
  updated->setStateInformation(project.getData(),int(project.getSize()));need(std::abs(updated->state.getRawParameterValue("cutoff")->load()-432)<.01,"Old project snapshot does not recall");
  need(updated->ensureBundledPresets().wasOk()&&b.entries().size()==94 &&b.restoreFactory().wasOk()&&b.entries().size()==94 ,"Migration or restore is not idempotent");
  int deliberate=0;need(b.importBank(root.getSiblingFile("Tests").getChildFile("fixtures").getChildFile(fixture),deliberate).wasOk()&&deliberate==398,"Cannot deliberately restore a retired bank");
  need(updated->ensureBundledPresets().wasOk()&&b.entries().size()==492 ,"Startup removes a deliberate post-upgrade bank import");
 }
 std::cout<<"Factory library: 30 pads and drones, Load Bank controls, standalone ZIP upgrade, all shipping payloads, five multi-zone pianos, category grouping, fresh startup, personal presets, three released-library migrations, local replacements, owner names, project snapshots and one-click polished exports passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Factory 60: "<<e.what()<<'\n';return 94;}}

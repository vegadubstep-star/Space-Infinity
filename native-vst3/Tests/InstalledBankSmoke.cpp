#include "../Source/PresetPanel.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>

int runInstalledBankSmoke(const juce::File& catalogue){try{
 const auto need=[](bool condition,const char* message){if(!condition)throw std::runtime_error(message);};
 const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityFactoryReset",{});
 const juce::ScopeGuard cleanup{[&]{dir.deleteRecursively();}};
 const auto root=catalogue.getParentDirectory();
 const auto oldFolder=dir.getChildFile("Previous");
 const auto polished=dir.getChildFile("Saved outside library");
 need(polished.createDirectory().wasOk(),"Cannot make the user's export folder");
 auto old=std::make_unique<SpaceInfinityProcessor>(oldFolder,false);
 int imported=0;
 need(old->presetBank().importBank(root.getChildFile("Factory60/Infinity_Factory_60.zip"),imported).wasOk()&&imported==60,"Cannot stage legacy factory presets");
 need(old->presetBank().importBank(root.getChildFile("LiftAndLowEnd/Infinity_Lift_and_Low_End.zip"),imported).wasOk()&&imported==30,"Cannot stage legacy factory pads");
 const juce::String legacyKey="Uuser_factory60_A001";
 need(old->loadBankPreset(old->presetBank().indexForKey(legacyKey)).wasOk(),"Cannot load old factory fixture");
 need(old->setPolishedPresetFolder(polished).wasOk()&&old->exportPolishedPreset().wasOk(),"Cannot stage the exported sound");
 const auto edited=polished.getChildFile(legacyKey+".sipreset");
 const auto editedHash=juce::SHA256(edited).toHexString();
 juce::MemoryBlock project;
 old->getStateInformation(project);
 need(old->saveNewPreset("Owner saved sound").wasOk(),"Cannot stage a user preset");
 const auto userKey=old->selectedPresetKey();
 const auto userFile=oldFolder.getChildFile(old->presetBank().entries()[size_t(old->presetBank().indexForKey(userKey))].file);
 const auto userHash=juce::SHA256(userFile).toHexString();
 old.reset();
 // Synthetic table states exercise the installer-side factory path without
 // adding the user's source audio to the repository.
 const auto resources=juce::File::getSpecialLocation(juce::File::currentExecutableFile)
     .getParentDirectory().getSiblingFile("Resources");
 const auto sidecar=resources.getChildFile("Space-Infinity-Factory-Batch.zip");
 need(!sidecar.existsAsFile()&&resources.createDirectory().wasOk(),"Cannot create the factory sidecar fixture");
 const juce::ScopeGuard removeSidecar{[&]{sidecar.deleteFile();}};
 juce::ZipFile::Builder builder;
 auto blank=std::make_unique<SpaceInfinityProcessor>(dir.getChildFile("Fixture"),false);
 juce::MemoryBlock blankState;
 blank->getStateInformation(blankState);
 auto state=juce::AudioProcessor::getXmlFromBinary(blankState.getData(),int(blankState.getSize()));
 state->setAttribute("tableFrames",64);
 state->getChildByAttribute("id","wave")->setAttribute("value",30);
 juce::Array<juce::var> rows;
 for(int n=1;n<=10;++n){
  const auto id="A"+juce::String(n).paddedLeft('0',2);
  const auto file=id+".sipreset";
  auto* row=new juce::DynamicObject;
  row->setProperty("id",id);
  row->setProperty("file",file);
  row->setProperty("category","Lead");
  rows.add(juce::var(row));
  state->setAttribute("presetDisplayName","Fixture "+id);
  juce::MemoryBlock patch;
  juce::AudioProcessor::copyXmlToBinary(*state,patch);
  builder.addEntry(new juce::MemoryInputStream(patch,true),6,file,juce::Time::getCurrentTime());
 }
 auto* manifest=new juce::DynamicObject;
 manifest->setProperty("id",PresetLibrary::currentFactoryBankId);
 manifest->setProperty("name","Hardcore FM");
 manifest->setProperty("format","SPACE_INFINITY_BANK_V1");
 manifest->setProperty("presets",rows);
 const auto json=juce::JSON::toString(juce::var(manifest));
 builder.addEntry(new juce::MemoryInputStream(json.toRawUTF8(),size_t(json.getNumBytesAsUTF8()),true),6,"Bank.json",juce::Time::getCurrentTime());
 {
  auto output=sidecar.createOutputStream();
  need(output&&builder.writeToStream(*output,nullptr),"Cannot write the factory sidecar fixture");
 }
 {
  auto updated=std::make_unique<SpaceInfinityProcessor>(oldFolder,true);
  auto& updatedBank=updated->presetBank();
  need(updated->bundledPresetError.isEmpty()&&updatedBank.entries().size()==12,"Upgrade must show only Init, ten new patches and the personal preset");
  need(updatedBank.indexForKey(legacyKey)<0&&!oldFolder.getChildFile("user_factory60_A001.sipreset").existsAsFile(),"An old factory patch remains installed");
  need(updatedBank.indexForKey(userKey)>=0&&juce::SHA256(userFile).toHexString()==userHash,"The upgrade changed a personal sound");
  need(juce::SHA256(edited).toHexString()==editedHash&&updated->polishedPresetFolder()==polished,"The upgrade changed the polished export");
  need(oldFolder.getChildFile("Backups/Before factory bank reset/user_factory60_A001.sipreset").existsAsFile(),"The old factory copy is missing");
  updated->setStateInformation(project.getData(),int(project.getSize()));
  need(updated->selectedPresetKey()==legacyKey,"The old project snapshot no longer recalls its loaded sound");
  need(updated->ensureBundledPresets().wasOk()&&updatedBank.entries().size()==12,"Reopening switched the active bank");
  need(updatedBank.importBank(root.getChildFile("Factory60/Infinity_Factory_60.zip"),imported).wasOk()&&imported==60,"Manual reimport of the previous bank failed");
  need(updated->ensureBundledPresets().wasOk()&&updatedBank.entries().size()==72,"Startup removed a deliberate bank import");
 }
 const auto fresh=dir.getChildFile("Fresh");
 auto p=std::make_unique<SpaceInfinityProcessor>(fresh,true);
 auto& bank=p->presetBank();
 need(p->bundledPresetError.isEmpty()&&bank.entries().size()==11,"Fresh install must show Init and ten factory patches");
 need(p->presetNames().size()==1&&p->presetNames()[0]=="Init","A legacy built-in preset is still exposed");
 for(const auto& entry:bank.entries()){
  if(entry.factory==0){need(!bank.canRemove(bank.indexForKey(entry.key)),"Init must remain available");continue;}
  need(entry.bankId==PresetLibrary::currentFactoryBankId&&PresetLibrary::isFactoryEntry(entry),"A factory patch has the wrong bank");
  need(p->loadBankPreset(bank.indexForKey(entry.key)).wasOk(),"A factory patch cannot be loaded");
  juce::MemoryBlock bytes;
  p->getStateInformation(bytes);
  const auto state=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));
  need(state&&state->getIntAttribute("tableFrames")==64
       &&state->getChildByAttribute("id","wave")->getIntAttribute("value")==30,"A patch lost its custom wavetable");
 }
 {
  PresetPanel panel(*p,[]{});
  auto has=[&](const juce::String& name){
   for(auto* child:panel.getChildren())if(child->getName()==name)return child->isVisible();
   return false;
  };
  need(has("Load Bank")&&has("Delete selected preset"),"Preset bank actions are missing");
 }
 {
  const auto key=juce::String("Uuser_OT_Factory_Batch_A01");
  const auto padKey=juce::String("Uuser_OT_Factory_Batch_A07");
  const auto index=bank.indexForKey(key);
  need(index>=0&&p->loadBankPreset(index).wasOk(),"Cannot load a factory patch to polish");
  const auto factoryFile=fresh.getChildFile(bank.entries()[size_t(index)].file);
  const auto sealed=juce::SHA256(factoryFile).toHexString();
  const auto destination=fresh.getChildFile("Polished presets");
  need(p->polishedPresetFolder()==juce::File{}&&p->exportPolishedPreset().failed(),"An export must require an existing folder");
  need(destination.createDirectory().wasOk()&&p->setPolishedPresetFolder(destination).wasOk(),"Cannot remember the polished export folder");
  {
   auto reopened=std::make_unique<SpaceInfinityProcessor>(fresh,false);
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
 {
  p->loadPreset(0);
  const auto set=[&](const juce::String& id,float value){
   auto* parameter=p->state.getParameter(id);
   need(parameter!=nullptr,"Missing legacy migration fixture parameter");
   parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
  };
  for(int stage:{1,4,6,7,8})p->setPresetEffectPresent(stage,true);
  set("echoMode",1);set("echoLink",0);set("echoSyncL",0);set("echoSyncR",0);
  set("echoTimeL",.231f);set("echoTimeR",.373f);set("delayFeedback",.41f);set("echoMix",.27f);
  set("chorus",.35f);set("reverb",.45f);set("reverbWetMidGain",3.25f);
  set("eqEnabled",1);set(SpaceInfinityProcessor::eqId(3,"Gain"),2.4f);
  p->suiteFx().reset();
  p->suiteFx().addEffect(8);
  p->suiteFx().addEffect(11);
  const auto rackOrder=p->suiteFx().order();
  need(rackOrder.size()==2&&rackOrder[0].second==8&&rackOrder[1].second==11,
       "Modern Multiband and Phaser were not added to the rack");
  std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditor());
  juce::TextButton* fx=nullptr;
  for(auto* component:editor->getChildren())
   if(auto* button=dynamic_cast<juce::TextButton*>(component);button&&button->getButtonText()=="FX")fx=button;
  need(fx&&bool(fx->onClick),"FX tab missing");
  fx->onClick();
  auto find=[&](auto&& self,juce::Component& parent,const juce::String& name)->juce::Component*{
   if(parent.getName()==name)return &parent;
   for(auto* child:parent.getChildren())if(auto* found=self(self,*child,name))return found;
   return nullptr;
  };
  auto* view=find(find,*editor,"Main FX rack");
  need(view&&find(find,*view,"SpaceStack native effects suite"),"Modern effects rack missing");
  need(!find(find,*view,"FX detail view"),"The legacy preset effects are still attached to the rack");
  const auto migrated=p->suiteFx().order();
  const std::vector<int> expectedTypes{3,1,11,9,10,6,8,11};
  need(migrated.size()==expectedTypes.size(),"The legacy effects were not replaced with rack modules");
  for(size_t i=0;i<migrated.size();++i)need(migrated[i].second==expectedTypes[i],"FX migration moved a module out of signal order");
  const auto check=[&](int position,const char* control,float value){
   const auto id="SS_S"+juce::String(migrated[size_t(position)].first+1)+"_"+control;
   const auto* current=p->state.getRawParameterValue(id);
   need(current&&std::abs(current->load()-value)<.015f,"An effect setting was lost during migration");
  };
  check(1,"mix",35);
  check(3,"fx9p2",231);check(3,"fx9p3",373);check(3,"fx9p6",41);
  check(4,"fx10p16",3.25f);check(5,"fx6p24",2.4f);
  need(p->presetFxPresence()==0&&p->state.getRawParameterValue("eqEnabled")->load()==0,
       "A migrated effect is still processing twice");
  fx->onClick();
  need(p->suiteFx().order()==migrated,"Reopening the FX page duplicated a converted effect");
 }
 const auto deleted=juce::String("Uuser_OT_Factory_Batch_A05");
 need(bank.reload().wasOk(),"Could not refresh the preset index after opening a second instance");
 const auto removed=bank.remove(bank.indexForKey(deleted));
 if(removed.failed())throw std::runtime_error(removed.getErrorMessage().toStdString());
 need(p->ensureBundledPresets(true).wasOk()&&bank.indexForKey(deleted)<0,"Installer repair resurrected a deleted preset");
 std::cout<<"Fresh factory bank, all ten wavetables, old-bank migration, project recall, manual reimport and export passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"Factory reset: "<<e.what()<<'\n';return 94;}}

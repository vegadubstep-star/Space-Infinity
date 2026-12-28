#pragma once
#include "CurrentFactoryFixture.h"
#include "../Source/MacroCutoffCue.h"
#include "../Source/PresetPanel.h"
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
  // Native parameter range, saved physical gain, original modulation law and explicit extended ceiling.
  auto* gain=p->state.getParameter("gain");
  require(gain&&std::abs(juce::Decibels::gainToDecibels(gain->convertFrom0to1(1.0f))-5.0f)<.00001f,"master gain reaches +5 dB");
  for(float base:{0.f,.2f,.65f,1.f,1.2f}){
   const float factor=infinity::mastergain::extension(base);require(factor==1.f,"legacy base is never boosted");
   gain->setValueNotifyingHost(gain->convertTo0to1(base));
   require(std::abs(p->state.getRawParameterValue("gain")->load()-base)<.000001f,"legacy physical gain retained");
   juce::NormalisableRange<float> legacy(0.f,1.2f);
   for(float offset:{-1.f,-.3f,0.f,.2f,1.f}){
    const float old=legacy.convertFrom0to1(juce::jlimit(0.f,1.f,legacy.convertTo0to1(base)+offset));
    require(std::abs(infinity::mastergain::flexible(base,offset,factor)-old)<.000001f,"legacy flexible master law");
    require(infinity::mastergain::output(base,offset,factor)==juce::jlimit(0.f,1.2f,base+.5f*offset),"legacy final gain law");
   }
  }
  const float hi=infinity::mastergain::maximum,ext=infinity::mastergain::extension(hi);
  require(std::abs(infinity::mastergain::output(hi,0,ext)-hi)<.000001f,"extended output gain not capped at old maximum");
  require(infinity::mastergain::flexible(hi,-1.f,ext)==0.f,"extended gain retains modulation mute");
  gain->setValueNotifyingHost(1.f);juce::MemoryBlock highGainState;p->getStateInformation(highGainState);
  gain->setValueNotifyingHost(0.f);p->setStateInformation(highGainState.getData(),int(highGainState.getSize()));
  require(std::abs(p->state.getRawParameterValue("gain")->load()-hi)<.000001f,"extended gain restored from project state");
  std::cout<<"MASTER_GAIN_TEST +5 dB range, legacy physical values and modulation law, state recall passed"<<std::endl;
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
  // Generic fixture alternates ten raw categories, including a second Bass alias.
  // Check the actual dropdown and normal (non-editing) BANK page, not just the sort helper.
  juce::String targetKey,neighbourKey;for(const auto& entry:bank.entries())if(entry.bankId==PresetLibrary::polishedFactoryBankId){if(targetKey.isEmpty())targetKey=entry.key;else if(neighbourKey.isEmpty())neighbourKey=entry.key;}
  require(targetKey.isNotEmpty()&&neighbourKey.isNotEmpty(),"overwrite targets");
  const auto entryBefore=bank.entries()[size_t(bank.indexForKey(targetKey))];const auto neighbourBefore=bank.entries()[size_t(bank.indexForKey(neighbourKey))];
  const auto targetFile=root.getChildFile(entryBefore.file),neighbourFile=root.getChildFile(neighbourBefore.file);
  const auto originalHash=juce::SHA256(targetFile).toHexString(),neighbourHash=juce::SHA256(neighbourFile).toHexString();
  require(p->loadBankPreset(bank.indexForKey(targetKey)).wasOk(),"load polished factory fixture");
  std::vector<int> grouped;for(size_t i=0;i<bank.entries().size();++i)grouped.push_back(int(i));
  PresetLibrary::groupBrowseIndices(bank.entries(),grouped);
  juce::StringArray seen;juce::String previous;int bass=0;
  for(auto index:grouped){const auto& entry=bank.entries()[size_t(index)];const auto role=PresetLibrary::browseCategory(entry.category);
   if(!role.equalsIgnoreCase(previous)){require(!seen.contains(role,true),"repeated category section");seen.add(role);previous=role;}
   if(entry.bankId==PresetLibrary::polishedFactoryBankId&&role=="Bass")++bass;}
  require(bass==40&&seen.contains("Bass")&&seen.contains("Lead")&&seen.contains("Pads"),"canonical category grouping");
  {
   auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());juce::ComboBox* menu=nullptr;
   for(auto* child:editor->getChildren())if(child->getName()=="Preset selector")menu=dynamic_cast<juce::ComboBox*>(child);
   require(menu&&menu->getNumItems()==int(grouped.size()),"dropdown all rows");
   for(int row=0;row<menu->getNumItems();++row)require(menu->getItemId(row)==grouped[size_t(row)]+1,"dropdown uses grouped stable original index");
   require(menu->getSelectedId()==bank.indexForKey(targetKey)+1,"dropdown retains loaded identity");
  }
  {
   PresetPanel panel(*p,[]{});panel.setSize(710,465);
   juce::ListBox* list=nullptr;juce::Button* overwrite=nullptr;juce::ComboBox* roles=nullptr;
   for(auto* child:panel.getChildren()){
    if(child->getName()=="Preset bank")list=dynamic_cast<juce::ListBox*>(child);
    if(child->getName()=="Overwrite loaded preset")overwrite=dynamic_cast<juce::Button*>(child);
    if(child->getName()=="Preset category")roles=dynamic_cast<juce::ComboBox*>(child);
   }
   require(list&&overwrite&&roles&&overwrite->isVisible()&&overwrite->isEnabled(),"visible enabled overwrite for loaded factory");
   require(list->getModel()->getNumRows()==int(grouped.size()),"BANK all rows");
   for(int row=0;row<int(grouped.size());++row){const auto& e=bank.entries()[size_t(grouped[size_t(row)])];require(list->getModel()->getNameForRow(row).startsWith(e.name+", "+PresetLibrary::browseCategory(e.category)),"BANK grouped row order");}
   int bassId=0;for(int i=0;i<roles->getNumItems();++i)if(roles->getItemText(i)=="Bass")bassId=roles->getItemId(i);
   require(bassId>0,"Bass filter");roles->setSelectedId(bassId,juce::dontSendNotification);roles->onChange();
   require(list->getModel()->getNumRows()>=40&&overwrite->isEnabled(),"all Bass aliases in one filter");
   int wrongRow=-1;roles->setSelectedId(1,juce::dontSendNotification);roles->onChange();
   for(int row=0;row<int(grouped.size());++row)if(bank.entries()[size_t(grouped[size_t(row)])].key==neighbourKey)wrongRow=row;
   require(wrongRow>=0,"other row exists");list->selectRow(wrongRow);require(!overwrite->isEnabled(),"highlighted but unloaded slot protected");
   for(int row=0;row<int(grouped.size());++row)if(bank.entries()[size_t(grouped[size_t(row)])].key==targetKey)list->selectRow(row);
   require(overwrite->isEnabled(),"loaded row reselected");
   auto* filter=p->state.getParameter("cutoff");require(filter!=nullptr,"cutoff parameter");filter->setValueNotifyingHost(filter->convertTo0to1(1234.0f));
   overwrite->onClick();
   require(p->selectedPresetKey()==targetKey&&bank.entries().size()==grouped.size(),"overwrite same slot no duplicate");
   const auto& replaced=bank.entries()[size_t(bank.indexForKey(targetKey))];
   require(replaced.detailsEdited&&replaced.name==entryBefore.name&&replaced.category==entryBefore.category&&replaced.file==entryBefore.file,"overwrite metadata identity");
   require(juce::SHA256(targetFile).toHexString()!=originalHash&&juce::SHA256(neighbourFile).toHexString()==neighbourHash,"only selected sound changed");
  }
  const auto replacementHash=juce::SHA256(targetFile).toHexString();
  bool backupFound=false;for(const auto& file:root.getChildFile("Backups").findChildFiles(juce::File::findFiles,false,"*.sipreset"))if(juce::SHA256(file).toHexString()==originalHash)backupFound=true;
  require(backupFound,"previous factory bytes backed up");
  require(p->ensureBundledPresets().wasOk(),"startup preserves overwrite");verify();
  {
   auto reopened=std::make_unique<SpaceInfinityProcessor>(root,false);require(reopened->ensureBundledPresets().wasOk(),"reopen factory");
   auto& rb=reopened->presetBank();require(rb.entries().size()==grouped.size()&&rb.indexForKey(targetKey)>=0&&rb.entries()[size_t(rb.indexForKey(targetKey))].detailsEdited,"same edited slot after restart");
   require(juce::SHA256(targetFile).toHexString()==replacementHash&&juce::SHA256(neighbourFile).toHexString()==neighbourHash,"restart preserves only selected replacement");
   require(reopened->loadBankPreset(rb.indexForKey(targetKey)).wasOk()&&std::abs(reopened->state.getRawParameterValue("cutoff")->load()-1234.0f)<.01f,"edited cutoff restored");
  }
  require(bank.reload().wasOk(),"reload after reopen");
  std::cout<<"FACTORY_BROWSER_TEST grouped real dropdown/BANK, 40 Bass alias rows, visible overwrite, stable identity, backup, restart and owner preservation passed"<<std::endl;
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
  // Genuine same-bank revision, with exact known omissions and owner-edited or
  // unknown omissions, authorised source matching, and an unknown included edit.
  const auto keyFor=[](const juce::String& n){return "Uuser_OT_Factory_200_TEST"+n;};
  const auto knownKey=keyFor("004"),unknownKey=keyFor("006"),includedKey=keyFor("003"),authorisedKey=keyFor("005");
  require(targetKey==keyFor("001"),"revision target identity");
  const auto fileFor=[&](const juce::String& k){const int i=bank.indexForKey(k);require(i>=0,"existing revision test key");return root.getChildFile(bank.entries()[size_t(i)].file);};
  const auto knownFile=fileFor(knownKey),unknownFile=fileFor(unknownKey),includedFile=fileFor(includedKey),authorisedFile=fileFor(authorisedKey),ownerFile=fileFor(userKey);
  const auto knownHash=juce::SHA256(knownFile).toHexString(),includedHash=juce::SHA256(includedFile).toHexString(),authHash=juce::SHA256(authorisedFile).toHexString(),ownerHash=juce::SHA256(ownerFile).toHexString();
  require(bank.rename(bank.indexForKey(includedKey),"Unknown included owner edit").wasOk(),"mark included local edit");
  require(bank.rename(bank.indexForKey(authorisedKey),"Exact submitted owner edit").wasOk(),"mark submitted matching edit");
  juce::MemoryBlock unknownBytes;require(unknownFile.loadFileAsData(unknownBytes),"unknown omitted original file");
  auto unknownXml=juce::AudioProcessor::getXmlFromBinary(unknownBytes.getData(),int(unknownBytes.getSize()));require(unknownXml!=nullptr,"unknown omitted XML");
  auto* cutoffParam=unknownXml->getChildByAttribute("id","cutoff");require(cutoffParam!=nullptr,"unknown omitted cutoff");cutoffParam->setAttribute("value",2468.0);juce::AudioProcessor::copyXmlToBinary(*unknownXml,unknownBytes);
  require(unknownFile.replaceWithData(unknownBytes.getData(),unknownBytes.getSize()),"simulate external unknown edit");const auto unknownHash=juce::SHA256(unknownFile).toHexString();
  // Two generic user entries with the same explicit source proof. One exact,
  // the other modified; only the exact submitted file is de-indexed.
  const auto promoteSource=fileFor(keyFor("010"));
  juce::MemoryBlock promoteBytes;require(promoteSource.loadFileAsData(promoteBytes),"promotion fixture bytes");
  juce::String exactUser,changedUser;
  require(bank.add("Exact promotion source",promoteBytes,exactUser).wasOk()&&bank.add("Changed promotion source",unknownBytes,changedUser).wasOk(),"seed promoted user sources");
  const auto indexFile=root.getChildFile("bank.xml");auto indexXml=juce::parseXML(indexFile);
  require(indexXml!=nullptr,"promotion index XML");
  for(auto* node:indexXml->getChildIterator())if(node->hasTagName("PRESET")){
   const auto key=node->getStringAttribute("key");if(key!=exactUser&&key!=changedUser)continue;
   const auto newKey=juce::String(key==exactUser?"Uuser_generic_promote_TEST201":"Uuser_generic_promote_TEST202");
   const auto oldFile=root.getChildFile(node->getStringAttribute("file")),newFile=root.getChildFile(newKey.substring(1)+".sipreset");
   require(oldFile.moveFileTo(newFile),"stage deterministic generic user file");node->setAttribute("file",newFile.getFileName());node->setAttribute("key",newKey);
  }
  require(indexFile.replaceWithText(indexXml->toString())&&bank.reload().wasOk(),"reload promotion index");
  const auto exactPromotion=root.getChildFile("user_generic_promote_TEST201.sipreset"),changedPromotion=root.getChildFile("user_generic_promote_TEST202.sipreset");
  const auto exactPromotionHash=juce::SHA256(exactPromotion).toHexString(),changedPromotionHash=juce::SHA256(changedPromotion).toHexString();
  require(exactPromotionHash!=changedPromotionHash,"distinct promotion hashes");
  const auto resources=juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory().getSiblingFile("Resources");
  const auto revisionFile=resources.getChildFile("RepolishedRevision.zip"),activeFile=resources.getChildFile("Space-Infinity-Factory-Batch.zip");
  juce::MemoryBlock originalResource,revisionResource;require(activeFile.loadFileAsData(originalResource)&&revisionFile.loadFileAsData(revisionResource),"both generic factory revisions exist");
  {
   struct RestoreResource { const juce::File& file; const juce::MemoryBlock& bytes; ~RestoreResource(){file.replaceWithData(bytes.getData(),bytes.getSize());} } restoreResource{activeFile,originalResource};
   require(activeFile.replaceWithData(revisionResource.getData(),revisionResource.getSize()),"stage actual revised resource");
   require(p->ensureBundledPresets().wasOk(),"actual same-bank factory revision import");
   const auto checkRevision=[&]{
    int n=0;for(const auto& e:bank.entries())if(e.bankId==PresetLibrary::polishedFactoryBankId)++n;require(n==224,"same-bank exact new factory count");
    require(bank.indexForKey("Uuser_generic_promote_TEST201")<0&&bank.indexForKey("Uuser_generic_promote_TEST202")>=0&&juce::SHA256(exactPromotion).toHexString()==exactPromotionHash&&juce::SHA256(changedPromotion).toHexString()==changedPromotionHash,"exact promoted source de-indexed, modified source retained, both files preserved");
    require(bank.indexForKey(knownKey)<0&&knownFile.existsAsFile()&&juce::SHA256(knownFile).toHexString()==knownHash,"retire exact omitted shipped slot from index only");
    const auto entry=[&](const juce::String& k)->const PresetLibrary::Entry&{const int i=bank.indexForKey(k);require(i>=0,"retained stable key");return bank.entries()[size_t(i)];};
    require(entry(targetKey).bankId.isEmpty()&&entry(targetKey).detailsEdited&&juce::SHA256(targetFile).toHexString()==replacementHash,"omitted saved owner edit becomes User without losing bytes");
    require(entry(unknownKey).bankId.isEmpty()&&juce::SHA256(unknownFile).toHexString()==unknownHash,"unverified omitted state retained as User");
    require(entry(includedKey).name=="Unknown included owner edit"&&juce::SHA256(includedFile).toHexString()==includedHash,"unsubmitted local included edit survives");
    require(entry(authorisedKey).name=="Revised generic fixture 005"&&!entry(authorisedKey).detailsEdited&&juce::SHA256(authorisedFile).toHexString()!=authHash,"explicit exact submitted state gets new display identity in stable slot");
    require(entry(neighbourKey).name=="Revised generic fixture 002"&&juce::SHA256(neighbourFile).toHexString()!=neighbourHash,"known untouched included state upgraded");
    require(entry(keyFor("201")).bankId==PresetLibrary::polishedFactoryBankId&&entry(keyFor("202")).bankId==PresetLibrary::polishedFactoryBankId&&entry(keyFor("203")).bankId==PresetLibrary::polishedFactoryBankId,"all new factory slots present");
    require(juce::SHA256(ownerFile).toHexString()==ownerHash&&bank.indexForKey(editedKey)>=0,"unrelated owner file and predecessor edits preserved");
   };
   checkRevision();require(p->ensureBundledPresets().wasOk(),"same revision repeated startup");checkRevision();
   {auto reopen=std::make_unique<SpaceInfinityProcessor>(root,false);require(reopen->ensureBundledPresets().wasOk(),"reopen revised resource");require(bank.reload().wasOk(),"reload revised bank after process recreation");checkRevision();}
   const auto omittedKey=keyFor("204");const auto omittedFile=fileFor(omittedKey);const auto omittedHash=juce::SHA256(omittedFile).toHexString();
   const auto retainedFile=fileFor(keyFor("205"));const auto retainedHash=juce::SHA256(retainedFile).toHexString();
   juce::MemoryBlock finalResource;require(resources.getChildFile("Final223Revision.zip").loadFileAsData(finalResource),"generic successor fixture exists");
   require(activeFile.replaceWithData(finalResource.getData(),finalResource.getSize()),"stage actual 223-slot successor resource");
   require(p->ensureBundledPresets().wasOk(),"actual 223-slot factory revision import");
   const auto check223=[&]{int n=0;for(const auto& e:bank.entries())if(e.bankId==PresetLibrary::polishedFactoryBankId)++n;
    require(n==223&&bank.indexForKey(omittedKey)<0&&omittedFile.existsAsFile()&&juce::SHA256(omittedFile).toHexString()==omittedHash,"historically fingerprinted omitted slot de-indexed, saved file retained");
    require(juce::SHA256(retainedFile).toHexString()==retainedHash&&juce::SHA256(ownerFile).toHexString()==ownerHash&&bank.indexForKey(unknownKey)>=0,"unchanged neighbour and owner retained");};
   check223();require(p->ensureBundledPresets().wasOk(),"repeat 223 startup");check223();
   {auto reopen=std::make_unique<SpaceInfinityProcessor>(root,false);require(reopen->ensureBundledPresets().wasOk()&&bank.reload().wasOk(),"reopen 223 revision");check223();}
   std::cout<<"FINAL_223_REVISION_TEST historical retirement, 223 slots, preserved owner and neighbour, restart passed"<<std::endl;
   const auto customerOmittedKey=keyFor("206");const auto customerOmittedFile=fileFor(customerOmittedKey);
   const auto customerOmittedHash=juce::SHA256(customerOmittedFile).toHexString();
   juce::MemoryBlock customerResource;require(resources.getChildFile("Customer241Revision.zip").loadFileAsData(customerResource),"generic customer fixture exists");
   require(activeFile.replaceWithData(customerResource.getData(),customerResource.getSize()),"stage 241-slot customer resource");
   require(p->ensureBundledPresets().wasOk(),"actual 241-slot factory revision import");
   const auto check241=[&]{int n=0;for(const auto& e:bank.entries())if(e.bankId==PresetLibrary::polishedFactoryBankId)++n;
    require(n==241&&bank.indexForKey(customerOmittedKey)<0&&customerOmittedFile.existsAsFile()&&juce::SHA256(customerOmittedFile).toHexString()==customerOmittedHash,"241 collection and exact omitted state de-indexed");
    require(bank.indexForKey(keyFor("246"))>=0&&juce::SHA256(retainedFile).toHexString()==retainedHash&&juce::SHA256(ownerFile).toHexString()==ownerHash,"new slot, unchanged neighbor and owner preserved");};
   check241();require(p->ensureBundledPresets().wasOk(),"repeat 241 startup");check241();
   {auto reopen=std::make_unique<SpaceInfinityProcessor>(root,false);require(reopen->ensureBundledPresets().wasOk()&&bank.reload().wasOk(),"reopen 241 revision");check241();}
   std::cout<<"CUSTOMER_241_REVISION_TEST 241 slots, retirement, unchanged neighbour, owner and restart passed"<<std::endl;
   require(bank.remove(bank.indexForKey(keyFor("203"))).wasOk(),"deliberate deletion after revised factory installed");require(p->ensureBundledPresets().wasOk()&&bank.indexForKey(keyFor("203"))<0,"same revision does not resurrect later deletion");
  }
  std::cout<<"REPOLISHED_FACTORY_REVISION_TEST same-bank 224 slots, exact user promotion, modified user preservation, known omissions removed, edited/unknown omissions preserved, exact authorised source update, stable keys, ordinary user files and repeated startup passed"<<std::endl;
  std::cout<<"POLISHED_FACTORY_TEST 200 factory, verified old retirement, owner preservation, old project cutoff, repeated startup and 7x16 actual route cues passed"<<std::endl;return 0;
 }catch(const std::exception& e){std::cerr<<"POLISHED_FACTORY_TEST_ERROR "<<e.what()<<std::endl;return 1;}
}
}



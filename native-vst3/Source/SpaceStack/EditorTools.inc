 TextButton a{"A"},b{"B"},undo{"Undo"},redo{"Redo"},copyBank{"Copy A to B"};
 uint64_t observed=0;
 void refreshTools(){
  ScopedLock guard(r.edit);
  // Group a drag and avoid serialising the rack on each automation tick.
  auto sig=r.signature();
  if(!r.histories[r.bank].current.getSize()||(sig==observed&&sig!=r.lastSignature&&!ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown()))r.checkpoint();
  observed=sig;
  a.setToggleState(!r.bank,dontSendNotification);b.setToggleState(r.bank!=0,dontSendNotification);
  copyBank.setButtonText(r.bank?"Copy B to A":"Copy A to B");
  auto& h=r.histories[r.bank];undo.setEnabled(!h.past.empty()||sig!=r.lastSignature);redo.setEnabled(!h.future.empty());
 }
 bool keyPressed(const KeyPress& key)override{
  if(infinityModules)return false;
  if(key.getModifiers().isCommandDown()){
   auto c=key.getKeyCode();
   if(c=='Z'||c=='Y'){r.travel(c=='Y'||key.getModifiers().isShiftDown());displayChain(File{});return true;}
  }
  return false;
 }
 void setupTools(){
  for(auto* button:{&a,&b,&copyBank,&undo,&redo})addAndMakeVisible(button);
  a.setBounds(55,64,42,26);b.setBounds(99,64,42,26);copyBank.setBounds(151,64,116,26);
  undo.setBounds(995,64,68,26);redo.setBounds(1066,64,68,26);
  a.setTooltip("Compare chain A");b.setTooltip("Compare chain B. The first switch starts with a copy of A.");
  a.onClick=[this]{r.compare(0);displayChain(File{});};
  b.onClick=[this]{r.compare(1);displayChain(File{});};
  undo.onClick=[this]{r.travel(false);displayChain(File{});};redo.onClick=[this]{r.travel(true);displayChain(File{});};
  copyBank.onClick=[this]{
   Component::SafePointer<Editor> self(this);int side=r.bank;
   auto copy=[self,side](int ok){if(!ok||!self||self->r.bank!=side)return;
    auto& rack=self->r;ScopedLock guard(rack.edit);rack.checkpoint();
    auto& h=rack.histories[1-side];
    if(rack.alternate.getSize())Rack::History::push(h.past,rack.alternate);
    h.future.clear();rack.alternate=rack.histories[side].current;h.current=rack.alternate;
    rack.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
   };
   if(!r.alternate.getSize()){copy(1);return;}
   AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Replace other chain?","The other version can be recovered with Undo on that side.","Copy","Cancel",this,ModalCallbackFunction::create(copy));
  };
 }
 void moduleMenu(Row& row){
  int id=row.id;String uid=row.uid;
  auto dir=folder().getSiblingFile("Modules").getChildFile(effects[row.kind].replaceCharacter('/','-'));
  dir.createDirectory();auto list=dir.findChildFiles(File::findFiles,false,"*.ssfx");list.sort();
  PopupMenu menu;menu.addItem(1,"Save preset...");menu.addItem(2,"Load preset...");
  menu.addItem(3,"Copy settings");menu.addItem(4,"Paste settings",r.clipboard.isValid()&&int(r.clipboard["kind"])==row.kind);
  if(!list.isEmpty())menu.addSectionHeader("My presets");
  for(int i=0;i<list.size();i++)menu.addItem(100+i,list[i].getFileNameWithoutExtension());
  Component::SafePointer<Editor> self(this);
  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&row.presets),[self,id,uid,dir,list](int choice){
   if(!choice||!self||self->r.slots[id]->uid!=uid)return;
   auto& rack=self->r;rack.checkpoint();
   auto apply=[self,id,uid](ValueTree t,bool browsing=false){if(self&&!self->r.applyModule(id,uid,t,browsing))self->warning("Choose a valid preset for this effect.");};
   auto load=[apply](File file){apply(file.getSize()<=128*1024*1024?ValueTree::fromXml(file.loadFileAsString()):ValueTree{},true);};
   if(choice==3){rack.clipboard=rack.module(id);return;}
   if(choice==4){apply(rack.clipboard);return;}
   if(choice>=100){load(list[choice-100]);return;}
   bool save=choice==1;auto presetData=rack.module(id);
   self->picker=std::make_unique<FileChooser>(save?"Save module preset":"Load module preset",dir,"*.ssfx");
   self->picker->launchAsync(FileBrowserComponent::canSelectFiles|(save?FileBrowserComponent::saveMode:FileBrowserComponent::openMode),
    [self,save,presetData,load](const FileChooser& picker){
     auto file=picker.getResult();if(!self||file==File{})return;
     if(!save){load(file);return;}
     file=file.withFileExtension("ssfx");
     auto write=[self,file,presetData](int ok){if(self&&ok&&!file.replaceWithText(presetData.toXmlString()))self->warning("Could not save preset.");};
     if(file.existsAsFile())AlertWindow::showOkCancelBox(MessageBoxIconType::WarningIcon,"Replace preset?",file.getFileName(),"Replace","Cancel",self.getComponent(),ModalCallbackFunction::create(write));
     else write(1);
    });
  });
 }

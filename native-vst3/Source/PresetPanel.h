#pragma once
#include "VisualStyle.h"
#include "PluginProcessor.h"
#include "PresetSearch.h"
class PresetPanel final:public juce::Component,private juce::ListBoxModel {
    SpaceInfinityProcessor& p;std::function<void()> changed,presetLoaded;juce::ListBox list{"Preset bank",this};juce::TextEditor name,creator,tags,search;juce::ComboBox categoryFilter,tagFilter;juce::TextButton clearFilters{"CLEAR"},editTools{"EDIT / SAVE"};juce::Label results;bool editing=false;juce::Slider blend;juce::Label message,blendLabel;std::array<juce::Label,3> labels;std::array<juce::TextButton,15> actions;std::unique_ptr<juce::FileChooser> chooser;std::vector<int> visible;int selected=-1;juce::String parentA,parentB;
    juce::ComboBox bankFilter;
    juce::TextButton loadBankButton{"LOAD BANK"},deleteButton{"DELETE"};
    juce::StringArray bankIds;
    juce::String selectedBank() const {return bankIds[bankFilter.getSelectedId()-2];}

    juce::ToggleButton favouritesOnly{"FAVOURITES"};juce::TextButton favourite{"FAV +"};juce::Label empty;
    juce::StringArray favouriteKeys;
    const juce::File browserFile;
    juce::TextButton viewTools{"VIEW"},previousVisible{"<"},nextVisible{">"};juce::StringArray recentKeys,recentOrder;int originFilter=0,viewSort=0;
    void rememberLoaded(const juce::String& key){if(p.presetBank().indexForKey(key)<0)return;recentKeys.removeString(key);recentKeys.insert(0,key);while(recentKeys.size()>20)recentKeys.remove(recentKeys.size()-1);}
    void stepVisible(int direction){if(visible.empty())return;int row=list.getSelectedRow();const int current=p.presetBank().indexForKey(p.selectedPresetKey());for(size_t i=0;i<visible.size();++i)if(visible[i]==current){row=int(i);break;}if(row<0)row=direction>0?-1:0;row=(row+direction+int(visible.size()))%int(visible.size());list.selectRow(row);loadRow(row);}
    void showViewTools(){juce::PopupMenu menu;const char* origins[]{"All origins","Factory sounds","User sounds","Edited sounds","Recently used"};for(int i=0;i<5;++i)menu.addItem(1+i,origins[i],true,originFilter==i);menu.addSeparator();const char* sorts[]{"Sound type (bank order within type)","Sound type (name A-Z within type)","Sound type (name Z-A within type)","Sound type (A-Z categories)"};for(int i=0;i<4;++i)menu.addItem(20+i,sorts[i],true,viewSort==i);juce::Component::SafePointer<PresetPanel> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&viewTools),[safe](int action){if(!safe||action==0)return;if(action<20)safe->setViewOptions(action-1,action==5?0:safe->viewSort);else safe->setViewOptions(safe->originFilter,action-20);});}

    juce::File preferenceFile()const{return browserFile;}
    void savePreferences(){juce::XmlElement xml("INFINITY_BROWSER");xml.setAttribute("category",categoryFilter.getText());xml.setAttribute("bank",selectedBank());xml.setAttribute("tag",tagFilter.getText());xml.setAttribute("query",search.getText());xml.setAttribute("favouritesOnly",favouritesOnly.getToggleState());xml.setAttribute("origin",originFilter);xml.setAttribute("viewSort",viewSort);for(const auto& key:recentKeys)xml.createNewChildElement("RECENT")->setAttribute("key",key);for(const auto& key:favouriteKeys)xml.createNewChildElement("FAVOURITE")->setAttribute("key",key);const auto file=preferenceFile();if(file.getParentDirectory().createDirectory().failed()||!xml.writeTo(file))message.setText("Could not save browser preferences. Check the preset folder is writable.",juce::dontSendNotification);}
    void toggleFavourite(){if(selected<0)return;const auto key=p.presetBank().entries()[size_t(selected)].key;if(favouriteKeys.contains(key))favouriteKeys.removeString(key);else favouriteKeys.add(key);savePreferences();rebuild(true);}
    static bool hasTag(const juce::String& tags,const juce::String& filter){auto t=juce::StringArray::fromTokens(tags,",","");t.trim();return t.contains(filter,true);}
    static juce::String rowTags(const PresetLibrary::Entry& entry){
        auto all=juce::StringArray::fromTokens(entry.tags,",","");all.trim();juce::StringArray shown;
        for(const auto& tag:all){if(tag.isEmpty()||tag==entry.category||tag==PresetLibrary::browseCategory(entry.category)||tag=="Curated 300"||tag.startsWith("Level Matched ")||tag.startsWith("Studio Overhaul ")||tag=="INFINITY"||tag=="Studio Research"||tag.startsWith("Research "))continue;if(shown.size()<4)shown.add(tag);}
        return shown.joinIntoString(" · ");
    }
    int getNumRows()override{return int(visible.size());}
    void rebuild(bool keepHighlight=false){
        const auto highlighted=keepHighlight&&selected>=0&&selected<int(p.presetBank().entries().size())?p.presetBank().entries()[size_t(selected)].key:juce::String{};
        const auto key=p.selectedPresetKey();visible.clear();const auto filter=tagFilter.getSelectedId()>1?tagFilter.getText():juce::String{},category=categoryFilter.getSelectedId()>1?categoryFilter.getText():juce::String{},query=search.getText().trim().substring(0,256);const presetsearch::Query parsed(query);const auto bankId=selectedBank();const auto& bank=p.presetBank().entries();
        for(size_t i=0;i<bank.size();++i){const auto& e=bank[i];const auto group=PresetLibrary::browseCategory(e.category);if((bankId.isEmpty()||bankId==e.bankId)&&(category.isEmpty()||category.equalsIgnoreCase(group))&&(filter.isEmpty()||hasTag(e.tags+","+group,filter))&&parsed.matchesEntry(e.name,e.category+" "+group,e.creator,e.tags)&&(!favouritesOnly.getToggleState()||favouriteKeys.contains(e.key))&&(originFilter==0||(originFilter==1&&PresetLibrary::isFactoryEntry(e))||(originFilter==2&&!PresetLibrary::isFactoryEntry(e))||(originFilter==3&&PresetLibrary::isEditedEntry(e))||(originFilter==4&&recentOrder.contains(e.key))))visible.push_back(int(i));}
        if(viewSort==1||viewSort==2||originFilter==4)std::stable_sort(visible.begin(),visible.end(),[&](int a,int b){const auto& left=bank[size_t(a)];const auto& right=bank[size_t(b)];if(viewSort==1||viewSort==2)return left.name.compareIgnoreCase(right.name)*(viewSort==2?-1:1)<0;return recentOrder.indexOf(left.key)<recentOrder.indexOf(right.key);});
        PresetLibrary::groupBrowseIndices(bank,visible,viewSort==3);
        selected=-1;list.deselectAllRows();list.updateContent();list.repaint();const int index=p.presetBank().indexForKey(highlighted.isNotEmpty()?highlighted:key);for(size_t i=0;i<visible.size();++i)if(visible[i]==index){list.selectRow(int(i));list.scrollToEnsureRowIsOnscreen(int(i));break;}
        empty.setText("No matching sounds"+(query.isNotEmpty()?" for \""+query.substring(0,60)+"\"":juce::String{})+(category.isNotEmpty()?" in "+category:juce::String{})+". Clear the search or choose All sounds.",juce::dontSendNotification);empty.setVisible(visible.empty());
        clearFilters.setEnabled(bankFilter.getSelectedId()>1||originFilter!=0||viewSort!=0||favouritesOnly.getToggleState()||categoryFilter.getSelectedId()>1||tagFilter.getSelectedId()>1||search.getText().isNotEmpty());int loaded=-1;const int loadedIndex=p.presetBank().indexForKey(key);for(size_t i=0;i<visible.size();++i)if(visible[i]==loadedIndex)loaded=int(i);results.setText(juce::String(int(visible.size()))+" / "+juce::String(int(bank.size()))+" sounds"+(loaded>=0?"  |  loaded "+juce::String(loaded+1)+" / "+juce::String(int(visible.size())):juce::String{}),juce::dontSendNotification);previousVisible.setEnabled(!visible.empty());nextVisible.setEnabled(!visible.empty());updateActions();
    }
    bool canOverwriteLoaded()const{return p.presetBank().canRemove(selected)&&selected==p.presetBank().indexForKey(p.selectedPresetKey());}
    void updateActions(){for(int i:{3,5,6,11,12})actions[size_t(i)].setEnabled(selected>=0);actions[2].setEnabled(canOverwriteLoaded());deleteButton.setEnabled(p.presetBank().canRemove(selected));actions[4].setEnabled(deleteButton.isEnabled());actions[5].setEnabled(selected>0);actions[6].setEnabled(selected>=0&&selected<int(p.presetBank().entries().size())-1);actions[13].setEnabled(parentA.isNotEmpty()&&parentB.isNotEmpty());favourite.setEnabled(selected>=0);favourite.setButtonText(selected>=0&&favouriteKeys.contains(p.presetBank().entries()[size_t(selected)].key)?"FAV -":"FAV +");}
    void selectBank(const juce::String& id){
        const int index=bankIds.indexOf(id);
        bankFilter.setSelectedId(index<0?1:index+2,juce::dontSendNotification);
    }
    void updateBanks(){
        const auto current=selectedBank();
        std::vector<std::pair<juce::String,juce::String>> banks;
        for(const auto& entry:p.presetBank().entries())
            if(entry.bankId.isNotEmpty()&&std::none_of(banks.begin(),banks.end(),
                [&](const auto& bank){return bank.first==entry.bankId;}))
                banks.emplace_back(entry.bankId,entry.bankName.isEmpty()?entry.bankId:entry.bankName);
        std::stable_sort(banks.begin(),banks.end(),[](const auto& a,const auto& b){
            return a.second.compareIgnoreCase(b.second)<0;
        });
        bankIds.clear();
        bankFilter.clear(juce::dontSendNotification);
        bankFilter.addItem("All banks",1);
        for(const auto& [id,name]:banks){
            bankIds.add(id);
            const bool duplicate=std::count_if(banks.begin(),banks.end(),
                [&](const auto& bank){return bank.second.equalsIgnoreCase(name);})>1;
            bankFilter.addItem(duplicate?name+" ("+id+")":name,bankIds.size()+1);
        }
        selectBank(current);
    }
    void clearBrowserFilters(){
        originFilter=0;viewSort=0;
        selectBank({});
        favouritesOnly.setToggleState(false,juce::dontSendNotification);
        categoryFilter.setSelectedId(1,juce::dontSendNotification);
        tagFilter.setSelectedId(1,juce::dontSendNotification);
        search.setText({},false);
    }
    void filters(){
        updateBanks();
        const auto current=tagFilter.getText(),currentCategory=categoryFilter.getText();juce::StringArray values,categories;for(const auto& e:p.presetBank().entries()){categories.add(PresetLibrary::browseCategory(e.category));auto t=juce::StringArray::fromTokens(e.tags,",","");t.trim();t.removeEmptyStrings();values.addArray(t);}values.removeDuplicates(true);values.sort(true);categories.removeDuplicates(true);categories.sort(true);
        tagFilter.clear(juce::dontSendNotification);tagFilter.addItem("All tags",1);for(int i=0;i<values.size();++i)tagFilter.addItem(values[i],i+2);const int previous=values.indexOf(current,true);tagFilter.setSelectedId(previous>=0?previous+2:1,juce::dontSendNotification);
        categoryFilter.clear(juce::dontSendNotification);categoryFilter.addItem("All sounds",1);for(int i=0;i<categories.size();++i)categoryFilter.addItem(categories[i],i+2);categoryFilter.setSelectedId(categories.indexOf(currentCategory,true)>=0?categories.indexOf(currentCategory,true)+2:1,juce::dontSendNotification);
    }
    void metadata(){if(p.comparingOriginalPreset())p.compareOriginalPreset(false);p.state.state.setProperty("presetDisplayName",name.getText().trim().substring(0,64),nullptr);p.state.state.setProperty("creator",creator.getText().trim().substring(0,64),nullptr);p.state.state.setProperty("tags",presetsearch::cleanTags(tags.getText()).substring(0,512),nullptr);}
    void show(const juce::Result& result,const juce::String& success){message.setText(result.wasOk()?success:result.getErrorMessage(),juce::dontSendNotification);if(result.wasOk()){filters();rebuild();if(changed)changed();}}
    void confirmDelete(int index){
        auto& library=p.presetBank();
        if(!library.canRemove(index))return;
        const auto entry=library.entries()[size_t(index)];
        const auto details=PresetLibrary::isFactoryEntry(entry)
            ?"Restore Factory can bring this sound back."
            :"A copy is kept in the Deleted presets folder.";
        const juce::Component::SafePointer<PresetPanel> safe(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,"Delete preset?",
            "Remove "+entry.name+" from the bank. "+details,"Delete","Cancel",this,
            juce::ModalCallbackFunction::create([safe,key=entry.key](int confirmed){
                if(!safe||!confirmed)return;
                auto& bank=safe->p.presetBank();
                auto result=bank.reload();
                if(result.wasOk())result=bank.remove(bank.indexForKey(key));
                if(result.wasOk()){
                    safe->recentKeys.removeString(key);
                    safe->recentOrder.removeString(key);
                    safe->favouriteKeys.removeString(key);
                    safe->savePreferences();
                }
                safe->show(result,"Preset removed from the bank.");
                if(result.failed()){safe->filters();safe->rebuild();}
            }));
    }
    void selectedRowsChanged(int row)override{selected=row>=0&&row<int(visible.size())?visible[size_t(row)]:-1;updateActions();if(selected<0){name.setText(p.state.state.getProperty("presetDisplayName","Untitled").toString(),false);creator.setText(p.state.state.getProperty("creator").toString(),false);tags.setText(p.state.state.getProperty("tags").toString(),false);return;}const auto& e=p.presetBank().entries()[size_t(selected)];name.setText(e.name,false);creator.setText(e.creator,false);tags.setText(e.tags,false);}
    void loadRow(int row){if(row<0||row>=int(visible.size()))return;const int index=visible[size_t(row)];const auto key=p.presetBank().entries()[size_t(index)].key;
        if(key==p.selectedPresetKey()){rememberLoaded(key);if(presetLoaded)presetLoaded();return;}const auto result=p.loadBankPreset(index);if(result.wasOk())rememberLoaded(key);show(result,"Loaded. Edit your sound, then Overwrite to update this slot.");if(result.wasOk()&&presetLoaded)presetLoaded();}
    juce::String getTooltipForRow(int row)override {if(row<0||row>=int(visible.size()))return {};const auto& e=p.presetBank().entries()[size_t(visible[size_t(row)])];return e.name+"\n"+PresetLibrary::browseCategory(e.category)+(e.creator.isNotEmpty()?" | "+e.creator:juce::String{})+(e.tags.isNotEmpty()?"\n"+e.tags:juce::String{})+(e.key==p.selectedPresetKey()?"\nCurrently loaded":"\nEnter or click to load");}
    juce::String getNameForRow(int row)override {return getTooltipForRow(row).replace("\n",", ");}

    void listBoxItemClicked(int row,const juce::MouseEvent& event)override{if(event.mods.isPopupMenu()){
        list.selectRow(row);if(selected<0)return;const auto key=p.presetBank().entries()[size_t(selected)].key;
        juce::PopupMenu menu;menu.addItem(1,"Toggle favourite");menu.addItem(2,"Copy preset name");menu.addItem(3,"Copy creator");menu.addItem(4,"Copy tags");menu.addSeparator();menu.addItem(5,"Delete preset",p.presetBank().canRemove(selected));juce::Component::SafePointer<PresetPanel> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&list),[safe,key](int action){if(!safe)return;const int index=safe->p.presetBank().indexForKey(key);if(index<0)return;
            if(action==5){safe->confirmDelete(index);return;}
            if(action==1){if(safe->favouriteKeys.contains(key))safe->favouriteKeys.removeString(key);else safe->favouriteKeys.add(key);safe->savePreferences();safe->rebuild(true);}
            if(action>=2&&action<=4){const auto& entry=safe->p.presetBank().entries()[size_t(index)];juce::SystemClipboard::copyTextToClipboard(action==2?entry.name:action==3?entry.creator:entry.tags);}
        });return;}loadRow(row);}

    void listBoxItemDoubleClicked(int row,const juce::MouseEvent&)override{loadRow(row);}
    void returnKeyPressed(int row)override{loadRow(row);}
    void paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool chosen)override{if(row<0||row>=int(visible.size()))return;const auto& e=p.presetBank().entries()[size_t(visible[size_t(row)])];if(chosen){g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2d4451),0,0,juce::Colour(0xff1b2124),float(width),0,false));g.fillRect(0,0,width,height);g.setColour(instrument::colour(instrument::pink));g.fillRect(0,3,2,height-6);}else if(row%2==0){g.setColour(juce::Colour(0x08d9eaff));g.fillRect(0,0,width,height);}if(row>0&&!PresetLibrary::browseCategory(p.presetBank().entries()[size_t(visible[size_t(row-1)])].category).equalsIgnoreCase(PresetLibrary::browseCategory(e.category))){g.setColour(juce::Colour(0xff414c55));g.drawHorizontalLine(0,4,float(width-4));}g.setFont(chosen?instrument::heading(12):instrument::body(12));g.setColour(juce::Colour(e.key==p.selectedPresetKey()?0xffa5dcf8:0xffdbd6df));g.drawText((e.key==p.selectedPresetKey()?juce::String(" > "):juce::String{})+(favouriteKeys.contains(e.key)?juce::String("* "):juce::String{})+e.name+(PresetLibrary::isFactoryEntry(e)&&PresetLibrary::isEditedEntry(e)?"  * EDITED":""),8,1,width-200,18,juce::Justification::centredLeft);g.setFont(instrument::body(10));g.setColour(juce::Colour(0xff9aa0a8));g.drawText(e.creator+(e.creator.isNotEmpty()&&rowTags(e).isNotEmpty()?"  |  ":"")+rowTags(e),8,19,width-20,height-19,juce::Justification::centredLeft);g.setColour(juce::Colour(0xff9aa0a8));g.drawText(PresetLibrary::browseCategory(e.category),width-190,1,180,18,juce::Justification::centredRight);}
    void saveAs(bool edits){metadata();auto filename=juce::File::createLegalFileName(name.getText().trim());if(filename.isEmpty())filename="Untitled";chooser=std::make_unique<juce::FileChooser>(edits?"Export factory replacements ZIP":"Save preset as",p.presetExportFolder().getChildFile(edits?"SPACE_INFINITY_Factory_Edits.zip":filename+".sipreset"),edits?"*.zip":"*.sipreset");juce::Component::SafePointer<PresetPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,edits](const juce::FileChooser& c){if(!safe||c.getResult()==juce::File{})return;auto file=c.getResult().withFileExtension(edits?"zip":"sipreset");const auto result=edits?safe->p.presetBank().exportEdits(file):safe->p.exportPreset(file,true);safe->message.setText(result.failed()?result.getErrorMessage():juce::String(edits?"Exported all factory replacements with creator/tags. Upload this ZIP for the finished bank.":"Saved portable preset."),juce::dontSendNotification);});}
    void loadBankFile(const juce::File& file){
        auto& library=p.presetBank();
        auto result=library.reload();
        int count=0;
        juce::String id;
        if(result.wasOk())result=library.importBank(file,count,&id);
        if(result.wasOk())clearBrowserFilters();
        filters();
        if(result.wasOk())selectBank(id);
        rebuild();
        const auto status=result.failed()?result.getErrorMessage()
            :count==0?juce::String("Bank opened. Its sounds were already installed.")
                     :"Bank loaded. "+juce::String(count)+" sounds added or updated.";
        message.setText(status,juce::dontSendNotification);
        if(changed)changed();
    }
    void importPreset(bool bankOnly=false){
        chooser=std::make_unique<juce::FileChooser>(bankOnly?"Load Infinity bank ZIP":"Import preset or bank ZIP",
            juce::File{},bankOnly?"*.zip":"*.sipreset;*.zip");
        juce::Component::SafePointer<PresetPanel> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,bankOnly](const juce::FileChooser& c){
            if(!safe||c.getResult()==juce::File{})return;
            const auto file=c.getResult();
            if(bankOnly||file.hasFileExtension("zip")){safe->loadBankFile(file);return;}juce::MemoryBlock bytes;if(file.getSize()>512*1024*1024||!file.loadFileAsData(bytes)){safe->show(juce::Result::fail("Cannot read preset."),{});return;}auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),int(bytes.getSize()));if(!xml||!xml->hasTagName("PARAMETERS")){safe->show(juce::Result::fail("Not an Infinity preset."),{});return;}juce::String key;safe->show(safe->p.presetBank().add(file.getFileNameWithoutExtension(),bytes,key),"Imported preset, including creator and tags.");});}
public:
    void setViewOptions(int origin,int sort){originFilter=juce::jlimit(0,4,origin);viewSort=juce::jlimit(0,3,sort);if(originFilter==4)recentOrder=recentKeys;rebuild();}
    bool keyPressed(const juce::KeyPress& key)override{
        if(key.getModifiers().isCommandDown()&&key.getKeyCode()=='F'){search.grabKeyboardFocus();search.selectAll();return true;}
        if(key.getModifiers().isAltDown()&&(key.getKeyCode()==juce::KeyPress::leftKey||key.getKeyCode()==juce::KeyPress::rightKey)){stepVisible(key.getKeyCode()==juce::KeyPress::leftKey?-1:1);return true;}
        if(key.getKeyCode()==juce::KeyPress::F2Key&&selected>=0){editing=true;editTools.setToggleState(true,juce::dontSendNotification);resized();name.grabKeyboardFocus();name.selectAll();return true;}
        if(key.getKeyCode()==juce::KeyPress::deleteKey&&list.hasKeyboardFocus(true)&&p.presetBank().canRemove(selected)){confirmDelete(selected);return true;}
        if(key.getKeyCode()==juce::KeyPress::spaceKey&&list.hasKeyboardFocus(true)){loadRow(list.getSelectedRow());return true;}
        return false;
    }
    PresetPanel(SpaceInfinityProcessor& processor,std::function<void()> callback,std::function<void()> onPresetLoaded={}):p(processor),changed(std::move(callback)),presetLoaded(std::move(onPresetLoaded)),browserFile(processor.presetBank().folder().getChildFile("browser-preferences.xml")){setSize(740,600);addAndMakeVisible(list);list.setRowHeight(40);list.setTooltip("Arrow keys highlight; Enter or Space loads. Alt-left/right steps through this view. Ctrl-F searches; F2 edits the highlighted sound.");list.setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff15181a));for(auto* e:{&name,&creator,&tags,&search}){addAndMakeVisible(*e);e->setFont(instrument::body(13));}name.setName("Preset name");creator.setName("Preset creator");tags.setName("Preset tag editor");empty.setName("Preset empty results");name.setInputRestrictions(64);creator.setInputRestrictions(64);tags.setInputRestrictions(512);search.setName("Preset search");search.setTitle("Search presets");search.setDescription("Search names, sound types, creators and tags. Escape clears only the search; Enter loads a result and returns to playing.");search.setInputRestrictions(256);search.setTextToShowWhenEmpty("Search: warm bass, -bright, \"choir stab\"",juce::Colours::grey);creator.setTextToShowWhenEmpty("Preset creator's name",juce::Colours::grey);tags.setTextToShowWhenEmpty("Your tags, separated by commas",juce::Colours::grey);const char* captions[]{"NAME","CREATOR","TAGS"};for(int i=0;i<3;++i){labels[size_t(i)].setText(captions[i],juce::dontSendNotification);addAndMakeVisible(labels[size_t(i)]);}addAndMakeVisible(categoryFilter);categoryFilter.setName("Preset category");categoryFilter.onChange=[this]{rebuild();};addAndMakeVisible(clearFilters);clearFilters.setName("Clear preset filters");clearFilters.onClick=[this]{clearBrowserFilters();rebuild();};addAndMakeVisible(bankFilter);bankFilter.setName("Preset bank filter");bankFilter.onChange=[this]{rebuild();};addAndMakeVisible(loadBankButton);loadBankButton.setName("Load Bank");loadBankButton.setTooltip("Open a Space Infinity preset bank ZIP and browse its sounds.");loadBankButton.onClick=[this]{importPreset(true);};results.setFont(instrument::body(11));results.setName("Preset results count");addAndMakeVisible(results);addAndMakeVisible(editTools);editTools.setClickingTogglesState(true);editTools.onClick=[this]{editing=editTools.getToggleState();resized();};editTools.setTooltip("Show saving, tags, factory replacements and hybrid controls.");addAndMakeVisible(tagFilter);tagFilter.setName("Preset tags");tagFilter.onChange=[this]{rebuild();};search.onTextChange=[this]{rebuild();};search.onEscapeKey=[this]{if(search.getText().isNotEmpty())search.clear();else list.grabKeyboardFocus();};search.onReturnKey=[this]{if(!visible.empty()){const int row=juce::jmax(0,list.getSelectedRow());list.selectRow(row);loadRow(row);}};list.setWantsKeyboardFocus(true);filters();
        const char* names[]{"SAVE NEW","SAVE AS...","OVERWRITE","SAVE DETAILS","DELETE","MOVE UP","MOVE DOWN","A-Z","","REFRESH","IMPORT","PARENT A","PARENT B","HYBRIDISE","EXPORT EDITS ZIP"};for(int i=0;i<15;++i){actions[size_t(i)].setButtonText(names[i]);addAndMakeVisible(actions[size_t(i)]);}
        actions[0].onClick=[this]{metadata();show(p.saveNewPreset(name.getText()),"Saved new sound with creator and tags.");};actions[1].onClick=[this]{saveAs(false);};actions[2].setName("Overwrite loaded preset");actions[2].setTooltip("Overwrite the loaded factory or user preset with your current edits. Keeps its slot and backs up its previous state. Load a preset first; Init cannot be overwritten.");actions[2].onClick=[this]{if(!canOverwriteLoaded())return;metadata();show(p.replaceBankPreset(selected),"Preset overwritten. Previous version backed up.");};actions[3].onClick=[this]{auto r=p.presetBank().updateDetails(selected,name.getText(),creator.getText(),presetsearch::cleanTags(tags.getText()));if(r.wasOk()&&selected==p.presetBank().indexForKey(p.selectedPresetKey())){metadata();p.state.state.setProperty("presetDisplayName",name.getText().trim(),nullptr);}show(r,"Saved name, creator and tags. Sound settings preserved.");};actions[4].onClick=deleteButton.onClick=[this]{confirmDelete(selected);};deleteButton.setName("Delete selected preset");deleteButton.setTooltip("Delete the highlighted preset from the bank.");addAndMakeVisible(deleteButton);for(int i=5;i<7;++i)actions[size_t(i)].onClick=[this,i]{show(p.presetBank().move(selected,i==5?-1:1),"Moved preset.");};actions[7].onClick=[this]{show(p.presetBank().sortByName(),"Sorted.");};actions[9].onClick=[this]{show(p.presetBank().reload(),"Refreshed bank.");};actions[10].onClick=[this]{importPreset();};for(int i=11;i<13;++i)actions[size_t(i)].onClick=[this,i]{if(selected<0)return;const auto& e=p.presetBank().entries()[size_t(selected)];(i==11?parentA:parentB)=e.key;message.setText(juce::String(i==11?"Parent A: ":"Parent B: ")+e.name,juce::dontSendNotification);updateActions();};actions[13].onClick=[this]{const auto author=creator.getText();auto result=p.hybridisePresets(p.presetBank().indexForKey(parentA),p.presetBank().indexForKey(parentB),float(blend.getValue()));if(result.wasOk()){name.setText(p.state.state.getProperty("presetDisplayName").toString(),false);creator.setText(author,false);tags.setText(p.state.state.getProperty("tags").toString(),false);metadata();}show(result,"Hybrid ready to preview. Parent A retains sample/wavetable assets; filter/envelope/FX are blended. Save New to keep it.");};actions[14].onClick=[this]{saveAs(true);};blend.setRange(0,1,.01);blend.setValue(.5);blend.setSliderStyle(juce::Slider::LinearHorizontal);blend.setTextBoxStyle(juce::Slider::TextBoxRight,false,55,22);blend.textFromValueFunction=[](double v){return juce::String(v*100,0)+"% B";};blend.updateText();blendLabel.setText("HYBRID A / B",juce::dontSendNotification);addAndMakeVisible(blend);addAndMakeVisible(blendLabel);addAndMakeVisible(message);message.setFont(instrument::body(11));message.setText("Load a sound, edit it, then Overwrite to save it in the same slot.",juce::dontSendNotification);addAndMakeVisible(favouritesOnly);addAndMakeVisible(favourite);addAndMakeVisible(empty);favouritesOnly.setName("Show favourite presets");favourite.setName("Toggle selected preset favourite");favouritesOnly.onClick=[this]{rebuild();};favourite.onClick=[this]{toggleFavourite();};favourite.setTooltip("Mark the highlighted sound as a favourite without changing its preset file.");search.setTooltip("Use several words in any order. Quoted phrases stay together. Prefix a word with - to exclude it. Use name:, type:, tag: or creator: to target a field; | means OR. Enter loads the highlighted result.");empty.setText("No matching sounds. Clear filters or try fewer search words.",juce::dontSendNotification);empty.setJustificationType(juce::Justification::centred);empty.setInterceptsMouseClicks(false,false);addAndMakeVisible(viewTools);addAndMakeVisible(previousVisible);addAndMakeVisible(nextVisible);viewTools.setName("Preset view options");viewTools.onClick=[this]{showViewTools();};previousVisible.setName("Previous filtered preset");nextVisible.setName("Next filtered preset");previousVisible.onClick=[this]{stepVisible(-1);};nextVisible.onClick=[this]{stepVisible(1);};previousVisible.setTooltip("Previous sound in this filtered view. Alt-left also works when the browser has focus.");nextVisible.setTooltip("Next sound in this filtered view. Alt-right also works when the browser has focus.");if(auto saved=juce::parseXML(preferenceFile())){originFilter=juce::jlimit(0,4,saved->getIntAttribute("origin"));viewSort=juce::jlimit(0,3,saved->getIntAttribute("viewSort"));for(auto* item:saved->getChildIterator())if(item->hasTagName("FAVOURITE"))favouriteKeys.addIfNotAlreadyThere(item->getStringAttribute("key"));else if(item->hasTagName("RECENT")&&recentKeys.size()<20)recentKeys.addIfNotAlreadyThere(item->getStringAttribute("key"));const auto restore=[](juce::ComboBox& box,const juce::String& value){for(int i=0;i<box.getNumItems();++i)if(box.getItemText(i)==value){box.setSelectedItemIndex(i,juce::dontSendNotification);break;}};restore(categoryFilter,saved->getStringAttribute("category"));restore(tagFilter,saved->getStringAttribute("tag"));selectBank(saved->getStringAttribute("bank"));search.setText(saved->getStringAttribute("query").substring(0,256),false);favouritesOnly.setToggleState(saved->getBoolAttribute("favouritesOnly"),juce::dontSendNotification);}rememberLoaded(p.selectedPresetKey());recentOrder=recentKeys;rebuild();resized();}
    ~PresetPanel()override{savePreferences();list.setModel(nullptr);}
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff232629));}
    void paintOverChildren(juce::Graphics& g)override{if(list.hasKeyboardFocus(true)){g.setColour(juce::Colour(0xff76ceff));g.drawRoundedRectangle(list.getBounds().toFloat().reduced(.5f),2,1);}}
    void resized()override{
        const int width=getWidth()-24;categoryFilter.setBounds(12,10,150,28);tagFilter.setBounds(170,10,155,28);search.setBounds(333,10,juce::jmax(100,width-403),28);clearFilters.setBounds(getWidth()-82,10,70,28);results.setBounds(12,42,width-405,24);viewTools.setBounds(getWidth()-397,42,61,24);favouritesOnly.setBounds(getWidth()-332,42,112,24);favourite.setBounds(getWidth()-216,42,76,24);editTools.setBounds(getWidth()-132,42,120,24);
        loadBankButton.setBounds(12,72,112,26);bankFilter.setBounds(132,72,width-120,26);
        const int listHeight=juce::jmax(95,getHeight()-(editing?387:140));list.setBounds(12,104,width,listHeight);empty.setBounds(list.getBounds().reduced(12).withHeight(60));int y=list.getBottom()+7;std::array<juce::TextEditor*,3> editors{&name,&creator,&tags};for(int i=0;i<3;++i){labels[size_t(i)].setVisible(editing);editors[size_t(i)]->setVisible(editing);labels[size_t(i)].setBounds(12,y,75,24);editors[size_t(i)]->setBounds(90,y,width-78,24);y+=28;}
        blendLabel.setVisible(editing);blend.setVisible(editing);message.setVisible(true);blendLabel.setBounds(12,y,120,25);blend.setBounds(130,y,width-118,25);y+=30;for(int i=0;i<15;++i){actions[size_t(i)].setVisible((editing&&i!=8)||i==2);actions[size_t(i)].setBounds(12+(i%5)*width/5,y+(i/5)*31,width/5-5,27);}if(!editing)actions[2].setBounds(getWidth()-267,list.getBottom()+4,104,25);deleteButton.setVisible(!editing);deleteButton.setBounds(getWidth()-156,list.getBottom()+4,72,25);previousVisible.setVisible(!editing);nextVisible.setVisible(!editing);previousVisible.setBounds(getWidth()-76,list.getBottom()+4,28,25);nextVisible.setBounds(getWidth()-43,list.getBottom()+4,28,25);message.setBounds(editing?juce::Rectangle<int>(12,y+96,width,58):juce::Rectangle<int>(12,list.getBottom()+4,width-267,25));
    }
};

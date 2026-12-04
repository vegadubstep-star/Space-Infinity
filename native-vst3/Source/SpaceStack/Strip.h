#pragma once
struct Strip:Component,FileDragAndDropTarget,Timer{
 cv::Unit& unit;ResetChoice bank,division;TextButton back{"<"},forward{">"},load{"LOAD"};ResetButton phase{"MIN"},off{"BYPASS"};
 TextButton more{"More IR"};ResetButton reverse{"Reverse"};std::unique_ptr<State::ButtonAttachment> rev;ResetSlider knobs[17];Label labels[17];std::unique_ptr<State::SliderAttachment> sa[17];std::unique_ptr<State::ComboBoxAttachment> ca,cb;std::unique_ptr<State::ButtonAttachment> pa,ba;
 std::unique_ptr<FileChooser> chooser;String status;std::array<float,140> graph{};
 void browse(){chooser=std::make_unique<FileChooser>("Load impulse",File{},"*.wav;*.aif;*.aiff");Component::SafePointer<Strip> self(this);
 chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[self](const FileChooser& f){if(self&&f.getResult().existsAsFile())self->unit.load(f.getResult());});}
 bool isInterestedInFileDrag(const StringArray& files)override{return files.size()==1&&File(files[0]).hasFileExtension("wav;aif;aiff");}
 void filesDropped(const StringArray& files,int,int)override{unit.load(File(files[0]));}
 void mouseDown(const MouseEvent& e)override{if(e.mods.isPopupMenu()){PopupMenu m;m.addItem(1,"Load IR...");Component::SafePointer<Strip> self(this);m.showMenuAsync(PopupMenu::Options(),[self](int i){if(i==1&&self)self->browse();});}}
 WetGraph wetGraph;TextButton wetTab{"Wet EQ"};
 TextButton mainPage{"Shape"},editPage{"Tone & IR"};
 void showEdit(bool edit){
 wetGraph.setVisible(false);wetTab.setToggleState(false,dontSendNotification);mainPage.setToggleState(!edit,dontSendNotification);editPage.setToggleState(edit,dontSendNotification);
 for(int i=0;i<17;i++){knobs[i].setVisible(false);labels[i].setVisible(false);}
 auto put=[&](int i,int col,String name){auto& s=knobs[i];s.setVisible(true);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,edit?72:84,20);s.setBounds(352+(edit?79:90)*col,77,edit?77:88,107);
 auto& t=labels[i];t.setVisible(true);t.setText(name,dontSendNotification);t.setJustificationType(Justification::centred);t.setBounds(352+(edit?79:90)*col,54,edit?77:88,22);};
 if(edit){int ids[]={14,15,16,11,12,13,6};for(int i=0;i<7;i++)put(ids[i],i,StringArray{"BASS dB","MID dB","TREBLE dB","WIDTH %","START %","END %","IR GAIN"}[i]);}
 else{int order[]={0,1,2,3,4,5};for(int j=0;j<6;j++)put(order[j],j,StringArray{"SIZE","TONE","ATTACK","DECAY","DAMP","PRE-DELAY"}[j]);}
 put(7,edit?7:6,"MIX");division.setVisible(!edit);phase.setVisible(edit);reverse.setVisible(edit);
 }
 explicit Strip(cv::Unit& u):unit(u){
 bank.addItemList(cv::names,1);division.addItemList(cv::divisions,1);
 addAndMakeVisible(bank);addAndMakeVisible(division);bank.setBounds(151,79,132,24);division.setBounds(492,107,69,23);
 ca=std::make_unique<State::ComboBoxAttachment>(u.st,"ir",bank);cb=std::make_unique<State::ComboBoxAttachment>(u.st,"division",division);
 for(auto* b:std::initializer_list<TextButton*>{&back,&forward,&load,&phase,&off})addAndMakeVisible(b);
 back.setBounds(120,79,30,24);forward.setBounds(284,79,30,24);load.setBounds(34,80,68,23);phase.setBounds(456,49,35,24);off.setBounds(903,107,72,23);
 phase.setClickingTogglesState(true);off.setClickingTogglesState(true);
 pa=std::make_unique<State::ButtonAttachment>(u.st,"minimum",phase);ba=std::make_unique<State::ButtonAttachment>(u.st,"cvOff",off);
 back.onClick=[this]{bank.setSelectedItemIndex((bank.getSelectedItemIndex()+9)%10,sendNotificationSync);};
 forward.onClick=[this]{bank.setSelectedItemIndex((bank.getSelectedItemIndex()+1)%10,sendNotificationSync);};load.onClick=[this]{browse();};
 const char* captions[]={"SIZE","TONE","ATTACK","DECAY","DAMP","PRE-DLY","IR GAIN","MIX","LEVEL"};
 int xs[]={319,387,630,630,763,492,763,831,908};
 for(int i=0;i<9;i++){auto& k=knobs[i];auto& l=labels[i];addAndMakeVisible(k);addAndMakeVisible(l);
 bool small=i==2||i==3||i==4||i==6;int y=i==3||i==6?69:4;
 k.setSliderStyle(i==8?Slider::LinearVertical:Slider::RotaryHorizontalVerticalDrag);
 k.setTextBoxStyle(Slider::TextBoxBelow,false,64,16);k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
 k.setBounds(xs[i],small?y:23,68,small?64:81);l.setText(captions[i],dontSendNotification);l.setJustificationType(Justification::centred);
 l.setBounds(small?xs[i]-67:xs[i],small?y+12:3,68,22);
 sa[i]=std::make_unique<State::SliderAttachment>(u.st,cv::keys[i],k);k.setNumDecimalPlacesToDisplay(2);
 }
 addAndMakeVisible(more);more.setBounds(27,171,115,29);
 more.onClick=[this]{PopupMenu menu;for(int j=0;j<cv::bonus.size();j++)menu.addItem(j+1,cv::bonus[j]);Component::SafePointer<Strip> self(this);menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&more),[self](int i){if(self&&i)self->unit.factory(i-1);});};
 addAndMakeVisible(reverse);reverse.setBounds(151,171,103,29);reverse.setClickingTogglesState(true);rev=std::make_unique<State::ButtonAttachment>(u.st,"irReverse",reverse);
 for(int i=9;i<17;i++){int x=271+(i-9)*142;auto& k=knobs[i];addAndMakeVisible(k);k.setBounds(x,169,131,29);k.setSliderStyle(Slider::LinearHorizontal);k.setTextBoxStyle(Slider::TextBoxRight,false,63,20);sa[i]=std::make_unique<State::SliderAttachment>(u.st,cv::keys[i],k);
 auto& t=labels[i];addAndMakeVisible(t);t.setBounds(x,143,131,23);t.setText(StringArray{"HP Hz","LP Hz","Width %","Start %","End %","Bass dB","Mid dB","Treble dB"}[i-9],dontSendNotification);}
 for(auto& l:labels)l.setFont(Hardware::type(12,.05f,true));addAndMakeVisible(mainPage);addAndMakeVisible(editPage);mainPage.setBounds(356,12,106,29);editPage.setBounds(469,12,116,29);
 addAndMakeVisible(wetTab);wetTab.setBounds(592,12,114,29);
 for(int j=0;j<10;j++)wetGraph.p[j]=u.st.getParameter(cv::keys[14+j]);
 wetGraph.init(*this,u.st,u.wetTap);wetGraph.setBounds(12,44,974,166);
 wetTab.onClick=[this]{mainPage.setToggleState(false,dontSendNotification);editPage.setToggleState(false,dontSendNotification);wetTab.setToggleState(true,dontSendNotification);wetGraph.rate=unit.sr;wetGraph.refresh();wetGraph.setVisible(true);wetGraph.toFront(false);};
 mainPage.onClick=[this]{showEdit(false);};editPage.onClick=[this]{showEdit(true);};
 back.setBounds(24,121,32,26);bank.setBounds(59,121,237,26);forward.setBounds(299,121,32,26);
 load.setBounds(24,175,140,26);more.setBounds(171,175,160,26);division.setBounds(800,185,92,24);
 phase.setButtonText("Min phase");phase.setBounds(721,14,120,26);reverse.setBounds(846,14,122,26);
 showEdit(false);startTimerHz(12);
 }
 void timerCallback()override{knobs[5].setEnabled(unit.v("division")==0);{ScopedLock lock(unit.files);status=unit.status;graph=unit.graph;}repaint();}
 void paint(Graphics& g)override{
 Hardware::panel(g,0,0,1000,214,0xff292c30,0xff181a1d);
 g.setColour(Colour(0xff0d1019));g.fillRoundedRectangle(24,12,307,101,5);
 g.setColour(Colour(0x27c4d4ef));for(int x=38;x<324;x+=35)g.drawVerticalLine(x,20,106);
 float peak=.000001f;for(float a:graph)peak=std::max(peak,std::abs(a));
 Path envelope;for(int j=0;j<280;j++){int i=j<140?j:279-j;float x=30+2.12f*i,y=62+(j<140?-44:44)*std::sqrt(std::abs(graph[i])/peak);if(j)envelope.lineTo(x,y);else envelope.startNewSubPath(x,y);}
 envelope.closeSubPath();g.setGradientFill(ColourGradient(Colour(0xff86e6ff),30,62,Colour(0xff9075fa),325,62,false));g.fillPath(envelope);g.strokePath(envelope,PathStrokeType(.8f));
 g.setColour(Colour(0xffe9edf4));g.setFont(Hardware::type(13.f,.02f));g.drawFittedText(status,24,149,307,21,Justification::centred,1);
 }
};

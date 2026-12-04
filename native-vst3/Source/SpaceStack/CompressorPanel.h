#pragma once
struct CompressorPanel:Component,Timer{
 fx5::Module& m;
 ResetSlider knobs[3][5],mix,makeup,splits[2];TextButton tabs[3];int active=0;ResetChoice detector;ResetButton off{"Bypass"};
 std::unique_ptr<Bound<Tree::SliderAttachment>> links[19];
 std::unique_ptr<Bound<Tree::ComboBoxAttachment>> mode;
 std::unique_ptr<juce::ParameterAttachment> bypass;
 TextButton history{"Reduction history"};float trail[3][240]{};int cursor=0,filled=0;
 int dragging=-1;float start=0;
 void selectBand(int band){
  active=band;
  for(int b=0;b<3;b++){
   tabs[b].setToggleState(b==active,dontSendNotification);
   for(auto& knob:knobs[b])knob.setVisible(b==active);
  }
  repaint();
 }
 String id(int i){return m.st.pre+fx5::key(8,i);}
 RangedAudioParameter& param(int i){return *m.st.tree.getParameter(id(i));}
 float val(int i){auto& p=param(i);return p.convertFrom0to1(p.getValue());}
 void set(int i,float v){auto& p=param(i);p.setValueNotifyingHost(p.convertTo0to1(jlimit(-18.f,18.f,v)));}
 explicit CompressorPanel(fx5::Module& module):m(module){
 const char* units[]={" dB"," : 1"," ms"," ms"," dB"};
 const char* tips[]={"Threshold for this band.","Compression ratio for this band.","Attack for this band.","Release for this band.","Gain for this band."};
 auto bind=[&](int slot,ResetSlider& s,int n,const char* suffix){
  addAndMakeVisible(s);links[slot]=std::make_unique<Bound<Tree::SliderAttachment>>(m.st.tree,id(n),s);
  s.setTextValueSuffix(suffix);
 };
 for(int b=0;b<3;b++){
  auto& tab=tabs[b];addAndMakeVisible(tab);tab.setBounds(460+68*b,7,65,28);
  tab.setButtonText(StringArray{"Low","Mid","High"}[b]);tab.onClick=[this,b]{selectBand(b);};
  tab.setColour(TextButton::buttonOnColourId,Colour(b==0?0xff999dff:b==1?0xff65c8ff:0xff9ce7ef));
  tab.setColour(TextButton::textColourOnId,Colour(0xff080d15));
  for(int j=0;j<5;j++){
   auto& s=knobs[b][j];s.setBounds(454+88*j,66,84,143);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
   s.setTextBoxStyle(Slider::TextBoxBelow,false,81,23);s.setTooltip(tips[j]);
   bind(5*b+j,s,j==4?9+b:fx5::bandStart(b)+j,units[j]);
  }
 }
 selectBand(0);
 mix.setBounds(894,66,84,143);mix.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
 mix.setTextBoxStyle(Slider::TextBoxBelow,false,81,23);mix.setTooltip("Wet/dry mix for all three bands.");bind(15,mix,6," %");
 makeup.setBounds(732,8,98,26);makeup.setSliderStyle(Slider::LinearBar);
 makeup.setTextBoxStyle(Slider::TextBoxLeft,false,98,26);makeup.setTooltip("Makeup gain for all three bands.");bind(16,makeup,1," dB");
 for(int j=0;j<2;j++){
  auto& s=splits[j];s.getProperties().set("split",true);s.setBounds(36+j*134,182,122,24);
  s.setSliderStyle(Slider::LinearBar);s.setTextBoxStyle(Slider::TextBoxLeft,false,122,24);
  s.setTooltip("Drag to change the crossover frequency or type a value.");bind(17+j,s,7+j," Hz");
 }
 detector.addItemList(StringArray{"Peak","RMS"},1);addAndMakeVisible(detector);detector.setBounds(304,182,119,24);
 mode=std::make_unique<Bound<Tree::ComboBoxAttachment>>(m.st.tree,id(12),detector);
 addAndMakeVisible(off);off.setBounds(890,9,88,26);off.setClickingTogglesState(true);
 off.parameter=&param(0);
 bypass=std::make_unique<juce::ParameterAttachment>(param(0),[this](float f){off.setToggleState(f>.5f,dontSendNotification);off.setButtonText(f>.5f?"Bypassed":"Bypass");},nullptr);
 bypass->sendInitialUpdate();off.onClick=[this]{bypass->setValueAsCompleteGesture(off.getToggleState()?1.f:0.f);};
 addAndMakeVisible(history);history.setBounds(841,7,140,28);history.setClickingTogglesState(true);
 history.onClick=[this]{history.setButtonText(history.getToggleState()?"Show level meters":"Reduction history");repaint();};
 startTimerHz(60);
 }
 ~CompressorPanel()override{if(dragging>=0)param(dragging).endChangeGesture();}
 float shown[6]{};bool ready=false;
 void timerCallback()override{
 for(int i=0;i<6;i++){float target=m.meter[i].load();float rate=std::abs(target)>std::abs(shown[i])?.66f:.16f;shown[i]+=rate*(target-shown[i]);}
 for(int j=0;j<3;j++)trail[j][cursor]=shown[j+3];cursor=(cursor+1)%240;filled=std::min(filled+1,240);ready=true;if(isShowing())repaint(22,14,416,143);}

 int band(const MouseEvent& e){return Rectangle<int>(25,41,405,112).contains(e.getPosition())?11-std::clamp((e.y-41)/37,0,2):-1;}
 void mouseDown(const MouseEvent& e)override{dragging=band(e);if(dragging>=0)selectBand(dragging-9);if(e.mods.isPopupMenu()&&dragging>=0){resetMenu(*this,{&param(dragging)});dragging=-1;return;}if(dragging>=0){start=val(dragging);param(dragging).beginChangeGesture();}}
 void mouseDrag(const MouseEvent& e)override{if(dragging>=0)set(dragging,start+(e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY())*(e.mods.isShiftDown()?.015f:.1f));}
 void mouseUp(const MouseEvent&)override{if(dragging>=0)param(dragging).endChangeGesture();dragging=-1;}
 void mouseDoubleClick(const MouseEvent& e)override{int i=band(e);if(i>=0){param(i).beginChangeGesture();set(i,0);param(i).endChangeGesture();}}
 void paint(Graphics& g)override{
 Hardware::panel(g,0,0,1000,224,0xff292c30,0xff181a1d);
 Hardware::glass(g,21,12,417,146,7);g.setColour(Colour(0xff444245));g.drawRoundedRectangle(21,12,417,146,7,1);
 g.setColour(Colour(0xffb7b4ac));g.setFont(Hardware::type(12,.09f,true));g.drawText("BAND",36,18,60,18,Justification::centredLeft);g.drawText(history.getToggleState()?"RECENT GAIN":"OUTPUT",99,18,100,18,Justification::centredLeft);
 g.drawText("REDUCTION",271,18,78,18,Justification::centredRight);g.drawText("TRIM",360,18,63,18,Justification::centred);
 g.setColour(Colour(0x21ffffff));for(int y:{77,114})g.drawHorizontalLine(y,35,422);for(int j=0;j<3;j++){int y=58+j*37,b=2-j;Colour colour(j==0?0xff9ce7ef:j==1?0xff65c8ff:0xff999dff);
 if(active==b){g.setColour(colour.withAlpha(.09f));g.fillRoundedRectangle(28.f,float(y-16),401.f,33.f,4.f);g.setColour(colour);g.fillRoundedRectangle(28.f,float(y-12),2.f,24.f,1.f);}
 float peak=ready?shown[b]:m.meter[b].load(),gr=ready?shown[3+b]:m.meter[3+b].load();g.setColour(colour);g.setFont(Hardware::type(14,.05f,true));g.drawText(StringArray{"HIGH","MID","LOW"}[j],36,y-11,57,22,Justification::centredLeft);
 if(history.getToggleState()){
 g.setColour(Colour(0xff364253));g.drawHorizontalLine(y-11,99,255);Path p;
 for(int t=0;t<filled;t++){float x=255-(filled-1-t)*156.f/239.f;float yy=y-11+24*fx5::clip(-trail[b][(cursor+240-filled+t)%240]/24);
 if(t)p.lineTo(x,yy);else p.startNewSubPath(x,yy);}
 g.setColour(colour);g.strokePath(p,PathStrokeType(1.6f));}else{
 Hardware::meter(g,99,y-4,156,8,float((54+20*std::log10(peak+1e-10))/54),colour);
 float w=156*fx5::clip(-gr/24);g.setColour(Colour(0xffe8a07d));if(w>0)g.fillRoundedRectangle(255.f-w,float(y+7),w,2.5f,1.f);}
 g.setColour(Colour(0xffd4cfc7));g.setFont(Hardware::type(15,.01f));g.drawText(String(std::abs(gr)<.05f?0.f:gr,1),270,y-11,77,22,Justification::centredRight);
 g.setColour(colour);g.drawText(String(val(9+b),1),360,y-12,63,24,Justification::centred);}
 g.setColour(Colour(0xffede2da));g.setFont(Hardware::type(12,.09f,true));for(int i=0;i<3;i++)g.drawText(StringArray{"LOW SPLIT","HIGH SPLIT","DETECTOR"}[i],36+134*i,161,120,19,Justification::centredLeft);
 g.setColour(Colour(0x32ffffff));g.drawVerticalLine(447,18,206);g.drawHorizontalLine(39,466,974);
 g.setColour(Colour(0xfff3ece1));g.setFont(Hardware::type(12,.07f,true));for(int j=0;j<6;j++)g.drawText(StringArray{"Threshold","Ratio","Attack","Release","Band gain","Mix"}[j].toUpperCase(),454+88*j,46,84,23,Justification::centred);
 g.setColour(Colour(0xfff1e9df));g.setFont(Hardware::type(12,.05f,true));g.drawText("MAKEUP",666,8,62,26,Justification::centred);
 }
};

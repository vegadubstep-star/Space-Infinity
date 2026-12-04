#pragma once
struct OutputRail:Component,Timer{
 Rack& rack;Slot& slot;ResetButton bypass{"Bypass"};ResetSlider gain;
 std::unique_ptr<Bound<Tree::SliderAttachment>> link;
 std::unique_ptr<ParameterAttachment> power;
 static String keyFor(int t,bool level){
 if(t==0)return level?"fLevel":"fOff";
 if(t==1)return level?"level":"bypass";
 if(t==2)return level?"trim":"cvOff";
 if(t==8&&level)return "post8";
 return fx5::key(t,level?1:0);}
 OutputRail(Rack& r,int id,int t):rack(r),slot(*r.slots[id]){
 auto key=[&](bool level){return prefix(id)+keyFor(t,level);};
 addAndMakeVisible(bypass);addAndMakeVisible(gain);
 gain.getProperties().set("rail",true);gain.setSliderStyle(Slider::LinearVertical);gain.setTextBoxStyle(Slider::TextBoxBelow,false,78,21);
 gain.setTextValueSuffix("");gain.setTooltip("Module output gain. Double-click for unity.");
 link=std::make_unique<Bound<Tree::SliderAttachment>>(rack.state,key(true),gain);
 gain.setDoubleClickReturnValue(true,0);
 bypass.setTooltip("Bypass this effect. Alt-click to apply to the whole rack.");
 bypass.parameter=rack.state.getParameter(key(false));
 power=std::make_unique<ParameterAttachment>(*rack.state.getParameter(key(false)),[this](float f){bypass.setToggleState(f>.5f,dontSendNotification);bypass.setButtonText(f>.5f?"Off":"Bypass");},nullptr);
 power->sendInitialUpdate();
 bypass.onClick=[this]{switchPower(ModifierKeys::getCurrentModifiersRealtime().isAltDown());};
 startTimerHz(30);}
 void switchPower(bool all){
 float target=bypass.getToggleState()?0.f:1.f;
 if(!all){power->setValueAsCompleteGesture(target);return;}
 rack.snapshot().each([&](int id,int t){auto* p=rack.state.getParameter(prefix(id)+keyFor(t,false));p->beginChangeGesture();p->setValueNotifyingHost(target);p->endChangeGesture();});
 }
 void timerCallback()override{repaint();}
 bool compact=false;
 void setCompact(bool small){
  compact=small;gain.setTextValueSuffix(small?" dB":"");
  gain.setSliderStyle(small?Slider::LinearHorizontal:Slider::LinearVertical);
  gain.setTextBoxStyle(small?Slider::TextBoxRight:Slider::TextBoxBelow,false,78,21);
  resized();
 }
 void resized()override{if(compact){bypass.setBounds(266,4,82,26);gain.setBounds(102,3,156,28);return;}bypass.setBounds(7,6,82,26);gain.setBounds(41,52,53,getHeight()-56);}
 void mouseDown(const MouseEvent& e)override{if(e.x<(compact?100:42)){slot.clipped[0]=slot.clipped[1]=false;repaint();}}
 void paint(Graphics& g)override{
 if(compact){
  for(int c=0;c<2;c++)Hardware::outputMeter(g,5,10+c*9,88,5,Decibels::gainToDecibels(slot.peaks[c].load(),-60.f),false,slot.clipped[c].load());
  return;
 }
 Hardware::panel(g,0,0,96,getHeight(),0xff202328,0xff0c0e10);
 g.setFont(Hardware::type(11,.06f,true));g.setColour(Colour(0xffe8dfd2));g.drawText("GAIN dB",40,34,55,18,Justification::centred);
 int h=getHeight()-79;
 g.setColour(Colour(0xff090e14));g.fillRoundedRectangle(5,39,38,getHeight()-43,4);
 g.setColour(Colour(0x364e647b));g.drawRoundedRectangle(5,39,38,getHeight()-43,4,.8f);
 g.setFont(Hardware::type(10,.01f));
 for(int d:{0,6,12,24,36,48,60}){
 float y=52+h*d/60.f;g.setColour(Colour(0xff70808b));g.drawLine(26,y,29,y,.75f);
 if(h<105&&d==6)continue;
 g.setColour(Colour(0xffb7c3cc));g.drawText(String(d),29,roundToInt(y)-6,13,12,Justification::centred);
 }
 g.setFont(Hardware::type(10,.03f,true));
 for(int c=0;c<2;c++){int x=10+c*9;float d=Decibels::gainToDecibels(slot.peaks[c].load(),-60.f);
 g.setColour(Colour(0xffede1d1));g.drawText(c?"R":"L",x-2,getHeight()-24,10,18,Justification::centred);
 Hardware::outputMeter(g,x,52,5.5f,h,d,true,slot.clipped[c].load());
 }}
};

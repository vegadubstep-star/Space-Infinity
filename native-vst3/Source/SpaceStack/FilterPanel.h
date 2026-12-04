#pragma once
#include "Filter.h"
namespace sweep {
static const char* ids[]={"fHz","fRes","fDrive","fMove","fRate","fMix","fLevel"};
static const char* captions[]={"Cutoff","Res","Drive","Motion","Rate","Mix","Level"};
static const char* choices[]={"fType","fStyle","fSlope","fSource","fSync"};
static const StringArray lists[]={{"Low pass","High pass","Band pass","Notch"},{"Clean","Warm","Acid"},{"12 dB","24 dB"},{"LFO","Envelope"},{"Free","4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16"}};
inline void parameters(State::ParameterLayout& l,String pre){
 auto add=[&](int i,float a,float b,float d,float mid,const char* unit){
 NormalisableRange<float> range(a,b,i==4?.001f:.01f);if(mid>0)range.setSkewForCentre(mid);
 if(i==0)range=NormalisableRange<float>(20,20000,[](float,float,float t){return 20.f*std::pow(1000.f,t);},[](float,float,float x){return std::log(x/20.f)/std::log(1000.f);});
 l.add(std::make_unique<AudioParameterFloat>(ParameterID{pre+ids[i],1},pre+"Filter "+String(captions[i]),range,d,AudioParameterFloatAttributes().withLabel(unit)));};
 add(0,20,20000,1200,0,"Hz");add(1,0,100,18,0,"%");add(2,0,24,0,0,"dB");add(3,-100,100,0,0,"%");add(4,.02,16,.5,1,"Hz");add(5,0,100,100,0,"%");add(6,-36,12,0,0,"dB");
 for(int i=0;i<5;i++)l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+choices[i],1},pre+"Filter "+StringArray{"Shape","Character","Slope","Motion source","Sync"}[i],lists[i],i==2?1:0));
 l.add(std::make_unique<AudioParameterBool>(ParameterID{pre+"fOff",1},pre+"Filter bypass",false));
}
struct Module{
 State& st;Filter dsp;std::atomic<float> live{1200},sampleRate{48000};
 float v(const char* id){return st.getRawParameterValue(id)->load();}
 void process(AudioBuffer<float>& b,double bpm,double bar){
 int sync=int(v("fSync"));double hz=sync?bpm/60./(sync<=3?bar*(1<<(3-sync)):2./(1<<(sync-4))):v("fRate");
 dsp.process(b.getWritePointer(0),b.getWritePointer(1),b.getNumSamples(),{int(v("fType")),int(v("fStyle")),int(v("fSlope")),int(v("fSource")),v("fHz"),v("fRes")*.01,v("fDrive"),v("fMove")*.01,hz,v("fMix")*.01,v("fLevel"),v("fOff")>.5});
 live.store(float(dsp.actual));
 }
};
struct Face:Component,Timer{
 Module& m;ResetSlider knobs[7];ResetChoice menus[5];ResetButton off{"BYPASS"};
 std::unique_ptr<State::SliderAttachment> a[7];std::unique_ptr<State::ComboBoxAttachment> b[5];std::unique_ptr<State::ButtonAttachment> c;
 bool dragging=false;
 explicit Face(Module& unit):m(unit){
 for(int i=0;i<7;i++){auto& k=knobs[i];addAndMakeVisible(k);k.setBounds(426+78*i,25,76,91);
 k.setSliderStyle(i==6?Slider::LinearVertical:Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(Slider::TextBoxBelow,false,75,20);
 k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);a[i]=std::make_unique<State::SliderAttachment>(m.st,ids[i],k);k.setNumDecimalPlacesToDisplay(i==4?3:1);}
 for(int i=0;i<5;i++){auto& k=menus[i];addAndMakeVisible(k);k.addItemList(lists[i],1);
 if(i<3)k.setBounds(32,34+i*32,119,27);else k.setBounds(426+78*i,121,78,23);
 b[i]=std::make_unique<State::ComboBoxAttachment>(m.st,choices[i],k);}
 addAndMakeVisible(off);off.setBounds(897,121,75,23);off.setClickingTogglesState(true);off.setColour(TextButton::buttonOnColourId,Colours::darkred);c=std::make_unique<State::ButtonAttachment>(m.st,"fOff",off);
 startTimerHz(30);
 }
 void timerCallback()override{bool lfo=m.v("fSource")<.5;menus[4].setEnabled(lfo);knobs[4].setEnabled(lfo&&m.v("fSync")<.5);repaint();}
 void mouseDown(const MouseEvent& e)override{if(!Rectangle<int>(164,10,254,105).contains(e.getPosition()))return;if(e.mods.isPopupMenu()){resetMenu(*this,{m.st.getParameter(ids[0]),m.st.getParameter(ids[1])},"Reset cutoff and resonance");return;}dragging=true;for(int i=0;i<2;i++)m.st.getParameter(ids[i])->beginChangeGesture();mouseDrag(e);}
 void mouseDrag(const MouseEvent& e)override{if(!dragging)return;m.st.getParameter(ids[0])->setValueNotifyingHost(jlimit(0.f,1.f,(e.x-171)/240.f));m.st.getParameter(ids[1])->setValueNotifyingHost(jlimit(0.f,1.f,(105-e.y)/88.f));}
 void mouseUp(const MouseEvent&)override{if(dragging)for(int i=0;i<2;i++)m.st.getParameter(ids[i])->endChangeGesture();dragging=false;}
 void paint(Graphics& g)override{
 Hardware::panel(g,0,0,1000,152,0xff292c30,0xff181a1d);Colour gold(0xff84ceff);
 g.setColour(gold);g.setFont(Hardware::type(13,.14f,true));g.drawText("FILTER",33,4,117,24,Justification::centredLeft);
 g.setFont(Hardware::type(12,.05f,true));g.setColour(Colour(0xffeee5d8));for(int i=0;i<6;i++)g.drawText(String(captions[i]).toUpperCase(),426+78*i,5,76,18,Justification::centred);
 Hardware::glass(g,164,10,254,105);
 g.setColour(Colour(0xff373635));for(int x=171;x<=411;x+=40)g.drawVerticalLine(x,17,105);g.drawHorizontalLine(45,171,411);
 double hz=m.live.load(),res=m.v("fRes")*.01,sr=m.sampleRate.load();int shape=int(m.v("fType"));bool steep=m.v("fSlope")>.5;
 Path path;for(int i=0;i<=240;i++){double f=20*std::pow(1000.,i/240.);double mag=magnitude(shape,steep,f,hz,res,sr);
 float y=float(std::clamp(45.-20*std::log10(std::max(1e-8,mag)),17.,105.));if(i)path.lineTo(float(171+i),y);else path.startNewSubPath(171,y);}
 Path area(path);area.lineTo(411,105);area.lineTo(171,105);area.closeSubPath();g.setGradientFill(ColourGradient(Colour(0x9988dfff),0,17,Colour(0x18624ecb),0,105,false));g.fillPath(area);g.setColour(gold);g.strokePath(path,PathStrokeType(1.8f));
 float x=171+80*std::log10(m.v("fHz")/20),y=float(105-88*res);g.setColour(gold.withAlpha(.4f));g.drawVerticalLine(roundToInt(x),17,105);g.setColour(gold);g.fillEllipse(x-5,y-5,10,10);g.setColour(Colours::white);g.drawEllipse(x-8,y-8,16,16,1);
 g.setFont(Hardware::type(12.f,.02f));g.drawText("Drag cutoff / resonance     "+String(roundToInt(hz))+" Hz",164,119,254,22,Justification::centred);
 }
};
}

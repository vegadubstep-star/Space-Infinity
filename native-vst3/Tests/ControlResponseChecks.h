#pragma once
#include "../Source/PluginEditor.h"
#include "HostParameterInventory.h"
#include <stdexcept>
#include <iostream>
namespace controlchecks {
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline juce::Component* named(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* found=named(*child,name))return found;return nullptr;}
inline juce::MouseEvent event(juce::Component& c,juce::Point<float> at,juce::Point<float> start,bool fine=false){const auto now=juce::Time::getCurrentTime();return {juce::Desktop::getInstance().getMainMouseSource(),at,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier|(fine?juce::ModifierKeys::shiftModifier:0)),1,0,0,0,0,&c,&c,now,start,now,1,at!=start};}
inline void run(){
 auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);
 const int expected=hostinventory::verify(*p);int audited=0;for(auto* parameter:p->getParameters())if(auto* a=dynamic_cast<juce::RangedAudioParameter*>(parameter)){
  const double lo=a->convertFrom0to1(0),hi=a->convertFrom0to1(1);const auto response=controlresponse::profile(a->paramID,a->getName(120),lo,hi,a->isDiscrete());double previous=lo;
  for(int n=0;n<=64;++n){const double pos=n/64.0,value=controlresponse::fromPosition(response,pos,lo,hi);
   require(std::isfinite(value)&&value>=lo-1.e-7&&value<=hi+1.e-7&&value>=previous-1.e-7,"parameter response is non-monotonic or out of range");previous=value;
   if(!a->isDiscrete())require(std::abs(controlresponse::toPosition(response,value,lo,hi)-pos)<.00001,"parameter response inverse is inconsistent");}
  ++audited;
 }
 require(audited==expected,"parameter response inventory changed");
 const auto drag=[&](float scale,bool fine,bool diagonal){
  juce::Component outer,parent;outer.setBounds(0,0,1800,1800);outer.addAndMakeVisible(parent);parent.setBounds(30,30,700,700);parent.setTransform(juce::AffineTransform::scale(scale));
  ModSlider knob;parent.addAndMakeVisible(knob);knob.setBounds(50,50,100,100);knob.initialiseModulation(*p,"cutoff");knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
  juce::AudioProcessorValueTreeState::SliderAttachment binding(p->state,"cutoff",knob);knob.setValue(1000,juce::sendNotificationSync);
  const auto at=knob.getLocalBounds().getCentre().toFloat(),screen=knob.localPointToGlobal(at);const auto end=knob.getLocalPoint(nullptr,screen+juce::Point<float>(diagonal?35.f:0.f,diagonal?0.f:-35.f));
  const double before=knob.valueToProportionOfLength(knob.getValue());knob.mouseDown(event(knob,at,at,fine));require(std::abs(knob.getValue()-1000)<.001,"knob jumps on initial click");
  knob.mouseDrag(event(knob,end,at,fine));const double change=knob.valueToProportionOfLength(knob.getValue())-before;knob.mouseUp(event(knob,end,at,fine));return change;
 };
 for(float scale:{1.f,1.25f,1.5f,1.75f,2.f}){const auto normal=drag(scale,false,false),fine=drag(scale,true,false),horizontal=drag(scale,false,true);
  std::cout<<"Scale "<<scale<<" normal "<<normal<<" fine "<<fine<<" horizontal "<<horizontal<<std::endl;
  require(std::abs(normal-35./450)<.0001&&std::abs(fine-3.5/450)<.0001,"drag response depends on display scale or fine mode is not 10x");require(std::abs(horizontal)<.0001,"horizontal jitter changes a vertical knob");}
 // Fine mode can be changed mid-turn without a jump; wheel travel is fine-grained too.
 PrecisionSlider precise;precise.setRange(80,16000);precise.setControlProfile("cutoff","Filter Cutoff");precise.setSliderStyle(juce::Slider::RotaryVerticalDrag);precise.setBounds(0,0,100,100);precise.setValue(1000);
 const auto start=juce::Point<float>{50,50};const double initial=precise.valueToProportionOfLength(precise.getValue());
 precise.mouseDown(event(precise,start,start));precise.mouseDrag(event(precise,{50,15},start));precise.mouseDrag(event(precise,{50,-20},start,true));precise.mouseUp(event(precise,{50,-20},start,true));
 require(std::abs(precise.valueToProportionOfLength(precise.getValue())-initial-38.5/450)<.00001,"changing Shift during drag causes a jump");
 juce::MouseWheelDetails wheel;wheel.deltaY=.1f;const double beforeWheel=precise.valueToProportionOfLength(precise.getValue());precise.mouseWheelMove(event(precise,start,start),wheel);
 require(std::abs(precise.valueToProportionOfLength(precise.getValue())-beforeWheel-.01*350/450)<.000001,"ordinary wheel increment is too large");const double beforeFineWheel=precise.valueToProportionOfLength(precise.getValue());precise.mouseWheelMove(event(precise,start,start,true),wheel);
 require(std::abs(precise.valueToProportionOfLength(precise.getValue())-beforeFineWheel-.001*350/450)<.000001,"fine wheel increment is not 10x smaller");
 PrecisionSlider pan;pan.setRange(-1,1);pan.setControlProfile("osc1Pan","Oscillator pan");pan.setValue(-.02);pan.mouseWheelMove(event(pan,start,start),wheel);require(std::abs(pan.getValue())<.000001,"pan does not snap to centre");
 ModSlider inlineValue;inlineValue.initialiseModulation(*p,"drive");inlineValue.setBounds(0,0,180,48);inlineValue.setSliderStyle(juce::Slider::RotaryVerticalDrag);inlineValue.setTextBoxStyle(juce::Slider::TextBoxRight,false,48,13);juce::AudioProcessorValueTreeState::SliderAttachment inlineBinding(p->state,"drive",inlineValue);
 require(p->dropModulation("INFINITY:LFO:1","drive"),"inline-value control refuses modulation");const auto depth=p->modulationDepthFor("INFINITY:LFO:1","drive");auto* depthParameter=p->state.getParameter(depth);depthParameter->setValueNotifyingHost(depthParameter->convertTo0to1(.2f));inlineValue.getProperties().set("selectedModSource","INFINITY:LFO:1");
 const auto plot=inlineValue.getLookAndFeel().getSliderLayout(inlineValue).sliderBounds.toFloat();const auto affordance=modulationui::affordance(inlineValue,instrument::knobRadius(inlineValue,plot.getWidth(),plot.getHeight())*1.13f);const auto ring=affordance.track.getCentre().getPointOnCircumference(affordance.radius,0),ringEnd=ring.translated(0,-35);const float baseDrive=p->state.getRawParameterValue("drive")->load();
 inlineValue.mouseDown(event(inlineValue,ring,ring));inlineValue.mouseDrag(event(inlineValue,ringEnd,ring));inlineValue.mouseUp(event(inlineValue,ringEnd,ring));require(std::abs(p->state.getRawParameterValue(depth)->load()-.27f)<.0001&&p->state.getRawParameterValue("drive")->load()==baseDrive,"inline readout moves modulation ring hit target away from drawing");
 const auto put=[&](const char* id,float value){auto* a=p->state.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(value));};
 put("padEnvelopeRange",0);put("ampLong",1);put("attack",.5f);put("release",.8f);
 EnvelopePane pane(*p,true,[](std::unique_ptr<juce::Component>,juce::Component&,juce::Rectangle<int>){});pane.setSize(300,240);
 auto* attack=dynamic_cast<ModSlider*>(named(pane,"Amp ATTACK"));auto* release=dynamic_cast<ModSlider*>(named(pane,"Amp RELEASE"));require(attack&&release,"main envelope controls missing");
 require(std::abs(p->state.getRawParameterValue("attack")->load()-.5f)<.00001&&std::abs(p->state.getRawParameterValue("release")->load()-.8f)<.00001,"opening an envelope rewrites legacy timing");
 require(std::abs(attack->proportionOfLengthToValue(1)*3-3)<.00001&&std::abs(release->getValueFromText("3 s")*3-3)<.00001,"LONG x3 envelope does not reach three seconds");
 require(attack->proportionOfLengthToValue(.25)*3<.025&&attack->proportionOfLengthToValue(0)==0,"LONG x3 attack lost fine low-end travel");
 for(double ms:{5.,10.,25.,50.})require(std::abs(attack->getValueFromText(juce::String(ms)+" ms")*3-ms/1000)<.000001,"precise millisecond entry is wrong");
 attack->setEditedValue(attack->getValueFromText("25 ms"));require(std::abs(attack->getValueFromText("10")*3-.01)<.000001,"unitless time does not follow milliseconds on display");
 require(std::abs(p->state.getRawParameterValue("release")->load()-.8f)<.00001,"editing attack changes the legacy release");
 release->setEditedValue(3);require(std::abs(release->getValue()*3-3)<.00001,"reset/paste edit does not clamp to LONG x3 ceiling");release->setDoubleClickReturnValue(true,.8);release->mouseDoubleClick(event(*release,{20,20},{20,20}));require(std::abs(release->getValue()*3-2.4)<.00001,"double click does not restore valid extended envelope value");
 ModSlider ms;ms.initialiseModulation(*p,"compAttack");ms.setSliderStyle(juce::Slider::RotaryVerticalDrag);juce::AudioProcessorValueTreeState::SliderAttachment msBinding(p->state,"compAttack",ms);
 require(std::abs(ms.getValueFromText("0.025 s")-25)<.0001&&std::abs(ms.getValueFromText("25 ms")-25)<.0001,"millisecond-native FX timing conversion is wrong");
 ModSlider volume;volume.initialiseModulation(*p,"gain");volume.setRange(0,1);require(std::abs(volume.getValueFromText("-6.0206 dB")-.5)<.00001&&std::abs(volume.getValueFromText("50%")-.5)<.00001,"gain dB / old percentage text does not round trip");
 require(volume.getValueFromText("mute")==0,"mute text is not zero");
 PrecisionSlider ratio;ratio.setControlProfile("compRatio","Ratio");ratio.setRange(1,20);ratio.setValue(4);require(ratio.getTextFromValue(4)=="4.00:1"&&ratio.getValueFromText("8:2")==4&&ratio.getValueFromText("8")==8&&ratio.getValueFromText("8:0")==4,"compressor ratio text does not round trip");
 std::cout<<"Control responses: "<<audited<<" monotonic profiles, five scales, vertical/no-jump gestures, 10x fine movement, precise time units, full LONG x3 envelope edits, legacy timing preservation and gain dB conversion passed\n";
}
}


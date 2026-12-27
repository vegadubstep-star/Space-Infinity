#pragma once
#include "../Source/FilterDisplay.h"
#include "ControlResponseChecks.h"
namespace hundredchecks {
inline void run(){
 using controlchecks::require;auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);
 int count=0;for(const auto& rule:controlresponse::refinementPolicies){
  auto* a=p->state.getParameter(rule.id);require(a,"refined control is missing");
  ModSlider knob;knob.initialiseModulation(*p,rule.id);juce::AudioProcessorValueTreeState::SliderAttachment bind(p->state,rule.id,knob);
  const auto profile=knob.responseProfile();require(profile.curve==rule.curve&&profile.milliseconds==rule.milliseconds,"runtime refined profile differs from declared policy");
  for(double position:{0.,.01,.1,.5,.9,1.}){const auto value=knob.proportionOfLengthToValue(position);require(std::isfinite(value)&&std::abs(knob.valueToProportionOfLength(value)-position)<.00001,"refined knob does not round-trip");}
  if(rule.curve==controlresponse::Curve::time){const auto seconds=knob.getValueFromText("10 ms")/(rule.milliseconds?1000:1);require(std::abs(seconds-.01)<.00001,"refined time uses incorrect physical units");}
  ++count;
 }
 require(count==44,"targeted response policy count changed (40 original + 4 additional precision controls)");
 ModSlider density;density.initialiseModulation(*p,"grainDensity");density.setRange(1,100);require(!density.getTextFromValue(20).containsIgnoreCase("Hz"),"grain density mislabeled as audio frequency");
 ModSlider echo;echo.initialiseModulation(*p,"echoTimeL");echo.setRange(.001,4);echo.setValue(.375);require(echo.getTextFromValue(.375)=="375 ms"&&std::abs(echo.getValueFromText("375 ms")-.375)<.00001,"delay seconds are displayed as milliseconds incorrectly");
 echo.getProperties().set("derivedTimeReadout",true);echo.textFromValueFunction=[](double){return juce::String("500 ms");};require(echo.getTextFromValue(.375)=="500 ms","synced delay loses its derived readout");
 const auto put=[&](const char* id,float value){auto* a=p->state.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(value));};
 const auto get=[&](const char* id){return p->state.getRawParameterValue(id)->load();};
 filterui::ResponsePlot graph(*p);graph.setSize(400,64);const juce::Point<float> start{100,30};put("cutoff",1000);put("res",.3f);
 graph.mouseDown(controlchecks::event(graph,start,start));graph.mouseDrag(controlchecks::event(graph,{120,30},start));const float after=get("cutoff");
 graph.mouseDrag(controlchecks::event(graph,{120,30},start,true));require(std::abs(get("cutoff")-after)<.001f,"changing filter Shift position causes a jump");
 graph.mouseDrag(controlchecks::event(graph,{140,30},start,true));require(std::abs(std::log(get("cutoff")/after)/std::log(after/1000.f)-.1)<.001,"filter fine drag is not ten times finer");
 put("cutoff",2000);graph.mouseDrag(controlchecks::event(graph,{140,30},start,true));require(std::abs(get("cutoff")-2000)<.001,"filter drag overwrites external automation without movement");
 graph.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));require(std::abs(get("cutoff")-1000)<.001&&std::abs(get("res")-.3f)<.00001,"filter Escape does not restore starting tone");
 graph.mouseDown(controlchecks::event(graph,start,start));graph.mouseDrag(controlchecks::event(graph,{100,-1000},start));require(std::abs(get("res")-.95f)<.00001,"filter resonance ignores physical maximum");graph.setEnabled(false);const auto before=get("cutoff");graph.mouseDrag(controlchecks::event(graph,{300,30},start));graph.mouseDoubleClick(controlchecks::event(graph,start,start));require(!graph.keyPressed(juce::KeyPress(juce::KeyPress::rightKey))&&get("cutoff")==before,"disabled filter editor still changes tone");graph.mouseUp(controlchecks::event(graph,start,start));
 std::cout<<"Hundred refinement pass: 44 runtime profiles, physical timing, grain units, derived sync readouts, incremental filter precision, host rebasing, cancellation and disabled control guards passed\n";
}
}


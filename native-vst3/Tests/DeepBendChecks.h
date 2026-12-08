#pragma once
#include "../Source/PluginEditor.h"
#include <stdexcept>
namespace deepbendchecks {
inline void need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
inline juce::MouseEvent event(juce::Component& c,juce::Point<float> at,juce::Point<float> start){const auto now=juce::Time::getCurrentTime();return {juce::Desktop::getInstance().getMainMouseSource(),at,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,&c,&c,now,start,now,1,at!=start};}
inline void run(){
 auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);lfopluck::shape(*p,0,.002f,.18f);const auto original=p->lfoCurve(0);
 CurveEditor graph(*p,false);graph.setSize(620,230);const auto bounds=graph.plotBounds();const juce::Point<float> start{bounds.getCentreX(),bounds.getCentreY()},end=start+juce::Point<float>(0,bounds.getHeight()*1.4f);
 graph.mouseDown(event(graph,start,start));graph.mouseDrag(event(graph,end,start));graph.mouseUp(event(graph,end,start));const auto deep=p->lfoCurve(0);
 need(deep.bend[1]<-2,"curve drag still stops at the old bend limit");need(deep.value(.1f)<original.value(.1f)*.3f,"extended curve cannot make a sharp pluck drop");
 for(int i=0;i<=1000;++i){const float x=i/1000.f,y=deep.value(x);need(std::isfinite(y)&&y>=0&&y<=1,"deep bend is nonfinite or outside envelope bounds");need(std::abs(y-p->lfoCurveValue(0,x))<1e-6,"display and audio curve disagree");}
 juce::MemoryBlock saved;p->getStateInformation(saved);auto recall=std::make_unique<SpaceInfinityProcessor>();recall->setStateInformation(saved.getData(),int(saved.getSize()));for(int i=0;i<=100;++i)need(recall->lfoCurveValue(0,i/100.f)==deep.value(i/100.f),"deep curve changes on recall");
 graph.keyPressed(juce::KeyPress('Z',juce::ModifierKeys::commandModifier,0));for(int i=0;i<=100;++i)need(std::abs(p->lfoCurveValue(0,i/100.f)-original.value(i/100.f))<1e-6,"deep curve undo changes the old shape");
 p->setStateInformation(saved.getData(),int(saved.getSize()));lfopluck::shape(*p,0,.004f,.32f,true);need(std::abs(p->lfoCurve(0).bend[1]-deep.bend[1])<1e-6,"changing pluck timing resets the deeper drop");
 lfopluck::shape(*p,0,.003f,.25f);need(p->state.getRawParameterValue("lfoBendRange0")->load()==1,"simple pluck shape inherits an old extended range");
 std::cout<<"LFO: deeper drag bends, bounded curve, audio/display agreement, save/recall, undo and fresh pluck reset passed\n";
}
}

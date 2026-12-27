#pragma once
#include "../Source/PluginEditor.h"
#include "../Source/AnalogueLabMacros.h"
#include "../Source/NoiseTransients.h"
#include <stdexcept>
#include <iostream>
namespace expressionchecks {
inline void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline void put(SpaceInfinityProcessor& p,const char* id,float value){auto* a=p.state.getParameter(id);need(a,"expression parameter missing");a->setValueNotifyingHost(a->convertTo0to1(value));}
inline std::array<double,2> velocity(float velocity,float volumeAmount,float filterAmount,bool legacy=false){
 auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);
 for(auto id:{"osc2Enabled","subEnabled","compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","analogueUpgrade","soundLife","noiseLevel","filterEnvAmount","filterInputDrive","drive","levelMatch"})put(*p,id,0);
 put(*p,"wave",0);put(*p,"osc1Unison",1);put(*p,"engineMode",1);put(*p,"analogueCharacter",0);put(*p,"routeA",1);put(*p,"osc1PhaseReset",1);put(*p,"osc1Rand",0);put(*p,"cutoff",16000);put(*p,"res",0);put(*p,"attack",.001f);put(*p,"ampSustain",1);put(*p,"ampVelocity",volumeAmount);put(*p,"filterVelocity",filterAmount);put(*p,"gain",.15f);
 if(legacy){juce::MemoryBlock data;p->getStateInformation(data);auto xml=juce::AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));xml->removeAttribute("expressionRevision");juce::AudioProcessor::copyXmlToBinary(*xml,data);p->setStateInformation(data.getData(),int(data.getSize()));}
 p->prepareToPlay(48000,128);double energy=0;int count=0;juce::AudioBuffer<float> audio(2,128);
 for(int block=0;block<100;++block){juce::MidiBuffer midi;if(!block)midi.addEvent(juce::MidiMessage::noteOn(1,60,velocity),0);p->processBlock(audio,midi);if(block>25)for(int n=0;n<128;++n){const double x=audio.getSample(0,n);need(std::isfinite(x),"velocity audio nonfinite");energy+=x*x;++count;}}
 return {std::sqrt(energy/count),p->filterDisplayCutoff()};
}
inline void run(){
 const auto soft=velocity(.25f,0,4),hard=velocity(1,0,4),flat=velocity(.25f,0,0),old=velocity(.25f,0,4,true);
 need(soft[1]<2500&&hard[1]>15000,"filter velocity has no useful response at an open cutoff");need(flat[1]>15000,"zero filter velocity changes the cutoff");need(old[1]>7000&&old[1]<9000,"old velocity law changed for a recalled project");
 const auto quiet=velocity(.25f,1,0),loud=velocity(1,1,0);need(quiet[0]/loud[0]>.23&&quiet[0]/loud[0]<.27,"volume velocity does not follow MIDI strength");
 const auto newColour=analogueLab::expand({},.35f,.35f,.35f,true),oldColour=analogueLab::expand({},.35f,.35f,.35f);for(int i=0;i<10;++i)need(newColour[size_t(i)]>oldColour[size_t(i)]&&newColour[size_t(i)]<=1,"analogue controls not stronger or outside safe range");const auto zero=analogueLab::expand({},0,0,0,true);for(float x:zero)need(x==0,"zero analogue controls change the sound");
 const auto profile=controlresponse::profile("osc1Detune",{},0,1);
 // Finer low-end physical travel intentionally uses a 2.2 power at 580px.
 // Keep the high-end usefulness check in physical pixels, not the old midpoint law.
 const auto at=[&](double t){return controlresponse::fromPosition(profile,t,0,1);};
 need(at(.25)>.04&&at(.25)<.06&&at(.5)>.20&&at(.5)<.24,"detune low-range precision curve changed");
 need(profile.pixels==580&&at(1)-at(1-1.0/profile.pixels)<.004&&at(1)-at(.9)>.18,"detune high-end per-pixel travel crowded");
 need(at(0)==0&&at(1)==1&&std::abs(controlresponse::toPosition(profile,at(.35),0,1)-.35)<1.e-7,"detune range or inverse changed");
 std::cout<<"Velocity: soft/hard filter "<<soft[1]<<" / "<<hard[1]<<" Hz, legacy "<<old[1]<<" Hz; amp ratio "<<quiet[0]/loud[0]<<"; stronger bounded analogue controls and useful detune travel passed\n";
}
}


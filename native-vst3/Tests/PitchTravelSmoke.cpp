#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>
#include "SemitoneChecks.h"
#include "DeepBendChecks.h"
#if JUCE_MAC
namespace macnativekeyboard {
void prepareApplication();
void showWindow(juce::Component&);
void pump();
void describeHit(juce::Component&, juce::Point<int>);
}
#endif
namespace {
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void set(SpaceInfinityProcessor& p,const char* id,float value){auto* a=p.state.getParameter(id);need(a!=nullptr,"pitch parameter exists");a->setValueNotifyingHost(a->convertTo0to1(value));}
juce::Component* named(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* found=named(*child,name))return found;return nullptr;}
juce::MouseEvent mouse(juce::Component& c){return {juce::Desktop::getInstance().getMainMouseSource(),{5,5},{},1,0,0,0,0,&c,&c,juce::Time::getCurrentTime(),{5,5},juce::Time::getCurrentTime(),1,false};}
double pitch(float up,float down,float host,int midi=-1,bool changeHeld=false){auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","osc2Enabled"})set(*p,id,0);set(*p,"routeA",0);set(*p,"wave",2);set(*p,"mix",0);set(*p,"noiseLevel",0);set(*p,"subLevel",0);set(*p,"engineMode",1);set(*p,"analogueCharacter",0);set(*p,"osc1PhaseReset",1);set(*p,"ampSustain",1);set(*p,"attack",0);set(*p,"gain",.1f);set(*p,"pitchUpLimit",up);set(*p,"pitchDownLimit",down);set(*p,"pitchBend",host);p->prepareToPlay(48000,128);juce::AudioBuffer<float> b(2,128);float previous=0;int crossings=0,first=-1,last=-1;for(int block=0;block<160;++block){juce::MidiBuffer m;if(block==0){m.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);if(midi>=0)m.addEvent(juce::MidiMessage::pitchWheel(1,midi),0);}if(changeHeld&&block==50)set(*p,"pitchUpLimit",24);p->processBlock(b,m);for(int i=0;i<128;++i){const float v=b.getSample(0,i);if(block>90&&v>=0&&previous<0){if(first<0)first=block*128+i;last=block*128+i;++crossings;}previous=v;}}need(crossings>4,"audible pitched output");return 48000.0*(crossings-1)/(last-first);}
}
int runPitchTravelSmoke(){try{
 semitonecheck::run();
 deepbendchecks::run();
 auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());editor->setVisible(true);auto* wheel=dynamic_cast<SpringPitchWheel*>(named(*editor,"Pitch Wheel"));auto* up=dynamic_cast<juce::Slider*>(named(*editor,"Pitch up limit"));auto* down=dynamic_cast<juce::Slider*>(named(*editor,"Pitch down limit"));auto* keys=dynamic_cast<juce::MidiKeyboardComponent*>(named(*editor,"Playable piano keyboard"));auto* sub=named(*editor,"Sub oscillator");need(wheel&&up&&down&&keys&&sub,"main pitch travel controls exist");need(editor->getWidth()>=640&&editor->getWidth()<=1280&&editor->getHeight()>=434&&editor->getHeight()<=868,"default editor uses supported adaptive dimensions");if(auto* display=juce::Desktop::getInstance().getDisplays().getDisplayForRect(editor->getScreenBounds()))need(editor->getWidth()<=juce::jmax(640,display->userArea.getWidth())&&editor->getHeight()<=juce::jmax(434,display->userArea.getHeight()),"default editor exceeds the available logical desktop");auto* lfo=named(*editor,"LFO 1 curve");need(lfo&&lfo->getWidth()>lfo->getHeight()*1.4,"main LFO graph stays landscape at the default size");up->setValue(12,juce::sendNotificationSync);down->setValue(24,juce::sendNotificationSync);need(wheel->getMinimum()==-24&&wheel->getMaximum()==12&&std::abs(wheel->valueToProportionOfLength(0)-.5)<1e-8,"asymmetric limits keep zero centred");need(wheel->proportionOfLengthToValue(0)==-24&&wheel->proportionOfLengthToValue(1)==12,"wheel reaches chosen stops exactly");wheel->setValue(12,juce::sendNotificationSync);wheel->mouseUp(mouse(*wheel));need(wheel->getValue()==0&&p->state.getRawParameterValue("pitchBend")->load()==0&&up->getValue()==12&&down->getValue()==24,"spring returns to zero while limits remain saved");
 for(auto size:{juce::Point<int>(800,760),{1000,790},{1180,820},{1280,760},{1500,950}}){editor->setSize(size.x,size.y);auto* visibleSub=sub->isVisible()?sub:named(*editor,"Sub controls");need(visibleSub&&visibleSub->isVisible(),"sub panel or compact control button visible");const auto bounds=[&](juce::Component* c){return editor->getLocalArea(c,c->getLocalBounds());};need(bounds(wheel).getY()>=bounds(keys).getY()&&bounds(wheel).getRight()<bounds(keys).getX(),"pitch wheel stays at bottom left");for(auto* c:std::array<juce::Component*,5>{wheel,up,down,keys,visibleSub})need(editor->getLocalBounds().contains(bounds(c)),"pitch, keyboard and sub fit every window size");auto* hit=editor->getComponentAt(bounds(visibleSub).getCentre());need(hit==visibleSub||visibleSub->isParentOf(hit),"sub controls remain visible in the filter section");need(!bounds(keys).intersects(bounds(wheel))&&!bounds(keys).intersects(bounds(visibleSub)),"keyboard clears pitch wheel and sub");}
 up->setValue(0,juce::sendNotificationSync);down->setValue(0,juce::sendNotificationSync);need(!wheel->isEnabled(),"both zero limits disable pitch travel");up->setValue(7,juce::sendNotificationSync);need(wheel->isEnabled()&&wheel->getMaximum()==7&&wheel->getMinimum()==0&&wheel->valueToProportionOfLength(0)==.5,"single-sided travel keeps centre");juce::MemoryBlock state;p->getStateInformation(state);auto recall=std::make_unique<SpaceInfinityProcessor>();recall->setStateInformation(state.getData(),int(state.getSize()));need(recall->state.getRawParameterValue("pitchUpLimit")->load()==7&&recall->state.getRawParameterValue("pitchDownLimit")->load()==0,"independent endpoints recall");

 const auto page=[&](const juce::String& name){for(auto* c:editor->getChildren())if(auto* b=dynamic_cast<juce::TextButton*>(c))if(b->getButtonText()==name){b->onClick();return;}throw std::runtime_error("page tab missing");};page("FX");need(!keys->isVisible()&&!sub->isVisible(),"keyboard and sub hide on FX");set(*p,"source",1);page("MAIN");auto* subLevel=named(*editor,"Sub level");auto* weight=named(*editor,"Low Weight");need(keys->isVisible()&&sub->isVisible()&&subLevel&&!subLevel->isEnabled()&&weight&&weight->isEnabled(),"sample-only disables sub oscillator but retains independent Low Weight");set(*p,"sampleOscEnabled",1);page("MAIN");need(sub->isVisible()&&subLevel->isEnabled()&&weight->isEnabled(),"sampler oscillator layer enables the relocated sub group");set(*p,"source",0);page("MAIN");need(keys->isVisible()&&sub->isVisible(),"synth page restores keyboard and sub");
 p->loadPreset(0);for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled"})set(*p,id,0);set(*p,"release",.01f);p->prepareToPlay(48000,128);
 // Exercise the real native peer with the entire window inside the usable
 // desktop. The former 1000x760 peer was constrained by the macOS window
 // server to 1000x678, then repositioned with the test key near its bottom.
 // JUCE's hit test includes native top-window/NSView containment, not just
 // the component's geometry. Give the fixture a fully visible top window.
 const auto* display=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
 need(display!=nullptr,"native keyboard fixture has a display");
 const auto userArea=display->userArea;
 const auto safeArea=userArea.reduced(28);
 const float scale=juce::jmin(960.f/1280.f,float(safeArea.getWidth())/1280.f,float(safeArea.getHeight())/868.f);
 const int width=juce::roundToInt(1280.f*scale),height=juce::roundToInt(868.f*scale);
 need(width>=640&&height>=434,"native keyboard fixture has supported usable desktop");
 const auto placement=safeArea.withSizeKeepingCentre(width,height);
#if JUCE_MAC
 macnativekeyboard::prepareApplication();
#endif
 editor->setVisible(false);editor->setBounds(placement);
 editor->addToDesktop(0);editor->setBounds(placement);editor->setAlwaysOnTop(true);editor->setVisible(true);editor->toFront(true);
#if JUCE_MAC
 macnativekeyboard::showWindow(*editor);
#endif
 // Native window ordering can be asynchronous. Wait for the actual hit
 // test, not a fixed sleep, with a strict bounded failure on timeout.
 const auto key=keys->getRectangleForKey(60);const juce::Point<float> keyPosition{key.getCentreX(),float(keys->getHeight()-8)};
 const auto keyEvent=[&](bool pressed){return juce::MouseEvent{juce::Desktop::getInstance().getMainMouseSource(),keyPosition,pressed?juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier):juce::ModifierKeys(),1,0,0,0,0,keys,keys,juce::Time::getCurrentTime(),keyPosition,juce::Time::getCurrentTime(),1,false};};
 const auto until=juce::Time::getMillisecondCounterHiRes()+1000.0;
 while(keys->getNoteAndVelocityAtPosition(keyPosition).note!=60&&juce::Time::getMillisecondCounterHiRes()<until){
#if JUCE_MAC
     macnativekeyboard::pump();
#else
     juce::Thread::sleep(10);
#endif
     juce::Timer::callPendingTimersSynchronously();
 }
#if JUCE_MAC
 macnativekeyboard::describeHit(*editor,editor->getLocalPoint(keys,keyPosition).roundToInt());
#endif
 const auto screenKey=keys->localPointToGlobal(keyPosition.toInt());
 auto* hit=editor->getComponentAt(editor->getLocalPoint(keys,keyPosition));
 std::cout<<"Keyboard native window "<<editor->getScreenBounds().toString()<<" usable "<<safeArea.toString()<<" key rect "<<key.toString()<<" key "<<keyPosition.toString()<<" screen "<<screenKey.toString()<<" contains "<<keys->contains(keyPosition)<<" reallyContains "<<keys->reallyContains(keyPosition,false)<<" component "<<(hit?hit->getName():juce::String("none"))<<" note "<<keys->getNoteAndVelocityAtPosition(keyPosition).note<<std::endl;
 need(userArea.contains(editor->getScreenBounds())&&userArea.contains(screenKey),"native keyboard window and tested point fit usable desktop");
 need(hit==keys||keys->isParentOf(hit),"displayed note is not obscured by another editor child");
 need(keys->getNoteAndVelocityAtPosition(keyPosition).note==60,"native keyboard hit test selects the displayed key");static_cast<juce::Component*>(keys)->mouseDown(keyEvent(true));need(p->keyboardState.isNoteOn(1,60),"clicking the on-screen keyboard triggers its note");juce::AudioBuffer<float> keyboardAudio(2,128);float peak=0;for(int block=0;block<50;++block){juce::MidiBuffer midi;p->processBlock(keyboardAudio,midi);peak=juce::jmax(peak,keyboardAudio.getMagnitude(0,0,128));}need(peak>.0001f,"GUI keyboard notes reach native DSP without host MIDI");static_cast<juce::Component*>(keys)->mouseUp(keyEvent(false));need(!p->keyboardState.isNoteOn(1,60),"keyboard mouse release clears its note");for(int block=0;block<180;++block){juce::MidiBuffer midi;p->processBlock(keyboardAudio,midi);}need(keyboardAudio.getMagnitude(0,0,128)<1e-5f,"keyboard release leaves no stuck note");editor->removeFromDesktop();
 need(std::abs(pitch(12,24,24)-880)<3,"host pitch clips at selected up stop");need(std::abs(pitch(24,7,-24)-440*std::exp2(-7.0/12))<2,"host pitch clips at selected down stop");need(std::abs(pitch(7,24,0,16383)-440*std::exp2(7.0/12))<3,"MIDI up follows its own limit");need(std::abs(pitch(24,24,0,0)-110)<1,"MIDI down reaches minus24");need(std::abs(pitch(0,0,24,16383)-440)<2,"zero limits suppress host and MIDI bend");need(std::abs(pitch(12,24,0,12288,true)-880)<3,"changing limits rescales a held MIDI wheel without a new MIDI event");
 std::cout<<"Pitch travel: bottom-left placement, independent stops, centred spring return, recall, host/MIDI bounds, held-wheel rescaling and playable keyboard passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Pitch travel: "<<e.what()<<'\n';return 184;}}

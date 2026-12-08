#include "../Source/PluginEditor.h"
#include "../Source/StudioRack.h"
#include "../Source/MainWorkbench.h"
#include "../Source/PresetPanel.h"
#include "../Source/FilterDisplay.h"
#include <iostream>
#include <stdexcept>
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void set(SpaceInfinityProcessor& p,const char* id,float v){auto* a=p.state.getParameter(id);require(a,"parameter missing");a->setValueNotifyingHost(a->convertTo0to1(v));}
void clean(SpaceInfinityProcessor& p){p.loadPreset(0);for(const auto* id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","analogueUpgrade","osc2Enabled","drive","filterInputDrive","soundLife","noiseLevel","subLevel","analogueCharacter","motionDepth","lfodepth","ampVelocity","filterEnvAmount"})set(p,id,0);set(p,"engineMode",1);set(p,"osc1PhaseReset",1);set(p,"osc1Rand",0);set(p,"wave",2);set(p,"cutoff",16000);set(p,"res",0);set(p,"mix",0);set(p,"attack",0);set(p,"ampSustain",1);set(p,"gain",.6f);set(p,"presetTrim",0);set(p,"presetReferenceGain",0);}
std::vector<float> render(SpaceInfinityProcessor& p,int rate=48000){p.prepareToPlay(rate,128);juce::AudioBuffer<float> audio(2,128);std::vector<float> result;for(int i=0;i<200;++i){juce::MidiBuffer midi;if(i==0)midi.addEvent(juce::MidiMessage::noteOn(1,57,1.f),0);p.processBlock(audio,midi);for(int n=0;n<128;++n){const auto x=audio.getSample(0,n);require(std::isfinite(x),"nonfinite core audio");result.push_back(x);}}return result;}
double rms(const std::vector<float>& a){double e=0;for(size_t i=a.size()/2;i<a.size();++i)e+=double(a[i])*a[i];return std::sqrt(e/(a.size()-a.size()/2));}
juce::Component* find(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* result=find(*child,name))return result;return nullptr;}
}
int runSoundUsabilitySmoke(){try{
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinitySoundUsability",{},false);
 auto p=std::make_unique<SpaceInfinityProcessor>(folder);clean(*p);
 require(instrument::body(12).getTypefacePtr()==instrumentfonts::body(),"control font fell back to system UI font");
 require(instrument::heading(12).getTypefacePtr()==instrumentfonts::heading(),"heading font fell back to system UI font");
 require(instrument::digital(12).getTypefacePtr()==instrumentfonts::mono(),"numeric font fell back to system UI font");
 {SubPanel panel(*p);for(int width:{100,136,180}){panel.setSize(width,82);for(auto* child:panel.getChildren())if(child->isVisible())require(panel.getLocalBounds().contains(child->getBounds()),"compact sub controls escape their panel");}}
 // The compact hardware skin and new editing paths must reach the same host
 // parameters, including callbacks that enable timed envelopes and glide.
 require(presetsearch::matches("Warm_Roller Bass Orbital Audio","bass warm"),"unordered search words fail");
 require(presetsearch::matches("Warm_Roller Bass Orbital Audio","warm -bright"),"negative search excludes unrelated sound");
 require(!presetsearch::matches("Bright Warm Bass","warm -bright"),"negative search fails to exclude sound");
 require(presetsearch::matches("Huge Choir Stab","\"choir stab\""),"quoted search phrase fails");
 require(!presetsearch::matches("Choir huge Stab","\"choir stab\""),"quoted search incorrectly matches scattered words");
 {
  ModSlider k;k.initialiseModulation(*p,"ampHold");k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);juce::AudioProcessorValueTreeState::SliderAttachment binding(p->state,"ampHold",k);
  int begins=0,ends=0;k.onDragStart=[&]{++begins;};k.onDragEnd=[&]{++ends;};
  const double before=k.getValue();require(k.keyPressed(juce::KeyPress(juce::KeyPress::upKey)),"keyboard adjustment unhandled");require(k.getValue()>before,"keyboard adjustment has no effect");require(begins==1&&ends==1,"keyboard gesture unbalanced");
  k.keyPressed(juce::KeyPress(juce::KeyPress::endKey));require(k.getValue()==k.getMaximum(),"End fails to reach maximum");k.keyPressed(juce::KeyPress(juce::KeyPress::homeKey));require(k.getValue()==k.getMinimum(),"Home fails to reach minimum");
  k.keyPressed(juce::KeyPress(juce::KeyPress::deleteKey));auto* parameter=p->state.getParameter("ampHold");require(std::abs(k.getValue()-parameter->convertFrom0to1(parameter->getDefaultValue()))<.0001,"keyboard reset differs from default");
  for(int width:{30,38,45,60,100})for(int height:{24,36,48,80}){const float r=instrument::knobRadius(k,float(width),float(height));require(r*2.35f+4<=std::min(width,height)+.01f,"knob artwork exceeds its reserved cell");}
  require(k.getTooltip().contains("after Attack"),"musical hold help missing");require(k.getTooltip().length()<300&&!k.getTooltip().contains("Range:")&&!k.getTooltip().contains("Enter:"),"help is a technical command list instead of a basic overview");
 }
 {
  CurveEditor a(*p,false),b(*p,false);a.selectLfo(0);b.selectLfo(1);a.shape(1);auto original=p->lfoCurve(0);
  a.keyPressed(juce::KeyPress('C',juce::ModifierKeys::commandModifier,0));a.shape(2);a.keyPressed(juce::KeyPress('Z',juce::ModifierKeys::commandModifier,0));require(p->lfoCurve(0).count==original.count&&std::abs(p->lfoCurve(0).value(.5f)-original.value(.5f))<1e-5,"curve undo failed");
  a.keyPressed(juce::KeyPress('Z',juce::ModifierKeys::commandModifier|juce::ModifierKeys::shiftModifier,0));require(std::abs(p->lfoCurve(0).value(.5f)-.5f)<1e-4,"curve redo failed");
  b.keyPressed(juce::KeyPress('V',juce::ModifierKeys::commandModifier,0));require(p->lfoCurve(1).count==original.count&&std::abs(p->lfoCurve(1).value(.5f)-original.value(.5f))<1e-5,"cross-LFO shape paste failed");
 }
 clean(*p);
 {
  PresetPanel browser(*p,[]{});auto* star=dynamic_cast<juce::Button*>(find(browser,"Toggle selected preset favourite"));require(star&&star->isEnabled(),"current preset cannot be favourited");star->onClick();auto saved=juce::parseXML(folder.getChildFile("browser-preferences.xml"));int favourites=0;if(saved)for(auto* child:saved->getChildIterator())if(child->hasTagName("FAVOURITE"))++favourites;require(saved&&favourites==1,"favourite was not persisted separately from sound");
 }
 {
  PresetPanel browser(*p,[]{});auto* only=dynamic_cast<juce::Button*>(find(browser,"Show favourite presets"));require(only,"favourite filter missing");only->setToggleState(true,juce::dontSendNotification);only->onClick();auto* results=dynamic_cast<juce::ListBox*>(find(browser,"Preset bank"));require(results&&results->getModel()->getNumRows()==1,"restored favourites filter is incorrect");
  auto* query=dynamic_cast<juce::TextEditor*>(find(browser,"Preset search"));require(query,"preset query missing");query->setText("zzzz-no-such-preset",false);query->onTextChange();require(results->getModel()->getNumRows()==0,"no-results search does not clear the list");query->setText({},false);query->onTextChange();require(results->getModel()->getNumRows()==1,"clearing search loses favourite filter");
 }
 {
  filterui::ResponsePlot plot(*p);plot.setBounds(0,0,300,40);set(*p,"cutoff",1000);set(*p,"res",.3f);const auto now=juce::Time::getCurrentTime();auto event=[&](juce::Point<float> pos){return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),pos,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier|juce::ModifierKeys::altModifier),1,0,0,0,0,&plot,&plot,now,{30,20},now,1,false);};plot.mouseDown(event({30,20}));require(std::abs(p->state.getRawParameterValue("cutoff")->load()-1000)<.01f,"filter graph jumps on mouse-down");plot.mouseDrag(event({80,10}));plot.mouseUp(event({80,10}));require(p->state.getRawParameterValue("cutoff")->load()>1000,"relative filter drag has no effect");require(std::abs(p->state.getRawParameterValue("res")->load()-.3f)<.0001f,"cutoff-only filter drag changes resonance");
 }
 clean(*p);
 for(int rate:{44100,48000,96000}){const auto dry=render(*p,rate);set(*p,"reverbEnabled",1);set(*p,"reverb",0);const auto zero=render(*p,rate);require(dry.size()==zero.size(),"comparison lengths");double delta=0;for(size_t n=0;n<dry.size();++n)delta=std::max(delta,double(std::abs(dry[n]-zero[n])));std::cout<<"Unity reverb null "<<rate<<": "<<delta<<'\n';require(delta<1e-6,"zero-wet reverb changes dry signal");set(*p,"reverbEnabled",0);set(*p,"drive",.00001f);const auto tiny=render(*p,rate);require(std::abs(rms(tiny)/rms(dry)-1)<.001,"drive jumps at zero");set(*p,"drive",0);}
 // A saved stage mute must be effective from the first rendered sample.
 for(int stage=0;stage<9;++stage){clean(*p);set(*p,"wave",0);const char* enabled[]{"compEnabled","delayEnabled","convolverEnabled","gateEnabled","chorusEnabled","flangerEnabled","phaserEnabled","reverbEnabled","distEnabled"};set(*p,enabled[stage],1);if(stage==5)set(*p,"flanger",.4f);if(stage==6)set(*p,"phaser",.4f);set(*p,("fxOutput"+juce::String(stage)).toRawUTF8(),-24);const auto muted=render(*p);float peak=0;for(auto x:muted)peak=std::max(peak,std::abs(x));require(peak<1e-7,"saved FX mute leaks a cold-start transient");}
 clean(*p);
 // Saved dynamics/output settings must also be primed inside each DSP object.
 for(int rate:{44100,48000,96000}){
  studio::Compressor compressor;compressor.prepare(rate);studio::Compressor::Settings c;c.mode=1;c.ratio=1;c.output=-18;compressor.configure(c,128,true);
  require(std::abs(compressor.process(.5f,.5f)[0]-.5f*juce::Decibels::decibelsToGain(-18.f))<1e-6,"compressor starts at unity instead of its saved output gain");
  studio::Delay normal,quiet;normal.prepare(rate);quiet.prepare(rate);studio::Delay::Settings d;d.left=d.right=.002f;d.feedback=0;normal.configure(d,true);d.output=-12;quiet.configure(d,true);double energy=0,error=0;
  for(int i=0;i<rate/100;++i){const auto a=normal.process(i==0?1.f:0.f,0);const auto b=quiet.process(i==0?1.f:0.f,0);energy+=a[0]*a[0];error+=std::abs(b[0]-a[0]*juce::Decibels::decibelsToGain(-12.f));}
  require(energy>.001&&error<1e-5,"delay cold-start timing or output ignores saved settings");
 }
 juce::MemoryBlock modern;p->getStateInformation(modern);auto xml=juce::AudioProcessor::getXmlFromBinary(modern.getData(),int(modern.getSize()));require(xml->getIntAttribute("signalFlowRevision")==1,"new Init lacks signal-flow revision");xml->removeAttribute("signalFlowRevision");juce::MemoryBlock old;juce::AudioProcessor::copyXmlToBinary(*xml,old);p->setStateInformation(old.getData(),int(old.getSize()));const double oldLevel=rms(render(*p));p->setStateInformation(modern.getData(),int(modern.getSize()));const double newLevel=rms(render(*p));std::cout<<"Legacy / studio dry ratio "<<oldLevel/newLevel<<'\n';require(oldLevel/newLevel>1.9&&oldLevel/newLevel<2.01,"legacy session rendering was not retained");
 infinity::FilterLevelMatch follower;follower.prepare(48000);float before=0,opened=0,quiet=0;for(int i=0;i<48000;++i)before=follower.process(true,.04,.01);for(int i=0;i<48000;++i)opened=follower.process(true,.04,.04);for(int i=0;i<48000;++i)quiet=follower.process(true,.01,.01);require(before>.999&&std::abs(opened-.5)<.001&&std::abs(quiet-opened)<.001,"filter compensation follows note dynamics instead of spectral gain");
 infinity::EffectLevelMatch compare;compare.prepare(48000);float matched=1;for(int block=0;block<300;++block){compare.learn(true,.01,.04,128);for(int n=0;n<128;++n)matched=compare.next();}require(std::abs(matched-.5)<.001,"FX comparison does not cancel gain change");for(int block=0;block<300;++block){compare.learn(true,0,.16,128);for(int n=0;n<128;++n)matched=compare.next();}require(std::abs(matched-.5)<.001,"FX tail retrains comparison gain");compare.learn(false,0,0,128);for(int n=0;n<48000;++n)matched=compare.next();require(matched>.999,"FX comparison does not release");
 // Init now has useful assigned macros, exercising modulation-sized sub-blocks.
 p->loadPreset(0);p->prepareToPlay(48000,128);juce::AudioBuffer<float> input(2,128);juce::MidiBuffer notes;
 notes.addEvent(juce::MidiMessage::noteOn(1,60,1.f),0);notes.addEvent(juce::MidiMessage::noteOn(1,64,1.f),70);notes.addEvent(juce::MidiMessage::noteOff(1,60),127);p->processBlock(input,notes);
 const auto& received=p->generatedNotes();require(received.getNumEvents()==3,"modulation sub-blocks lose original host MIDI events");int at=0;for(const auto event:received){require(event.samplePosition==(at==0?0:at==1?70:127),"MIDI readout uses oversampled or chunk-relative timestamps");++at;}
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());editor->setSize(1280,780);auto* main=find(*editor,"Main envelopes, performance macros and LFO editor");require(main,"Main workbench missing");int primary=0;for(auto* child:main->getChildren())if(auto* k=dynamic_cast<ModSlider*>(child))if(k->isVisible())++primary;require(primary==4,"main performance section is not four controls");auto* more=dynamic_cast<juce::Button*>(find(*editor,"Show additional performance macros"));require(more,"additional macros inaccessible");more->onClick();int all=0;for(auto* child:main->getChildren())if(auto* k=dynamic_cast<ModSlider*>(child))if(k->isVisible())++all;require(all==6,"additional macros lost");more->onClick();
 for(const auto* id:{"cutoff","res","drive","osc1Detune"}){ModSlider knob;knob.initialiseModulation(*p,id);knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);juce::AudioProcessorValueTreeState::SliderAttachment attachment(p->state,id,knob);double last=-1;for(int i=0;i<=100;++i){const double t=i/100.,v=knob.proportionOfLengthToValue(t);require(v>=last,"nonmonotonic knob travel");require(std::abs(knob.valueToProportionOfLength(v)-t)<1e-6,"knob travel roundtrip");last=v;}require(knob.getMinimum()==p->state.getParameter(id)->convertFrom0to1(0)&&knob.getMaximum()==p->state.getParameter(id)->convertFrom0to1(1),"knob travel changed host range");
 knob.setBounds(0,0,80,80);const auto time=juce::Time::getCurrentTime();
 const auto movement=[&](bool fineMode){knob.setValue(knob.proportionOfLengthToValue(.5),juce::sendNotificationSync);const double before=knob.valueToProportionOfLength(knob.getValue());
 const auto event=[&](juce::Point<float> at,bool moved){return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),at,juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier|(fineMode?juce::ModifierKeys::shiftModifier:0)),1,0,0,0,0,&knob,&knob,time,{40,35},time,1,moved);};
 knob.mouseDown(event({40,35},false));knob.mouseDrag(event({40,0},true));const double delta=knob.valueToProportionOfLength(knob.getValue())-before;knob.mouseUp(event({40,0},true));return delta;};
 const auto normal=movement(false),fineMovement=movement(true);const double pixels=juce::String(id)=="cutoff"?450:juce::String(id)=="osc1Detune"?520:420;require(std::abs(normal-35/pixels)<.00001&&std::abs(fineMovement-normal/10)<.00001,"Shift does not produce ten times finer actual movement at the refined control travel");}

 set(*p,"source",3);editor->resized();auto* balance=find(*editor,"A/B BALANCE");require(balance&&!balance->isEnabled(),"sample mode exposes an inactive synth balance control");set(*p,"source",0);editor->resized();require(balance->isEnabled(),"synth balance fails to return on oscillator source");
 // State recall must clear a previous sound's cached modulation offsets.
 p->loadPreset(0);p->assignFlexibleMacro(0,0,p->flexibleTargetIndex("gain"));set(*p,"freeMacroDepth0_0",.5f);set(*p,"freeMacro0",1);render(*p);clean(*p);require(std::abs(p->effectiveParameter("gain")-p->state.getRawParameterValue("gain")->load())<1e-6,"previous preset modulation leaks into the new starting gain");
 auto rack=std::make_unique<StudioRack>(*p);rack->setSize(1000,650);
 set(*p,"compMode",2);rack->resized();auto* compressor=rack->module(0);require(compressor,"compressor panel missing");
 for(const char* label:{"THRESH","RATIO","ATTACK","RELEASE","GAIN","MIX"}){auto* control=find(*compressor,label);require(control&&control->isVisible()&&control->getParentComponent()->isVisible(),"primary compressor control hidden");}
 auto* crossover=find(*compressor,"X-LOW");require(crossover&&!crossover->getParentComponent()->isVisible(),"advanced crossover clutters quick compressor");
 auto* advanced=dynamic_cast<juce::Button*>(find(*compressor,"FX detail view"));require(advanced&&advanced->getButtonText()=="ADVANCED","compressor advanced panel inaccessible");advanced->setToggleState(true,juce::dontSendNotification);advanced->onClick();require(crossover->isVisible()&&crossover->getParentComponent()->isVisible(),"advanced crossover not revealed");
 auto* threshold=dynamic_cast<juce::Slider*>(find(*compressor,"THRESH"));require(threshold,"threshold slider missing");threshold->setValue(-18,juce::sendNotificationSync);require(std::abs(p->state.getRawParameterValue("compThreshold")->load()+18)<1e-4,"primary compressor knob does not reach DSP parameter");
 require(p->flexibleTargetIndex("SS_Input")>=0,"supported embedded rack modulation target missing");require(p->flexibleTargetIndex("SS_S1_size")<0,"convolution kernel rebuild control advertised as realtime modulation");
 auto* stage=rack->module(8);require(stage,"distortion slot missing");auto* detail=dynamic_cast<juce::Button*>(find(*stage,"FX detail view"));require(detail,"FX detail inaccessible");const auto countVisible=[&]{int result=0;std::function<void(juce::Component&)> scan=[&](juce::Component& c){if(auto* slider=dynamic_cast<ModSlider*>(&c))if(slider->isVisible()&&slider->getParentComponent()->isVisible())++result;for(auto* child:c.getChildren())scan(*child);};scan(*stage);return result;};const auto quick=countVisible();detail->setToggleState(true,juce::dontSendNotification);detail->onClick();require(countVisible()>quick,"FX details fail to reveal additional controls");auto* match=dynamic_cast<juce::Button*>(find(*stage,"FX comparison level match"));require(match,"FX comparison unavailable");match->setToggleState(true,juce::dontSendNotification);match->onClick();require(p->comparingEffectLevel(8),"FX comparison UI does not reach audio engine");juce::MemoryBlock state;p->getStateInformation(state);auto saved=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));require(!saved->hasAttribute("fxCompare"),"temporary comparison leaked into preset");rack.reset();editor.reset();p.reset();folder.deleteRecursively();
 std::cout<<"Studio signal flow, legacy recall, filter dynamics, FX comparison, four primary macros, detail controls and musical travel passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Sound usability: "<<e.what()<<'\n';return 96;}}

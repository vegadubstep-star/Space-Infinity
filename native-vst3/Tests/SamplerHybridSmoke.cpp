#include "../Source/PluginEditor.h"
#include "../Source/PresetPanel.h"
#include "../Source/SamplerDisplay.h"
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
void need(bool value,const char* why){if(!value)throw std::runtime_error(why);}
void set(SpaceInfinityProcessor& p,const char* id,float value){auto* a=p.state.getParameter(id);need(a!=nullptr,id);a->setValueNotifyingHost(a->convertTo0to1(value));}
juce::Component* named(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* found=named(*child,name))return found;return nullptr;}
std::array<std::vector<float>,2> render(SpaceInfinityProcessor& p,int frames=48000){p.prepareToPlay(48000,128);juce::AudioBuffer<float> block(2,128);std::array<std::vector<float>,2> out;for(int i=0;i<frames;i+=128){juce::MidiBuffer midi;if(!i)midi.addEvent(juce::MidiMessage::noteOn(1,60,1.f),0);p.processBlock(block,midi);for(int n=0;n<juce::jmin(128,frames-i);++n)for(int c=0;c<2;++c){const float x=block.getSample(c,n);need(std::isfinite(x)&&std::abs(x)<=1,"sample/hybrid output clips");out[size_t(c)].push_back(x);}}return out;}
double tone(const std::vector<float>& audio,double hz,int begin=12000,int end=36000){double re=0,im=0;end=juce::jmin(end,int(audio.size()));for(int n=begin;n<end;++n){re+=audio[size_t(n)]*std::cos(2*juce::MathConstants<double>::pi*hz*n/48000);im+=audio[size_t(n)]*std::sin(2*juce::MathConstants<double>::pi*hz*n/48000);}return 2*std::hypot(re,im)/(end-begin);}
}
int runBundled093Probe(const juce::File& folder){try{auto p=std::make_unique<SpaceInfinityProcessor>(folder);const auto result=p->ensureBundledPresets();if(result.failed())throw std::runtime_error(result.getErrorMessage().toStdString());return p->presetBank().entries().size()==61?0:94;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 95;}}
int runSamplerHybridSmoke(){try{
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityHybrid093",{},false);folder.createDirectory();auto p=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Library"));
 const auto wav=folder.getChildFile("StereoPhase.wav");juce::AudioBuffer<float> source(2,48000);
 for(int n=0;n<48000;++n){const float bass=.15f*std::sin(2*juce::MathConstants<double>::pi*50*n/48000),upper=.05f*std::sin(2*juce::MathConstants<double>::pi*800*n/48000);source.setSample(0,n,bass+upper);source.setSample(1,n,-bass+upper);}
 {auto stream=wav.createOutputStream();juce::WavAudioFormat format;auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),48000,2,24,{},0));need(bool(writer),"fixture writer");stream.release();need(writer->writeFromAudioSampleBuffer(source,0,48000),"fixture samples");}
 set(*p,"eqEnabled",1);set(*p,"filterMode",2);set(*p,"cutoff",3000);set(*p,"gain",.1f);
 need(p->importSample(wav,true).wasOk(),"clean sample import");set(*p,"sampleLoop",1);const auto direct=render(*p);
 for(int c=0;c<2;++c){const double bass=tone(direct[size_t(c)],50),upper=tone(direct[size_t(c)],800);std::cout<<"Clean sample channel "<<c<<": 50Hz="<<bass<<" 800Hz="<<upper<<'\n';need(std::abs(20*std::log10(bass/.15))<.4,"clean import loses bass or level");need(std::abs(20*std::log10(upper/.05))<.4,"clean import changes spectral balance");}
 double correlation=0;for(size_t n=12000;n<36000;++n)correlation+=direct[0][n]*direct[1][n];need(correlation<0,"stereo phase was collapsed to mono");
 // Static bank gain is independent of performance/macro compensation and does not pump.
 set(*p,"presetReferenceGain",-6);const auto levelMatched=render(*p);need(std::abs(tone(levelMatched[0],50)/tone(direct[0],50)-std::pow(10.,-6./20))<.002,"static preset reference gain is inaccurate");set(*p,"presetReferenceGain",0);
 juce::MemoryBlock saved;p->getStateInformation(saved);auto recalled=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Recall"));recalled->setStateInformation(saved.getData(),int(saved.getSize()));const auto restored=render(*recalled);need(std::abs(tone(restored[0],50)-tone(direct[0],50))<.0001,"stereo sample state recall changes bass");
 // Old project states without the appended reference gain retain their original level.
 auto legacy=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));legacy->removeChildElement(legacy->getChildByAttribute("id","presetReferenceGain"),true);juce::MemoryBlock legacyBytes;juce::AudioProcessor::copyXmlToBinary(*legacy,legacyBytes);set(*recalled,"presetReferenceGain",8);recalled->setStateInformation(legacyBytes.getData(),int(legacyBytes.getSize()));need(recalled->state.getRawParameterValue("presetReferenceGain")->load()==0,"old project inherits a previous bank gain");
 // A right-only file must remain audible in granular mode too.
 const auto rightFile=folder.getChildFile("RightOnly.wav");source.clear(0,0,48000);
 {auto stream=rightFile.createOutputStream();juce::WavAudioFormat format;auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),48000,2,24,{},0));need(bool(writer),"right-only writer");stream.release();need(writer->writeFromAudioSampleBuffer(source,0,48000),"right-only samples");}
 need(p->importSample(rightFile,true).wasOk(),"right-only import");set(*p,"source",4);set(*p,"sampleLoop",1);set(*p,"grainSpread",0);const auto granular=render(*p);double leftEnergy=0,rightEnergy=0;for(size_t n=12000;n<36000;++n){leftEnergy+=granular[0][n]*granular[0][n];rightEnergy+=granular[1][n]*granular[1][n];}need(rightEnergy>.001&&leftEnergy<rightEnergy*.001,"granular primary discards the right input channel");
 p->setStateInformation(saved.getData(),int(saved.getSize()));
 // Oscillator B must have independent pitch/gain/routing and outlive a one-shot.
 set(*p,"sampleOscEnabled",1);set(*p,"osc2Enabled",1);set(*p,"osc2Wave",3);set(*p,"osc2Unison",1);set(*p,"manualUnison",1);set(*p,"osc2Rand",0);set(*p,"osc2Phase",0);set(*p,"osc2Octave",1);set(*p,"osc2Semitone",0);set(*p,"osc2Tune",0);set(*p,"osc2Width",0);set(*p,"osc2Gain",0);set(*p,"routeB",0);set(*p,"osc2Warp",0);set(*p,"mix",0);
 const auto hybrid=render(*p);need(tone(hybrid[0],523.251)>tone(direct[0],523.251)+.04,"sample oscillator layer is missing");need(std::abs(tone(hybrid[0],50)-tone(direct[0],50))<.002,"adding oscillator changes sample bass");
 set(*p,"osc2Gain",-12);const auto quiet=render(*p);const double gainRatio=tone(quiet[0],523.251)/tone(hybrid[0],523.251);need(gainRatio>.23&&gainRatio<.28,"oscillator layer gain control is ineffective");
 set(*p,"osc2Gain",0);set(*p,"osc2Octave",0);const auto lower=render(*p);need(tone(lower[0],261.626)>.04,"oscillator octave does not transpose independently");
 set(*p,"sampleLoop",0);const auto oneShot=render(*p,96000);need(tone(oneShot[0],261.626,70000,90000)>.04,"oscillator stops when sample ends");
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());juce::Thread::sleep(40);juce::Timer::callPendingTimersSynchronously();
 for(const auto& name:juce::StringArray{"Osc 2 octave","Oscillator 2 gain","Sample gain"})need(named(*editor,name)&&named(*editor,name)->isVisible(),"hybrid main controls are hidden");
 auto* cloudPanel=named(*editor,"Granular blend controls");need(cloudPanel&&!cloudPanel->isVisible(),"granular panel covers oscillator B in hybrid mode");auto* layerButton=dynamic_cast<juce::ToggleButton*>(named(*editor,"Sample oscillator layer"));need(layerButton!=nullptr,"sample + oscillator B button");layerButton->setToggleState(false,juce::sendNotificationSync);need(p->state.getRawParameterValue("sampleOscEnabled")->load()<.5f&&cloudPanel->isVisible(),"switching layer off restores granular controls immediately");layerButton->setToggleState(true,juce::sendNotificationSync);need(p->state.getRawParameterValue("sampleOscEnabled")->load()>.5f&&!cloudPanel->isVisible()&&named(*editor,"Oscillator 2 gain")->isVisible(),"switching oscillator B on hides granular controls immediately");
 auto* porta=dynamic_cast<juce::Slider*>(named(*editor,"Portamento time"));need(porta!=nullptr,"portamento control missing");need(porta->proportionOfLengthToValue(.5)<.025&&dynamic_cast<PrecisionSlider*>(porta)&&dynamic_cast<PrecisionSlider*>(porta)->responseProfile().pixels==520,"portamento fine range overwritten by attachment");
 // Assignment amount windows must close with the preset selector and editor.
 auto* sampleControl=dynamic_cast<ModSlider*>(named(*editor,"Sample gain"));need(sampleControl!=nullptr,"sample modulation control");auto* loopControls=named(*editor,"Sample loop controls");auto* ampGraph=named(*editor,"Amp envelope graph");need(loopControls&&ampGraph,"sampler layout groups missing");const auto gainArea=editor->getLocalArea(sampleControl,sampleControl->getLocalBounds());need(gainArea.getY()<editor->getLocalArea(ampGraph,ampGraph->getLocalBounds()).getY()&&gainArea.getX()>=editor->getLocalArea(loopControls,loopControls->getLocalBounds()).getRight(),"sample gain is separated from sample playback controls");editor->setVisible(true);auto* hit=editor->getComponentAt(editor->getLocalArea(sampleControl,sampleControl->getLocalBounds()).getCentre());need(hit==sampleControl||sampleControl->isParentOf(hit),"sample gain is covered by the performance panel");need(p->dropModulation("INFINITY:MACRO:0","sampleGain"),"sample gain assignment");const auto depth=p->modulationDepthFor("INFINITY:MACRO:0","sampleGain");sampleControl->showAmount(depth,"Sample gain amount");
 auto* selector=dynamic_cast<PresetSelector*>(named(*editor,"Preset selector"));need(selector!=nullptr,"preset selector");selector->beforeOpen();for(auto* child:editor->getChildren())need(dynamic_cast<juce::CallOutBox*>(child)==nullptr,"modulation amount stays over preset selector");
 editor->setVisible(true);sampleControl->showAmount(depth,"Sample gain amount");editor->setVisible(false);for(auto* child:editor->getChildren())need(dynamic_cast<juce::CallOutBox*>(child)==nullptr,"editor hide leaves a floating amount window");
 editor.reset();
 // At 30ms a slide must reach the new note, rather than taking several time constants.
 auto glide=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Glide"));
 for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueUpgrade","osc2Enabled"})set(*glide,id,0);
 set(*glide,"engineMode",1);set(*glide,"analogueCharacter",0);set(*glide,"routeA",0);set(*glide,"wave",2);set(*glide,"noiseLevel",0);set(*glide,"subLevel",0);set(*glide,"gain",.2f);set(*glide,"ampSustain",1);set(*glide,"attack",0);set(*glide,"release",.005f);set(*glide,"motionDepth",0);set(*glide,"lfodepth",0);
 const auto hz=[](const std::vector<float>& audio,int begin,int end){std::vector<double> crossings;for(int n=begin+1;n<end;++n)if(audio[size_t(n-1)]<=0&&audio[size_t(n)]>0)crossings.push_back(n-1-audio[size_t(n-1)]/(audio[size_t(n)]-audio[size_t(n-1)]));need(crossings.size()>3,"glide pitch probe has too few cycles");return (crossings.size()-1)*48000/(crossings.back()-crossings.front());};
 for(bool down:{false,true})for(int mode:{1,2}){set(*glide,"voiceMode",float(mode));set(*glide,"glideTime",.03f);glide->prepareToPlay(48000,128);juce::AudioBuffer<float> block(2,128);std::vector<float> result;
     for(int b=0;b<120;++b){juce::MidiBuffer midi;if(!b)midi.addEvent(juce::MidiMessage::noteOn(1,down?81:69,1.f),0);if(mode==1&&b==30)midi.addEvent(juce::MidiMessage::noteOff(1,down?81:69),0);if(b==40)midi.addEvent(juce::MidiMessage::noteOn(1,down?69:81,1.f),0);glide->processBlock(block,midi);for(int n=0;n<128;++n)result.push_back(block.getSample(0,n));}
     const int audibleStart=40*128+glide->getLatencySamples();const double early=hz(result,audibleStart+200,audibleStart+600),finished=hz(result,audibleStart+1800,audibleStart+3500);const double initial=down?880:440,target=down?440:880;
     std::cout<<"30ms "<<(down?"down":"up")<<" glide mode "<<mode<<": "<<early<<" -> "<<finished<<" Hz\n";
     need(std::abs(finished-target)<3,"portamento does not finish within displayed duration");need(down?(early>target&&early<initial):(early>initial&&early<target),"portamento must travel monotonically between notes");
 }
 // A fresh phrase must not swoop from a note played long before it.
 for(float seconds:{0.f,.03f}){set(*glide,"voiceMode",1);set(*glide,"glideTime",seconds);glide->prepareToPlay(48000,128);juce::AudioBuffer<float> block(2,128);std::vector<float> result;
     for(int b=0;b<230;++b){juce::MidiBuffer midi;if(!b)midi.addEvent(juce::MidiMessage::noteOn(1,69,1.f),0);if(b==20)midi.addEvent(juce::MidiMessage::noteOff(1,69),0);if(b==200)midi.addEvent(juce::MidiMessage::noteOn(1,81,1.f),0);glide->processBlock(block,midi);for(int n=0;n<128;++n)result.push_back(block.getSample(0,n));}
     need(std::abs(hz(result,200*128+glide->getLatencySamples()+200,200*128+glide->getLatencySamples()+1000)-880)<3,"new phrase retains an old glide pitch");
 }
 // A state load must not flush audio already queued by the reported latency.
 juce::MemoryBlock continuousState;glide->getStateInformation(continuousState);auto queued=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Queued")),control=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Control"));
 for(auto* stream:{queued.get(),control.get()}){stream->setStateInformation(continuousState.getData(),int(continuousState.getSize()));stream->prepareToPlay(48000,128);}
 juce::AudioBuffer<float> queuedAudio(2,128),controlAudio(2,128);
 for(int b=0;b<20;++b){for(auto pair:{std::make_pair(queued.get(),&queuedAudio),std::make_pair(control.get(),&controlAudio)}){juce::MidiBuffer midi;if(!b)midi.addEvent(juce::MidiMessage::noteOn(1,69,1.f),0);pair.first->processBlock(*pair.second,midi);}}
 queued->getStateInformation(continuousState);queued->setStateInformation(continuousState.getData(),int(continuousState.getSize()));juce::MidiBuffer noNotes;queued->processBlock(queuedAudio,noNotes);control->processBlock(controlAudio,noNotes);double prefixEnergy=0;for(int n=0;n<32;++n){prefixEnergy+=controlAudio.getSample(0,n)*controlAudio.getSample(0,n);need(std::abs(queuedAudio.getSample(0,n)-controlAudio.getSample(0,n))<1.e-7,"preset recall flushes queued output and can click");}need(prefixEnergy>.00001,"queued audio continuity probe is silent");
 need(p->ensureBundledPresets().wasOk(),"automatic bundled banks");const auto count=p->presetBank().entries().size();need(count==62,"Init, Ethereal Drift and all 60 new factory sounds must be installed");need(p->ensureBundledPresets().wasOk()&&p->presetBank().entries().size()==count,"bundled bank startup duplicates sounds");
 for(size_t i=0;i<count;++i)if(p->presetBank().entries()[i].key.startsWith("Uuser_orbitvoices093_")){const auto name=p->presetBank().entries()[i].name;need(p->loadBankPreset(int(i)).wasOk(),"bundled sample preset load");const auto audio=render(*p,8192);float peak=0;for(const auto& channel:audio)for(float x:channel)peak=juce::jmax(peak,std::abs(x));std::cout<<"Bundled "<<name<<" peak "<<peak<<'\n';need(peak>.0001f,"bundled sample preset is silent or its sample was not decoded");}

 const auto executable=juce::File::getSpecialLocation(juce::File::currentExecutableFile);const auto concurrent=folder.getChildFile("Concurrent");juce::StringArray command{executable.getFullPathName(),"--bundled093-probe",concurrent.getFullPathName()};juce::ChildProcess a,b;need(a.start(command)&&b.start(command),"concurrent bundled-bank probes start");need(a.waitForProcessToFinish(30000)&&b.waitForProcessToFinish(30000),"concurrent bank installation times out");std::cout<<a.readAllProcessOutput()<<b.readAllProcessOutput();need(a.getExitCode()==0&&b.getExitCode()==0,"concurrent instances fail to install all banks");
 // Curation may hide an untouched fixture but must retain metadata/sound edits.
 auto& bank=p->presetBank();juce::Array<juce::var> retirements;juce::StringArray keys;
 for(const auto* name:{"Untouched fixture","Renamed fixture","Edited fixture"}){need(p->saveNewPreset(name).wasOk(),"curation fixture save");keys.add(p->selectedPresetKey());}
 for(const auto& key:keys){const auto e=bank.entries()[size_t(bank.indexForKey(key))];auto* row=new juce::DynamicObject;row->setProperty("key",e.key);row->setProperty("name",e.name);row->setProperty("sha256",juce::SHA256(bank.folder().getChildFile(e.file)).toHexString());retirements.add(juce::var(row));}
 const int renamed=bank.indexForKey(keys[1]);need(bank.updateDetails(renamed,bank.entries()[size_t(renamed)].name,"Local producer","Edited tag").wasOk(),"local metadata edit");
 const int edited=bank.indexForKey(keys[2]);need(p->loadBankPreset(edited).wasOk(),"local sound edit fixture");set(*p,"cutoff",777);juce::MemoryBlock replacement;p->getStateInformation(replacement);need(bank.replace(edited,replacement).wasOk(),"local sound replacement");
 auto* plan=new juce::DynamicObject;plan->setProperty("retired",retirements);bank.setCuration(juce::var(plan));need(bank.reload().wasOk(),"curated reload");
 need(bank.indexForKey(keys[0])<0,"untouched retired fixture remains visible");need(bank.indexForKey(keys[1])>=0&&bank.indexForKey(keys[2])>=0,"curation removed local edits");need(bank.sortByName().wasOk()&&p->ensureBundledPresets().wasOk()&&bank.indexForKey(keys[0])<0,"startup resurrects retired fixture");
 p.reset();recalled.reset();folder.deleteRecursively();std::cout<<"Stereo bass fidelity, independent hybrid oscillator, one-shot lifetime, controls, fine portamento and bundled banks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Sampler hybrid: "<<e.what()<<'\n';return 93;}}


int runSamplePanSmoke(){
 try{
  const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinitySamplePan",{});
  const juce::ScopeGuard cleanup{[&]{folder.deleteRecursively();}};
  need(folder.createDirectory().wasOk(),"Cannot create the sample pan fixture");
  auto processor=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Library"),false);
  auto& p=*processor;
  const auto sample=folder.getChildFile("Pan.wav");
  {
   juce::AudioBuffer<float> source(1,48000);
   for(int i=0;i<source.getNumSamples();++i)
    source.setSample(0,i,.10f*std::sin(float(juce::MathConstants<double>::twoPi*800*i/48000)));
   auto stream=sample.createOutputStream();
   juce::WavAudioFormat format;
   auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),48000,1,24,{},0));
   need(bool(writer),"Cannot write the sample pan fixture");
   stream.release();
   need(writer->writeFromAudioSampleBuffer(source,0,source.getNumSamples()),"Cannot write the pan test tone");
  }
  need(p.importSample(sample,true).wasOk(),"Cannot load the sample pan fixture");
  need(p.state.getRawParameterValue("samplePitchMod")->load()==1.f,"Fresh samples should follow shared pitch controls");
  set(p,"sampleLoop",1);
  set(p,"sampleTune",50);
  const auto tuned=render(p);
  need(tone(tuned[0],800*std::exp2(50./1200))>.09&&tone(tuned[0],800)<.009,"Sample fine tune did not change pitch by 50 cents");
  set(p,"sampleTune",0);
  set(p,"pitchEnvAmount",-12);
  set(p,"pitchEnvAttack",0);
  set(p,"pitchEnvDecay",1.6f);
  const auto earlyRate=[](const std::vector<float>& audio){
   int crossings=0;
   for(int i=241;i<2160;++i)if(audio[size_t(i-1)]<=0&&audio[size_t(i)]>0)++crossings;
   return crossings*48000./1920;
  };
  const auto swept=render(p);
  need(earlyRate(swept[0])>320&&earlyRate(swept[0])<510,"Sample pitch envelope did not alter the note onset");
  set(p,"samplePitchMod",0);
  const auto linkedOff=render(p);
  need(earlyRate(linkedOff[0])>740&&earlyRate(linkedOff[0])<850,"Sample pitch link off must preserve unmodulated playback");
  set(p,"samplePitchMod",1);
  set(p,"pitchEnvAmount",0);

  const juce::KeyPress space(juce::KeyPress::spaceKey,{},' ');
  SamplerDisplay scope(p,true);
  need(!scope.keyPressed(space),"Output waveform consumes the host transport key");
  need(scope.keyPressed(juce::KeyPress('F',{},'f')),"Output waveform freeze shortcut disabled");
  {
   PresetPanel browser(p,[]{});
   need(!browser.keyPressed(space),"Preset browser consumes the host transport key");
  }

  CurveEditor lfo(p,false);
  lfo.setSize(520,145);
  lfopluck::shape(p,0,.002f,.18f);
  const auto plot=lfo.plotBounds();
  const float midpoint=plot.getX()+plot.getWidth()*.36f;
  need(lfo.curveTimeAt(midpoint)<.65f,"Initial short LFO time view is out of range");
  lfopluck::shape(p,0,.002f,.03f,true);
  need(lfo.curveTimeAt(midpoint)>.99f,"Shorter LFO envelope must occupy less horizontal space");
  set(p,"padEnvelopeRange",1);
  set(p,"filterAttack",.75f);
  EnvelopeView filter(p,false);
  need(std::abs(filter.stageReadout(0).substring(2).getDoubleValue()-9)<.05,"Filter envelope graph does not respect PAD x12");
  set(p,"padEnvelopeRange",0);

  set(p,"sampleLoop",1);
  set(p,"samplePan",-1);
  auto left=render(p);
  need(tone(left[0],800)>.09&&tone(left[1],800)<.0005,"Sample pan does not reach hard left");
  set(p,"samplePan",1);
  auto right=render(p);
  need(tone(right[1],800)>.09&&tone(right[0],800)<.0005,"Sample pan does not reach hard right");
  set(p,"samplePan",-1);
  for(auto id:{"sampleOscEnabled","osc2Enabled","manualUnison","osc2Unison","osc2PhaseReset","osc2Pan"})set(p,id,1);
  set(p,"osc2Wave",3);set(p,"osc2Gain",0);set(p,"osc2Rand",0);set(p,"osc2Width",0);set(p,"routeB",0);
  auto hybrid=render(p);
  need(tone(hybrid[0],800)>.09&&tone(hybrid[1],800)<.001
       &&tone(hybrid[1],261.626)>.025&&tone(hybrid[0],261.626)<.001,
       "Sample and Oscillator B do not pan independently");
  auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p.createEditor());
  auto* pan=named(*editor,"Sample pan");
  auto* gain=named(*editor,"Sample gain");
  auto* pitch=named(*editor,"Sample pitch controls");
  need(pitch&&pitch->isVisible()&&!pitch->getBoundsInParent().isEmpty(),"Pitch controls are unavailable in sample mode");
  need(pan&&gain&&pan->isVisible()&&editor->getLocalBounds().contains(pan->getBoundsInParent())
       &&!pan->getBoundsInParent().intersects(gain->getBoundsInParent()),"Sample pan is hidden or overlaps gain");
  juce::MemoryBlock session;
  p.getStateInformation(session);
  auto legacy=juce::AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
  need(bool(legacy),"Cannot build the old sample pan fixture");
  legacy->removeChildElement(legacy->getChildByAttribute("id","samplePan"),true);
  legacy->removeChildElement(legacy->getChildByAttribute("id","samplePitchMod"),true);
  legacy->getChildByAttribute("id","osc1Pan")->setAttribute("value",.4);
  juce::AudioProcessor::copyXmlToBinary(*legacy,session);
  p.setStateInformation(session.getData(),int(session.getSize()));
  need(std::abs(p.state.getRawParameterValue("samplePan")->load()-.4f)<.001f,"Existing sample pan did not migrate");
  need(p.state.getRawParameterValue("samplePitchMod")->load()==0.f,"Old samples must retain original pitch behaviour");
  need(p.captureWavetableFromSample().wasOk(),"The loaded sample could not become an Oscillator A wavetable");
  need(p.state.getRawParameterValue("wave")->load()==30&&p.state.getRawParameterValue("source")->load()==0
       &&p.tableFrameCount()>1,"Capture did not activate a playable multiframe Oscillator A table");
  const auto shape=p.tableFrame(0);
  const auto peaks=std::minmax_element(shape.begin(),shape.end());
  need(*peaks.first<-.7f&&*peaks.second>.7f&&std::abs(shape.front()-shape.back())<.08f,
       "Capture produced a weak or discontinuous wave");
  set(p,"osc2Enabled",0);set(p,"osc1Pan",0);set(p,"osc1Unison",1);set(p,"osc1Gain",0);set(p,"routeA",0);
  const auto pitched=render(p);
  need(tone(pitched[0],261.626)>.025&&tone(pitched[0],800)<.005,"Captured oscillator does not track MIDI pitch");
  need(p.captureWavetableFromSample(sample).wasOk()&&p.tableFrameCount()>1,"Capturing a WAV from disk failed");
  const auto sfz=folder.getChildFile("PitchMap.sfz");
  need(sfz.replaceWithText("<region> sample=Pan.wav lokey=60 hikey=60 pitch_keycenter=60 loop_mode=loop_continuous loop_start=0 loop_end=47000"),"Create mapped pitch fixture");
  need(p.importSample(sfz,true).wasOk(),"Mapped pitch fixture import");
  set(p,"sampleTune",50);
  const auto mappedTune=render(p);
  need(tone(mappedTune[0],800*std::exp2(50./1200))>.045&&tone(mappedTune[0],800)<.015,"Mapped fine tune did not use the new playback ratio");
  set(p,"sampleTune",0);
  set(p,"pitchEnvAmount",-12);
  set(p,"pitchEnvAttack",0);
  set(p,"pitchEnvDecay",1.6f);
  const auto mappedSweep=render(p);
  need(earlyRate(mappedSweep[0])>320&&earlyRate(mappedSweep[0])<510,"Mapped pitch envelope did not alter the note onset");
  std::cout<<"Mapped sample fine tune and pitch sweep passed\n";
  std::cout<<"Independent sample pan, pitch, LFO time axis, sampler layout and wavetable capture passed\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<"Sample pan: "<<e.what()<<'\n';return 1;}
}

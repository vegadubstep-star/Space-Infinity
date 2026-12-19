#include "../Source/PluginEditor.h"
#include "../Source/SampleAssistPanel.h"
#include "../Source/ModulationInspector.h"
#include "ControlResponseChecks.h"
#include "RefinementChecks.h"
#include "HundredRefinementChecks.h"
#include <iostream>
#include <stdexcept>
namespace {
void requireStudio(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void put(SpaceInfinityProcessor& p,const char* id,float value){auto* a=p.state.getParameter(id);if(!a)throw std::runtime_error(std::string("missing parameter: ")+id);a->setValueNotifyingHost(a->convertTo0to1(value));}
float value(SpaceInfinityProcessor& p,const char* id){return p.state.getRawParameterValue(id)->load();}
juce::Component* findStudio(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* result=findStudio(*child,name))return result;return nullptr;}
void wavStudio(const juce::File& path,const juce::AudioBuffer<float>& audio){auto stream=path.createOutputStream();juce::WavAudioFormat format;auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),48000,unsigned(audio.getNumChannels()),24,{},0));requireStudio(bool(writer),"WAV writer");stream.release();requireStudio(writer->writeFromAudioSampleBuffer(audio,0,audio.getNumSamples()),"WAV write");}
std::vector<float> soundStudio(SpaceInfinityProcessor& p){p.prepareToPlay(48000,128);std::vector<float> result;for(int block=0;block<100;++block){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,1.f),0);p.processBlock(audio,midi);for(int i=0;i<128;++i){requireStudio(std::isfinite(audio.getSample(0,i)),"nonfinite audio");result.push_back(audio.getSample(0,i));}}return result;}
void checkStereoOutput(){
 StereoOutputMeter meter;meter.pushPeaks({.5f,.125f});requireStudio(meter.displayedPeaks()==std::array<float,2>{.5f,.125f},"stereo meter combines channels");
 meter.pushPeaks({0,0});requireStudio(meter.heldPeaks()[0]==.5f&&meter.displayedPeaks()[0]<.5f,"meter peak hold/release missing");
 meter.pushPeaks({1.1f,.2f});for(int i=0;i<40;++i)meter.pushPeaks({0,0});requireStudio(meter.clippedChannels()==std::array<bool,2>{true,false},"channel clipping does not latch independently");meter.resetPeaks();requireStudio(meter.clippedChannels()==std::array<bool,2>{false,false},"meter clipping does not reset");
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityStereoMeter",{},false);folder.createDirectory();
 juce::AudioBuffer<float> source(2,24000);for(int i=0;i<source.getNumSamples();++i){const float v=.4f*std::sin(float(juce::MathConstants<double>::twoPi*220*i/48000));source.setSample(0,i,v);source.setSample(1,i,-v*.25f);}wavStudio(folder.getChildFile("Stereo.wav"),source);
 auto p=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Bank"));requireStudio(p->importSample(folder.getChildFile("Stereo.wav"),true).wasOk(),"stereo meter sample import");put(*p,"sampleRoot",57);p->auditionOriginalSample(true);
 const auto measure=[&](bool expectUnequal){p->prepareToPlay(48000,128);p->takeOutputChannelPeaks();std::array<float,2> expected{};
   for(int block=0;block<12;++block){juce::AudioBuffer<float> audio(2,259);juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,57,1.f),0);p->processBlock(audio,midi);for(int ch=0;ch<2;++ch)expected[size_t(ch)]=juce::jmax(expected[size_t(ch)],audio.getMagnitude(ch,0,audio.getNumSamples()));}
   const auto measured=p->takeOutputChannelPeaks();for(size_t ch=0;ch<2;++ch)requireStudio(std::abs(measured[ch]-expected[ch])<.000001f,"stereo meter differs from final host output");requireStudio(measured[0]>.0001f,"stereo meter has no signal");if(expectUnequal)requireStudio(measured[0]>measured[1]*3,"sample L/R meter separation missing");requireStudio(p->takeOutputChannelPeaks()==std::array<float,2>{0,0},"channel peak read does not drain accumulator");};
 measure(true);p->auditionOriginalSample(false);p->loadPreset(0);put(*p,"gain",.04f);measure(false);p->suiteFx().addEffect(0);measure(false);
 p->prepareToPlay(48000,128);requireStudio(p->takeOutputChannelPeaks()==std::array<float,2>{0,0},"prepare retains stale channel peaks");p.reset();folder.deleteRecursively();
 std::cout<<"Stereo meters: independent L/R, release/hold, latched clip/reset, final sample/core/suite output and oversized blocks passed\n";
}
}
int runStudioWorkflowSmoke(const juce::File& previews){try{
 checkStereoOutput();
 controlchecks::run();refinementchecks::run();hundredchecks::run();
 const auto capture=[&](juce::Component& c,const char* name){if(previews==juce::File{})return;previews.createDirectory();auto file=previews.getChildFile(juce::String(name)+".png");file.deleteFile();auto stream=file.createOutputStream();requireStudio(stream&&juce::PNGImageFormat{}.writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,1.5f),*stream),"studio preview capture");};
 juce::AudioBuffer<float> audio(2,96000);for(int i=0;i<96000;++i){const float x=.25f*std::sin(float(juce::MathConstants<double>::twoPi*220*i/48000));audio.setSample(0,i,x);audio.setSample(1,i,-x);}
 const auto analysis=sampleassist::analyse(audio,48000);requireStudio(analysis.note==57&&analysis.confidence>.9f&&std::abs(analysis.cents)<8,"pitch suggestion fails on anti-phase stereo");requireStudio(analysis.loop&&analysis.start<analysis.end&&analysis.fadeMs>=5,"smooth loop suggestion missing");juce::AudioBuffer<float> noise(1,12000);juce::Random random(917);for(int i=0;i<12000;++i)noise.setSample(0,i,random.nextFloat()*.5f-.25f);requireStudio(sampleassist::analyse(noise,48000).note<0,"noise received a confident root suggestion");
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityStudioPass",{},false);folder.createDirectory();wavStudio(folder.getChildFile("A.wav"),audio);wavStudio(folder.getChildFile("B.wav"),audio);auto p=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile("Bank"));requireStudio(p->importSample(folder.getChildFile("A.wav"),true).wasOk(),"sample import");const auto suggestion=p->analyseSample();requireStudio(p->applySampleSuggestion(suggestion,true,true),"sample suggestion apply");requireStudio(value(*p,"sampleRoot")==57&&value(*p,"sampleLoop")>.5f,"suggested root/loop not applied");requireStudio(p->importSample(folder.getChildFile("B.wav"),true).wasOk(),"replacement sample import");requireStudio(!p->applySampleSuggestion(suggestion,true,true),"stale sample analysis applied to a replacement");
 p->loadPreset(0);put(*p,"cutoff",1500);p->captureComparisonBaseline();put(*p,"cutoff",6300);requireStudio(p->compareOriginalPreset(true)&&std::abs(value(*p,"cutoff")-1500)<.1f,"whole-preset original comparison failed");juce::MemoryBlock saved;p->getStateInformation(saved);auto xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));requireStudio(xml&&std::abs(xml->getChildByAttribute("id","cutoff")->getDoubleAttribute("value")-6300)<.1,"saving during comparison loses edited state");requireStudio(p->compareOriginalPreset(false)&&std::abs(value(*p,"cutoff")-6300)<.1,"comparison loses edited values");p->compareOriginalPreset(true);p->keepComparedPreset();requireStudio(!p->comparingOriginalPreset()&&std::abs(value(*p,"cutoff")-1500)<.1,"keep original comparison failed");
 put(*p,"cutoff",4100);requireStudio(p->saveNewPreset("Compare saved edit").wasOk(),"save compared preset");put(*p,"cutoff",8000);p->compareOriginalPreset(true);requireStudio(std::abs(value(*p,"cutoff")-4100)<.1,"saved preset does not become comparison baseline");requireStudio(p->saveNewPreset("Edited while comparing").wasOk()&&std::abs(value(*p,"cutoff")-8000)<.1&&!p->comparingOriginalPreset(),"save during original audition loses edits");
 p->loadPreset(0);p->suiteFx().addEffect(0);for(int slot=0;slot<16;++slot)p->assignFlexibleSource(0,slot,-1);put(*p,"SS_S1_fHz",600);requireStudio(p->dropModulation("INFINITY:MACRO:0","SS_S1_fHz"),"embedded FX parameter rejects macro assignment");const auto depth=p->modulationDepthFor("INFINITY:MACRO:0","SS_S1_fHz");requireStudio(depth.isNotEmpty(),"suite modulation amount missing");put(*p,depth.toRawUTF8(),.3f);put(*p,"freeMacro0",0);const auto dry=soundStudio(*p);put(*p,"freeMacro0",1);const auto modulated=soundStudio(*p);double delta=0;for(size_t i=0;i<dry.size();++i)delta+=std::abs(dry[i]-modulated[i]);requireStudio(delta>.05,"suite modulation has no audible effect");requireStudio(std::abs(value(*p,"SS_S1_fHz")-600)<.01f,"suite modulation changed the base parameter");requireStudio(p->effectiveParameter("SS_S1_fHz")>600,"suite effective readout ignored modulation");p->getStateInformation(saved);xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));requireStudio(std::abs(xml->getChildByAttribute("id","SS_S1_fHz")->getDoubleAttribute("value")-600)<.01,"saved suite base contains modulation");p->setStateInformation(saved.getData(),int(saved.getSize()));requireStudio(p->modulationDepthFor("INFINITY:MACRO:0","SS_S1_fHz").isNotEmpty(),"FX modulation route lost on recall");
 put(*p,"SS_S1_fHz",16000);put(*p,depth.toRawUTF8(),.4f);for(int slot=0;slot<16;++slot)p->assignFlexibleSource(1,slot,-1);requireStudio(p->dropModulation("INFINITY:MACRO:1","SS_S1_fHz"),"second FX macro assignment failed");put(*p,p->modulationDepthFor("INFINITY:MACRO:1","SS_S1_fHz").toRawUTF8(),-.3f);put(*p,"freeMacro0",1);put(*p,"freeMacro1",1);soundStudio(*p);auto* fxParameter=p->state.getParameter("SS_S1_fHz");const float combined=fxParameter->convertFrom0to1(juce::jlimit(0.f,1.f,fxParameter->convertTo0to1(16000)+.1f));requireStudio(std::abs(p->effectiveParameter("SS_S1_fHz")-combined)<.02f,"FX inspector differs from summed audio modulation near range limit");
 p->suiteFx().reset();auto* globalOffset=p->suiteFx().modulationOffset("SS_Input");requireStudio(globalOffset,"global FX modulation binding missing");globalOffset->store(.2f);requireStudio(p->suiteFx().hasContent(),"global modulation does not activate an empty rack");p->suiteFx().reset();std::cerr << "MAC_DIAG global reset: offset=" << std::hexfloat << globalOffset->load() << " input=" << p->state.getRawParameterValue("SS_Input")->load() << " output=" << p->state.getRawParameterValue("SS_Output")->load() << " wet=" << p->state.getRawParameterValue("SS_Wet")->load() << " active=" << p->suiteFx().hasContent() << std::defaultfloat << std::endl;requireStudio(globalOffset->load()==0&&!p->suiteFx().hasContent(),"rack reset retains global modulation");juce::MemoryBlock emptyRack;p->suiteFx().save(emptyRack);globalOffset->store(.2f);requireStudio(p->suiteFx().restore(emptyRack)&&globalOffset->load()==0,"rack recall retains global modulation");
 requireStudio(p->importSample(folder.getChildFile("A.wav"),true).wasOk(),"reference sample import");put(*p,"sampleRoot",57);put(*p,"sampleGain",-12);put(*p,"macro1",1);put(*p,"reverbEnabled",1);put(*p,"reverb",.5);const float gain=value(*p,"sampleGain");p->assignFlexibleSource(1,0,p->flexibleTargetIndex("sampleRoot"));put(*p,"freeMacroDepth1_0",.1f);put(*p,"freeMacro1",1);p->auditionOriginalSample(true);requireStudio(std::abs(p->effectiveParameter("sampleRoot")-57)<.01f,"original audition retains a processing macro pitch offset");const auto originalAudio=soundStudio(*p);float originalPeak=0;for(auto x:originalAudio)originalPeak=std::max(originalPeak,std::abs(x));requireStudio(originalPeak>.22f&&originalPeak<.28f,"original audition is not unity-level sample playback");p->getStateInformation(saved);xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));requireStudio(std::abs(value(*p,"sampleGain")-gain)<.001f&&xml->getChildByAttribute("id","reverb")->getDoubleAttribute("value")>.49,"original audition modifies saved settings");p->auditionOriginalSample(false);requireStudio(!p->auditioningOriginalSample(),"reference audition cannot return to processed");
 p->assignFlexibleSource(3,0,p->flexibleTargetIndex("cutoff"));put(*p,"lfoFlexDepth0_0",.3f);put(*p,"lfoFlexPolarity0_0",1);put(*p,SpaceInfinityProcessor::lfoParameterId(0,"Enabled").toRawUTF8(),0);soundStudio(*p);requireStudio(std::abs(p->effectiveParameter("cutoff")-value(*p,"cutoff"))<.01f,"disabled bipolar LFO still modulates a destination");
 put(*p,"source",0);auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());for(auto size:{juce::Point<int>{840,540},juce::Point<int>{1000,640},juce::Point<int>{1280,760}}){editor->setSize(size.x,size.y);for(auto* child:editor->getChildren())if(child->isVisible()&&!dynamic_cast<juce::CallOutBox*>(child))requireStudio(editor->getLocalBounds().contains(editor->getLocalArea(child,child->getLocalBounds())),"scaled main control escapes editor");requireStudio(editor->createComponentSnapshot(editor->getLocalBounds()).isValid(),"scaled editor render failed");if(size.x==840)capture(*editor,"Compact-840x540");}
 // A common modulation row and horizontal performance strip establish hierarchy.
 auto* ampPane=findStudio(*editor,"Amp envelope editor");auto* lfoOne=findStudio(*editor,"LFO 1 editor");auto* lfoTwo=findStudio(*editor,"LFO 2 editor");
 requireStudio(ampPane&&lfoOne&&lfoTwo,"modulation row panels missing");
 auto ampArea=editor->getLocalArea(ampPane,ampPane->getLocalBounds()),oneArea=editor->getLocalArea(lfoOne,lfoOne->getLocalBounds()),twoArea=editor->getLocalArea(lfoTwo,lfoTwo->getLocalBounds());
 requireStudio(std::abs(ampArea.getWidth()-oneArea.getWidth())<3&&std::abs(oneArea.getWidth()-twoArea.getWidth())<3&&ampArea.getY()==oneArea.getY()&&oneArea.getY()==twoArea.getY(),"modulation row lacks shared proportions");
 auto* filterPane=findStudio(*editor,"Filter envelope editor");auto* envelopeDepth=dynamic_cast<juce::Slider*>(findStudio(*editor,"Filter AMOUNT"));
 requireStudio(filterPane&&envelopeDepth,"filter envelope/depth missing");
 const auto filterArea=editor->getLocalArea(filterPane,filterPane->getLocalBounds());
 requireStudio(std::abs(filterArea.getWidth()-ampArea.getWidth())<3&&filterArea.getY()==ampArea.getY()&&filterArea.getHeight()==ampArea.getHeight(),"filter envelope is wider than the shared modulation grid");
 // Global output belongs outside the filter and retains its position on every page.
 auto* output=findStudio(*editor,"OUTPUT");auto* balance=findStudio(*editor,"A/B BALANCE");
 auto* melt=findStudio(*editor,"Oscillator melt");auto* filter=findStudio(*editor,"Main filter response");
 requireStudio(output&&balance&&melt&&filter,"main signal controls missing");
 auto* ampGraph=findStudio(*editor,"Amp envelope graph");auto* filterGraph=findStudio(*editor,"Filter envelope graph");auto* lfoGraph=findStudio(*editor,"LFO 1 curve");auto* lfoGraphTwo=findStudio(*editor,"LFO 2 curve");
 requireStudio(ampGraph&&filterGraph&&lfoGraph&&lfoGraphTwo,"main modulation graphs missing");
 requireStudio(ampGraph->getHeight()==filterGraph->getHeight()&&ampGraph->getHeight()==lfoGraph->getHeight()&&ampGraph->getHeight()==lfoGraphTwo->getHeight(),"main envelope and LFO graphs have unequal heights");
 for(auto* graph:{ampGraph,filterGraph,lfoGraph,lfoGraphTwo})requireStudio(graph->getWidth()>=graph->getParentComponent()->getWidth()-14,"modulation graph leaves barren side margins");
 // The main response now shares its filter row with a dedicated context knob
 // (velocity, vowel or morph). It is intentionally not the size of an ADSR graph.
 auto* tone=findStudio(*editor,"Filter shape and expression");auto* responsePlot=findStudio(*filter,"Filter response editor");
 requireStudio(tone&&responsePlot&&tone->isVisible()&&responsePlot->isVisible(),"main response/shape pair missing");
 requireStudio(filter->getWidth()>=240&&filter->getHeight()>=90&&filter->getWidth()>filter->getHeight()*2,
               "main filter response no longer has a usable wide plot");
 requireStudio(tone->getWidth()>=100&&tone->getHeight()>=70&&filter->getLocalBounds().contains(responsePlot->getBounds()),
               "filter shape or response plot is cramped/out of bounds");
 const auto depthArea=editor->getLocalArea(envelopeDepth,envelopeDepth->getLocalBounds()),responseArea=editor->getLocalArea(filter,filter->getLocalBounds());
 const auto toneArea=editor->getLocalArea(tone,tone->getLocalBounds());
 requireStudio(responseArea.getRight()<=toneArea.getX()&&toneArea.getX()-responseArea.getRight()<=12
               &&std::abs(toneArea.getCentreY()-responseArea.getCentreY())<=4
               &&toneArea.getBottom()<filterArea.getY()&&editor->getLocalBounds().contains(responseArea.getUnion(toneArea)),
               "filter response and context shape control no longer share a non-overlapping row");
 requireStudio(depthArea.getY()>responseArea.getBottom()&&depthArea.getBottom()<filterArea.getY()&&depthArea.getX()>=responseArea.getX()&&depthArea.getCentreX()<responseArea.getRight(),"envelope depth is not grouped with filter tone controls");
 envelopeDepth->setValue(2.25,juce::sendNotificationSync);requireStudio(std::abs(value(*p,"filterEnvAmount")-2.25f)<.001f,"relocated envelope depth lost its parameter binding");

 const auto outputArea=editor->getLocalArea(output,output->getLocalBounds());
 auto* stereoMeter=findStudio(*editor,"Master stereo output meters");requireStudio(stereoMeter,"master stereo meters missing");const auto stereoArea=editor->getLocalArea(stereoMeter,stereoMeter->getLocalBounds());
 requireStudio(stereoArea.getX()>=outputArea.getRight()&&std::abs(stereoArea.getCentreY()-outputArea.getCentreY())<3,"L/R meters are not beside master slider");
 requireStudio(outputArea.getBottom()<editor->getLocalArea(filter,filter->getLocalBounds()).getY(),"master output remains inside filter controls");
 const auto balanceArea=editor->getLocalArea(balance,balance->getLocalBounds()),meltArea=editor->getLocalArea(melt,melt->getLocalBounds());
 requireStudio(std::abs(balanceArea.getY()-meltArea.getY())<3&&balanceArea.getRight()<=meltArea.getX(),"oscillator balance is not grouped beside Melt");
 editor->setVisible(true);auto* balanceHit=editor->getComponentAt(balanceArea.getCentre());requireStudio(balanceHit==balance||balance->isParentOf(balanceHit),"oscillator balance is covered by the modulation workbench");
 for(const auto* page:{"FX","GATE","ARP","MAIN"}){for(auto* child:editor->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))if(button->getButtonText()==page){button->onClick();break;}
     requireStudio(output->isVisible()&&editor->getLocalArea(output,output->getLocalBounds())==outputArea,"master output moves or disappears across pages");requireStudio(stereoMeter->isVisible()&&editor->getLocalArea(stereoMeter,stereoMeter->getLocalBounds())==stereoArea,"L/R meters move or disappear across pages");}
 for(const auto* page:{"FX","GATE","ARP","MAIN"}){for(auto* child:editor->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))if(button->getButtonText()==page){button->onClick();break;}requireStudio(envelopeDepth->isVisible()==(juce::String(page)=="MAIN"),"relocated filter depth leaks across pages");}
 auto* sourceA=dynamic_cast<juce::ComboBox*>(findStudio(*editor,"Oscillator A source"));auto* sourceB=dynamic_cast<juce::ComboBox*>(findStudio(*editor,"Oscillator B source"));requireStudio(sourceA&&sourceB,"per-layer source selectors missing");
 requireStudio(sourceA->getY()>110&&sourceB->getY()==sourceA->getY()&&sourceB->getX()>sourceA->getRight(),"source selectors remain global or overlap");
 sourceA->setSelectedId(4,juce::sendNotificationSync);requireStudio(value(*p,"source")==3,"A source selector misses sample engine");sourceB->setSelectedId(1,juce::sendNotificationSync);requireStudio(value(*p,"sampleOscEnabled")>.5f&&findStudio(*editor,"Oscillator 2 gain")->isVisible(),"B wavetable choice fails to expose oscillator layer");sourceB->setSelectedId(2,juce::sendNotificationSync);requireStudio(value(*p,"sampleOscEnabled")<.5f&&value(*p,"source")==3,"B granular choice changes A source or fails routing");sourceA->setSelectedId(1,juce::sendNotificationSync);requireStudio(value(*p,"source")==0&&sourceB->getSelectedId()==1,"synth source does not restore B wavetable view");
 // Hidden filter shape controls are now available in context on MAIN.
 for(auto pair:{std::pair<int,const char*>{11,"Filter Vowel"},{14,"Filter Morph"},{0,"Filter Velocity"}}){put(*p,"characterFilterMode",float(pair.first>=7?pair.first-6:0));put(*p,"filterMode",0);auto* context=dynamic_cast<filterui::ToneControl*>(findStudio(*editor,"Filter shape and expression"));requireStudio(context,"filter shape control missing");context->refresh();auto* shape=dynamic_cast<juce::Slider*>(findStudio(*context,pair.second));requireStudio(shape&&shape->isEnabled(),"filter shape does not follow selected type");shape->setValue(pair.first==11?2.4:.4,juce::sendNotificationSync);const char* id=pair.first==11?"filterVowel":pair.first==14?"filterMorph":"filterVelocity";requireStudio(std::abs(value(*p,id)-(pair.first==11?2.4f:.4f))<.001f,"filter shape lost its binding");}
 for(auto name:{"Fit interface to screen","Inspect selected parameter modulation","Compare original preset","Open Sampler Assist"})requireStudio(findStudio(*editor,name),"new workflow control missing");
 {p->dropModulation("INFINITY:LFO:0","cutoff");ModulationInspector inspector(*p,"cutoff");inspector.setLookAndFeel(&editor->getLookAndFeel());requireStudio(inspector.createComponentSnapshot(inspector.getLocalBounds()).isValid(),"modulation inspector render failed");capture(inspector,"Modulation-Inspector");}
 {SampleAssistPanel assist(*p);assist.setLookAndFeel(&editor->getLookAndFeel());for(int i=0;i<30;++i){juce::Thread::sleep(10);juce::Timer::callPendingTimersSynchronously();}capture(assist,"Sampler-Assist");}
 {
  // Follow today's actual drag-and-drop contract: assignment does not force a
  // popup; the explicit MOD button opens the selected destination's inspector.
  juce::TextButton* fx=nullptr;for(auto* child:editor->getChildren())if(auto* b=dynamic_cast<juce::TextButton*>(child);b&&b->getButtonText()=="FX"){fx=b;break;}
  requireStudio(fx&&bool(fx->onClick),"FX navigation missing");fx->onClick();p->suiteFx().reset();p->suiteFx().addEffect(0);
  for(int tick=0;tick<4;++tick){juce::Thread::sleep(90);juce::Timer::callPendingTimersSynchronously();}
  auto* view=findStudio(*editor,"SpaceStack native effects suite");requireStudio(view&&view->isVisible(),"embedded FX editor missing");
  const auto findControl=[&](auto&& self,juce::Component& c)->juce::Component*{
   if(c.getProperties()["spaceStackParameterId"].toString()=="S1_fHz"&&c.isVisible())return &c;
   for(auto* child:c.getChildren())if(child->isVisible())if(auto* match=self(self,*child))return match;return nullptr;
  };
  auto* control=findControl(findControl,*view);requireStudio(control,"embedded filter knob binding missing");
  auto* drop=dynamic_cast<juce::DragAndDropTarget*>(control);requireStudio(drop,"embedded knob has no drag target");
  juce::DragAndDropTarget::SourceDetails source{juce::var("INFINITY:LFO:1"),editor.get(),{10,10}};
  const float baseCut=value(*p,"SS_S1_fHz");
  for(int slot=0;slot<16;++slot)p->assignFlexibleSource(4,slot,-1);
  requireStudio(p->modulationDepthFor("INFINITY:LFO:1","SS_S1_fHz").isEmpty(),"FX UI fixture inherited its LFO route");
  requireStudio(drop->isInterestedInDragSource(source),"embedded knob rejects LFO drag");drop->itemDropped(source);
  soundStudio(*p);requireStudio(p->modulationDepthFor("INFINITY:LFO:1","SS_S1_fHz").isNotEmpty()&&value(*p,"SS_S1_fHz")==baseCut,
                                "embedded knob drag did not assign or changed the base");
  requireStudio(findStudio(*editor,"Modulation inspector")==nullptr,"FX drop unexpectedly opened a popup");
  requireStudio(editor->getTopLevelComponent()->getProperties()["inspectedParameter"].toString()=="SS_S1_fHz",
                "FX drop did not select its actual parameter for inspection");
  auto* mod=dynamic_cast<juce::Button*>(findStudio(*editor,"Inspect selected parameter modulation"));
  requireStudio(mod&&bool(mod->onClick),"FX MOD inspector button missing");mod->onClick();
  auto* inspector=findStudio(*editor,"Modulation inspector");requireStudio(inspector,"explicit FX MOD action did not open its inspector");
  auto* owner=inspector->findParentComponentOfClass<juce::CallOutBox>();
  requireStudio(owner&&owner->getParentComponent()==editor.get()&&owner->isAlwaysOnTop(),"FX inspector is not above the rack");
  capture(*inspector,"FX-Modulation-Inspector");
 }

 editor.reset();p.reset();folder.deleteRecursively();std::cout<<"Studio workflow: pitch/loop analysis, stale-result guard, original audition, full-preset compare/save/keep, audible suite modulation/base preservation/recall and compact UI passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Studio workflow: "<<e.what()<<'\n';return 134;}}

#include "../Source/PluginEditor.h"
#include "../Source/StudioRack.h"
#include "HostParameterInventory.h"
#include <iostream>
#include <stdexcept>
namespace {
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void set(SpaceInfinityProcessor& p,const juce::String& id,float value){auto* a=p.state.getParameter(id);require(a,"missing parameter");a->setValueNotifyingHost(a->convertTo0to1(value));}
juce::Component* find(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* found=find(*child,name))return found;return nullptr;}
juce::Button* button(juce::Component& c,const juce::String& text){if(auto* b=dynamic_cast<juce::Button*>(&c))if(b->getButtonText()==text)return b;for(auto* child:c.getChildren())if(auto* b=button(*child,text))return b;return nullptr;}
void capture(juce::Component& c,const juce::File& f){f.getParentDirectory().createDirectory();f.deleteFile();auto stream=f.createOutputStream();require(stream!=nullptr,"screenshot stream");require(juce::PNGImageFormat{}.writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),*stream),"screenshot encoding");}
}
int runSpaceStackSmoke(const juce::File& legacy,const juce::File& pictures){try{
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinitySuiteTest",{},false);
 auto p=std::make_unique<SpaceInfinityProcessor>(folder);auto inventory=juce::JSON::parse(legacy);auto* rows=inventory["parameters"].getArray();require(rows&&rows->size()==1248,"legacy inventory missing");
 hostinventory::verify(*p);const int suiteEnd=1248+p->suiteFx().parameterCount();
 // Signature was the final 0.9.25 ID. 0.9.26 appends voice extensions after it;
 // preserve its released index and verify the new final ID without reordering automation.
 const auto* signature=dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters()[suiteEnd+33]);
 require(signature&&signature->paramID=="signatureVoicing","released signature host ID moved");
 const auto* last=dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters().getLast());
 require(last&&last->paramID=="bodyDensity","0.9.26 body density host ID must be appended");
 for(int i=0;i<1248;++i){auto* a=dynamic_cast<juce::RangedAudioParameter*>(p->getParameters()[i]);const auto& row=rows->getReference(i);require(a&&a->paramID==row["id"].toString(),"legacy parameter order changed");require(a->getName(120)==row["name"].toString(),"legacy host name changed");for(const auto& field:{juce::String("minimum"),juce::String("maximum"),juce::String("host_default")}){float actual=field=="minimum"?a->convertFrom0to1(0):field=="maximum"?a->convertFrom0to1(1):a->convertFrom0to1(a->getDefaultValue());require(std::abs(actual-float(row[juce::Identifier(field)]))<1e-5f,"legacy parameter range/default changed");}}
 for(int i=1248;i<suiteEnd;++i)require(dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters()[i])->paramID.startsWith("SS_"),"suite host prefix missing");
 const char* arpIds[]{"tranceArpEnabled","tranceArpPreset","tranceArpLatch","tranceArpClock","tranceArpSwing","tranceArpSeed","tranceArpVariation","tranceArpNoteMode","tranceArpCustom"};for(int i=0;i<9;++i)require(dynamic_cast<juce::AudioProcessorParameterWithID*>(p->getParameters()[suiteEnd+i])->paramID==arpIds[i],"arp tail moved legacy/suite host mappings");
 std::cout<<"Preserved 1248 legacy mappings; added "<<p->suiteFx().parameterCount()<<" original suite parameters\n";
 // Parent host automation must reach the child globals, not just round-trip in XML.
 {p->suiteFx().reset();set(*p,"SS_Input",6);p->suiteFx().prepare(48000,128);p->suiteFx().beginBlock(nullptr);juce::AudioBuffer<float> b(2,128),key(2,128);key.clear();juce::MidiBuffer midi;
 for(int block=0;block<200;++block){for(int c=0;c<2;++c)for(int n=0;n<128;++n)b.setSample(c,n,.1f);p->suiteFx().process(b,key,midi,0);}
 require(std::abs(b.getSample(0,127)-.1f*juce::Decibels::decibelsToGain(6.f))<1e-5,"host input automation does not reach suite DSP");p->suiteFx().reset();}
 juce::String direct;auto result=p->suiteFx().verifyDirectSource(direct);std::cout<<direct;require(result.wasOk(),result.getErrorMessage().toRawUTF8());
 std::cerr << "MAC_DIAG rack reset: input=" << std::hexfloat << p->state.getRawParameterValue("SS_Input")->load() << " output=" << p->state.getRawParameterValue("SS_Output")->load() << " wet=" << p->state.getRawParameterValue("SS_Wet")->load() << " active=" << p->suiteProcessing() << std::defaultfloat << std::endl;require(!p->suiteProcessing(),"reset suite remains active");p->prepareToPlay(48000,128);const int baseline=p->getLatencySamples();
 p->suiteFx().addEffect(0);p->suiteFx().addEffect(3);set(*p,"SS_S2_fx3p7",71);p->suiteFx().addEffect(3,1);
 auto order=p->suiteFx().order();require(order.size()==3&&order[1].first==1&&order[2].first==2,"duplicate placement");require(std::abs(p->state.getRawParameterValue("SS_S3_fx3p7")->load()-71)<1e-5,"duplicated control not mirrored to host");
 p->suiteFx().moveEffect(0,2);order=p->suiteFx().order();require(order[2].first==0,"DSP order did not move stable slot");p->syncSuiteLatency();require(p->getLatencySamples()==baseline+31+64,"suite latency missing");
 juce::MemoryBlock saved;p->getStateInformation(saved);auto q=std::make_unique<SpaceInfinityProcessor>(folder.getSiblingFile(folder.getFileName()+"Recall"));q->setStateInformation(saved.getData(),int(saved.getSize()));require(q->suiteFx().order()==order,"session lost rack order");require(std::abs(q->state.getRawParameterValue("SS_S2_fx3p7")->load()-71)<1e-5,"session lost suite parameters");
 q->suiteFx().removeEffect(1);require(q->suiteFx().order().size()==2,"remove failed");q->setStateInformation(saved.getData(),int(saved.getSize()));require(q->suiteFx().order()==order,"recall after edits failed");
 // A project from before the integration has no suite metadata or SS_ parameters.
 auto xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));require(xml!=nullptr,"saved native XML");xml->removeAttribute("spaceStackRack");for(auto* child=xml->getFirstChildElement();child;){auto* next=child->getNextElement();if(child->getStringAttribute("id").startsWith("SS_"))xml->removeChildElement(child,true);child=next;}
 juce::MemoryBlock old;juce::AudioProcessor::copyXmlToBinary(*xml,old);q->setStateInformation(old.getData(),int(old.getSize()));require(q->suiteFx().order().empty()&&!q->suiteProcessing(),"legacy recall leaves suite enabled");
 {juce::AudioBuffer<float> b(2,128),key(2,128);b.clear();key.clear();b.setSample(0,17,.1234567f);juce::MidiBuffer midi;q->suiteFx().prepare(48000,128);q->suiteFx().process(b,key,midi,0);require(b.getSample(0,17)==.1234567f&&b.getSample(0,18)==0,"empty suite changes dry audio");}
 // The embedded processor consumes a private MIDI copy; the instrument's note
 // readout and later timestamped notes must survive native 64-sample chunks.
 q->suiteFx().addEffect(5);set(*q,"gain",0);q->prepareToPlay(48000,128);juce::AudioBuffer<float> muted(2,128);juce::MidiBuffer notes;notes.addEvent(juce::MidiMessage::noteOn(1,60,1.f),0);notes.addEvent(juce::MidiMessage::noteOn(1,64,1.f),70);notes.addEvent(juce::MidiMessage::noteOff(1,60),127);q->processBlock(muted,notes);require(q->generatedNotes().getNumEvents()==3,"suite consumes synth MIDI readout");for(int block=0;block<100;++block){notes.clear();q->processBlock(muted,notes);}require(muted.getMagnitude(0,128)<1e-7,"master mute does not silence suite output");
 // The original 16-slot capacity and all 15 available modules remain intact.
 q->suiteFx().reset();for(int i=0;i<16;++i)q->suiteFx().addEffect(i%15);require(q->suiteFx().order().size()==16,"16-slot capacity reduced");q->suiteFx().addEffect(0);require(q->suiteFx().order().size()==16,"rack exceeds source capacity");
 p->suiteFx().reset();for(int factory=0;factory<12;++factory){require(p->suiteFx().loadFactory(factory),"original factory chain unavailable");require(!p->suiteFx().order().empty(),"factory chain is empty");}require(p->suiteFx().loadFactory(0),"preview factory chain");
 auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());editor->setSize(1440,940);
 auto* fx=button(*editor,"FX");require(fx&&bool(fx->onClick),"FX navigation");fx->onClick();
 // Exercise the current embedded delay, not the retired legacy effect UI.
 {p->suiteFx().reset();p->suiteFx().addEffect(9);
  for(int tick=0;tick<4;++tick){juce::Thread::sleep(90);juce::Timer::callPendingTimersSynchronously();}
  const auto control=[&](auto&& self,juce::Component& root,const char* key)->juce::Component*{
   if(root.getProperties()["spaceStackParameterId"].toString()==key&&root.isVisible())return &root;
   for(auto* child:root.getChildren())if(child->isVisible())if(auto* c=self(self,*child,key))return c;return nullptr;
  };
  auto* delay=dynamic_cast<juce::Slider*>(control(control,*editor,"S1_fx9p2"));
  auto* target=dynamic_cast<juce::DragAndDropTarget*>(delay);require(delay&&target,"actual new delay time modulation control missing");
  auto* sync=dynamic_cast<juce::ComboBox*>(control(control,*editor,"S1_fx9p4"));require(sync,"actual new delay left sync selector missing");
  const juce::String id="SS_S1_fx9p2";const float base=p->state.getRawParameterValue(id)->load();
  const juce::DragAndDropTarget::SourceDetails lfo("INFINITY:LFO:0",editor.get(),{}),macro("INFINITY:MACRO:0",editor.get(),{});
  // Isolate this route test from modulation state carried by previous fixtures.
  for(int slot=0;slot<16;++slot){p->assignFlexibleSource(0,slot,-1);p->assignFlexibleSource(3,slot,-1);}
  require(p->modulationDepthFor("INFINITY:LFO:0",id).isEmpty()&&p->modulationDepthFor("INFINITY:MACRO:0",id).isEmpty(),
          "delay fixture inherited modulation routes");
  // The default is tempo-synced: the millisecond knob is deliberately inactive.
  // Test the gate, then use the real selector to enable the free-time DSP path.
  require(p->state.getRawParameterValue("SS_S1_fx9p4")->load()==5&&sync->getSelectedItemIndex()==5,
          "new delay left sync initial state did not reach embedded control");
  require(!delay->isEnabled()&&!target->isInterestedInDragSource(lfo)&&!target->isInterestedInDragSource(macro),
          "synced delay must not accept an inactive millisecond modulation target");
  sync->setSelectedItemIndex(0,juce::sendNotificationSync);
  for(int tick=0;tick<4;++tick){juce::Thread::sleep(90);juce::Timer::callPendingTimersSynchronously();}
  require(p->state.getRawParameterValue("SS_S1_fx9p4")->load()==0&&delay->isEnabled(),
          "choosing Free did not enable the left delay millisecond control");
  require(p->state.getRawParameterValue(id)->load()==base,"switching delay sync mode changed free-time base");
  for(const auto& drag:{lfo,macro}){require(target->isInterestedInDragSource(drag),"free delay must accept LFO and macro");target->itemDropped(drag);require(p->modulationDepthFor(drag.description.toString(),id).isNotEmpty(),"embedded delay lost modulation route");}
  const auto amount=p->modulationDepthFor("INFINITY:MACRO:0",id);set(*p,amount,.1f);const auto first=p->modulationDepthFor("INFINITY:LFO:0",id);set(*p,first,.2f);
  const auto at=delay->getLocalBounds().toFloat().getCentre();const auto to=delay->getLocalPoint(nullptr,delay->localPointToGlobal(at)+juce::Point<float>(0,-35));
  const int flags=juce::ModifierKeys::leftButtonModifier|juce::ModifierKeys::altModifier;
  const auto event=[&](juce::Point<float> pos,bool dragged,bool fine=false){auto now=juce::Time::getCurrentTime();return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),pos,juce::ModifierKeys(flags|(fine?juce::ModifierKeys::shiftModifier:0)),1,0,0,0,0,delay,delay,now,at,now,1,dragged);};
  delay->mouseDown(event(at,false));delay->mouseDrag(event(to,true));delay->mouseUp(event(to,true));
  require(p->state.getRawParameterValue(amount)->load()>.1f&&std::abs(p->state.getRawParameterValue(first)->load()-.2f)<.0001f&&p->state.getRawParameterValue(id)->load()==base,"embedded depth drag edits selected route only");
  editor->getTopLevelComponent()->getProperties().set("selectedModSource","INFINITY:LFO:0");
  juce::String polarity;for(int slot=0;slot<16;++slot)if(p->flexibleDepthId(3,slot)==first)polarity=SpaceInfinityProcessor::modulationPolarityId(3,slot);
  require(polarity.isNotEmpty(),"embedded LFO polarity parameter missing");set(*p,polarity,0);
  delay->mouseDown(event(at,false,true));delay->mouseUp(event(at,false,true));
  require(p->state.getRawParameterValue(polarity)->load()==1&&std::abs(p->state.getRawParameterValue(first)->load()-.2f)<.0001f&&p->state.getRawParameterValue(id)->load()==base,"FX Shift-Alt-click toggles polarity only");
  delay->mouseDown(event(at,false,true));delay->mouseDrag(event(to,true,true));delay->mouseUp(event(to,true,true));
  require(p->state.getRawParameterValue(polarity)->load()==1&&p->state.getRawParameterValue(first)->load()>.2f&&p->state.getRawParameterValue(id)->load()==base,"FX fine depth drag preserves polarity and base");
  delay->mouseDown(event(at,false,true));delay->mouseUp(event(at,false,true));
  require(p->state.getRawParameterValue(polarity)->load()==0,"FX second polarity click restores original direction");
  auto* mod=dynamic_cast<juce::Button*>(find(*editor,"Inspect selected parameter modulation"));require(mod&&bool(mod->onClick),"MOD inspector missing");mod->onClick();
  auto* inspector=find(*editor,"Modulation inspector");require(inspector,"new delay inspector absent");auto* owner=inspector->findParentComponentOfClass<juce::CallOutBox>();
  require(owner&&owner->getParentComponent()==editor.get()&&owner->isAlwaysOnTop(),"delay inspector must be above rack");
  if(pictures!=juce::File{})capture(*editor,pictures.getChildFile("FX-Delay-Modulation.png"));
  auto* main=button(*editor,"MAIN");require(main&&bool(main->onClick),"main navigation missing");main->onClick();require(find(*editor,"Modulation inspector")==nullptr,"FX inspector survives page change");fx->onClick();}


 auto* suite=find(*editor,"SpaceStack native effects suite");require(suite,"actual source editor absent");
 for(int w:{1000,1280,1440}){editor->setSize(w,940);editor->resized();require(suite->getWidth()>100&&suite->getHeight()>100,"embedded rack has unusable bounds");}
 editor->setSize(1440,940);p->suiteFx().reset();for(int type:{3,9,10,14,6})p->suiteFx().addEffect(type);
 for(int tick=0;tick<3;++tick){juce::Thread::sleep(90);juce::Timer::callPendingTimersSynchronously();}
 auto* port=dynamic_cast<juce::Viewport*>(suite->getChildComponent(0));require(port&&port->getViewedComponent(),"embedded canvas absent");auto* embedded=port->getViewedComponent()->getChildComponent(0);require(embedded&&embedded->getBoundsInParent().getHeight()>=suite->getHeight()-3,"preset reset shrinks embedded rack");
 if(pictures!=juce::File{}){capture(*suite,pictures.getChildFile("SpaceStack-Modules.png"));require(p->suiteFx().loadFactory(0),"preview factory recall");for(int tick=0;tick<3;++tick){juce::Thread::sleep(90);juce::Timer::callPendingTimersSynchronously();}capture(*suite,pictures.getChildFile("SpaceStack-Factory.png"));capture(*editor,pictures.getChildFile("Infinity-SpaceStack.png"));}
 std::cout<<"PASS: direct source audio, host parameters, duplicate/reorder/remove, 16 slots, factory chain, session recall, legacy reset, latency and embedded editor\n";editor.reset();q.reset();p.reset();folder.deleteRecursively();return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL SpaceStack: "<<e.what()<<'\n';return 131;}}

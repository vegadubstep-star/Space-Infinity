#include "SpaceStackFx.h"
#include "StableNeutralRange.h"
#include <SpaceStackIR.h>
#include "InstrumentFonts.h"
#include "PrecisionSlider.h"
#include "ModulationPrecision.h"
#include "ModulationAffordance.h"
#include "HelpTooltipWindow.h"
#include "TimingReadout.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstring>
#include <map>
#include <memory>
#include <numeric>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>
#define INFINITY_EMBEDDED_SUITE 1
namespace infinity_space_stack {
#include "SpaceStack/Plugin.cpp"
}
#undef INFINITY_EMBEDDED_SUITE
#include "../Tests/SpaceStackVisualCapture.h"
#include "PluginProcessor.h"
#include "ModulationInspector.h"
#include "PopupScope.h"
std::unique_ptr<juce::LookAndFeel_V4> SpaceStackFx::createHardwareSkin(){return std::make_unique<infinity_space_stack::Hardware>();}
juce::Font SpaceStackFx::hardwareFont(float h,float tracking,bool bold){return infinity_space_stack::Hardware::type(h,tracking,bold);}
void SpaceStackFx::paintHardwarePanel(juce::Graphics& g,juce::Rectangle<float> r){infinity_space_stack::Hardware::panel(g,juce::roundToInt(r.getX()),juce::roundToInt(r.getY()),juce::roundToInt(r.getWidth()),juce::roundToInt(r.getHeight()),0xff292c30,0xff181a1d);}
void SpaceStackFx::paintHardwareDisplay(juce::Graphics& g,juce::Rectangle<float> r){infinity_space_stack::Hardware::glass(g,r.getX(),r.getY(),r.getWidth(),r.getHeight());}
void SpaceStackFx::paintHardwareTexture(juce::Graphics& g,juce::Rectangle<float> r,float amount){juce::SharedResourcePointer<infinity_space_stack::Hardware::Textures> textures;juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(r.toNearestInt());g.setTiledImageFill(textures->grain,0,0,juce::jlimit(0.f,1.f,amount*40));g.fillRect(r);}
void SpaceStackFx::paintHardwareCarbon(juce::Graphics& g,juce::Rectangle<float> r){juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::translation(r.getX(),r.getY()));infinity_space_stack::Hardware::carbon(g,0,juce::roundToInt(r.getWidth()),juce::roundToInt(r.getHeight()));}
namespace {
class ParameterMirror final:private juce::AudioProcessorParameter::Listener {
    juce::RangedAudioParameter& outer;juce::RangedAudioParameter& inner;std::atomic_flag busy=ATOMIC_FLAG_INIT;
    void parameterValueChanged(int index,float v)override{
        if(busy.test_and_set())return;
        auto& target=index==outer.getParameterIndex()?inner:outer;
        if(std::abs(target.getValue()-v)>1e-7f)target.setValueNotifyingHost(v);
        busy.clear();
    }
    void parameterGestureChanged(int index,bool start)override{
        if(busy.test_and_set())return;
        auto& target=index==outer.getParameterIndex()?inner:outer;
        if(start)target.beginChangeGesture();else target.endChangeGesture();busy.clear();
    }
public:
    ParameterMirror(juce::RangedAudioParameter& a,juce::RangedAudioParameter& b):outer(a),inner(b){outer.addListener(this);inner.addListener(this);inner.setValueNotifyingHost(outer.getValue());}
    ~ParameterMirror()override{outer.removeListener(this);inner.removeListener(this);}
};
class SuiteClock final:public juce::AudioPlayHead {
public:
    juce::Optional<PositionInfo> base;double rate=48000;int offset=0;
    juce::Optional<PositionInfo> getPosition()const override{
        if(!base)return {};auto p=*base;
        if(auto v=p.getTimeInSamples())p.setTimeInSamples(*v+offset);
        if(auto v=p.getTimeInSeconds())p.setTimeInSeconds(*v+offset/rate);
        if(auto q=p.getPpqPosition()){const double bpm=p.getBpm().orFallback(120.0);p.setPpqPosition(*q+offset/rate*bpm/60);}
        return p;
    }
};
class EmbeddedSuiteView final:public juce::Component,private juce::Timer,public infinity_space_stack::EmbeddedModulationHost,public PopupHost {
    SpaceInfinityProcessor* native=nullptr;std::unique_ptr<ModulationInspector> inspector;std::unique_ptr<juce::CallOutBox> callout;
    // Target indices are immutable for the processor lifetime. Cache them on
    // the message thread instead of scanning every rack parameter on repaint.
    std::unordered_map<const juce::RangedAudioParameter*,int> destinationIndices;
    int targetIndex(juce::RangedAudioParameter& parameter){
        if(!native)return -1;
        const auto found=destinationIndices.find(&parameter);if(found!=destinationIndices.end())return found->second;
        const int target=native->flexibleTargetIndex("SS_"+parameter.paramID);destinationIndices.emplace(&parameter,target);return target;
    }
    static int selectedSource(const juce::String& description){
        if(description=="INFINITY:ENV:0")return 9;
        const int n=description.fromLastOccurrenceOf(":",false,false).getIntValue();
        if(n<0||n>(description.startsWith("INFINITY:MACRO:")?3:2))return -1;
        if(description.startsWith("INFINITY:MACRO:"))return n==3?10:n;
        if(description.startsWith("INFINITY:LFO:"))return n+3;
        if(description.startsWith("INFINITY:PERFORMANCE:"))return n+6;
        return -1;
    }
    infinity_space_stack::Editor editor;juce::Component canvas;juce::Viewport viewport;float fit=1;int lastW=0,lastH=0;
    void updateCanvas(){const int w=juce::roundToInt(editor.getWidth()*fit),h=juce::roundToInt(editor.getHeight()*fit);if(w!=lastW||h!=lastH){lastW=w;lastH=h;canvas.setSize(w,h);}}
    juce::Point<int> fittedSize()const{const float zoom=editor.r.uiZoom*.01f;return {juce::roundToInt(1188*zoom),juce::roundToInt(juce::jlimit(382.f,1100.f,getHeight()/fit/zoom)*zoom)};}
    void timerCallback()override{if(juce::Point<int>{editor.getWidth(),editor.getHeight()}!=fittedSize())resized();else updateCanvas();}
public:
    explicit EmbeddedSuiteView(infinity_space_stack::Rack& r,SpaceInfinityProcessor* p=nullptr):native(p),editor(r){editor.showBranding=false;setName("SpaceStack native effects suite");addAndMakeVisible(viewport);viewport.setViewedComponent(&canvas,false);canvas.addAndMakeVisible(editor);editor.setResizable(false,false);viewport.setScrollBarsShown(true,true);startTimerHz(15);}
    infinity_space_stack::Editor& sourceEditor(){return editor;}
    ~EmbeddedSuiteView()override{callout.reset();inspector.reset();stopTimer();viewport.setViewedComponent(nullptr,false);}
    void resized()override{viewport.setBounds(getLocalBounds());fit=float(juce::jmax(1,getWidth()-12))/1188;editor.syncLayout();editor.sizing=true;const auto size=fittedSize();editor.setSize(size.x,size.y);editor.sizing=false;editor.resized();editor.hint.setBounds(36,editor.logicalHeight()/2-21,1116,42);editor.setTransform(juce::AffineTransform::scale(fit));updateCanvas();}
    void dismissPopupsFor(juce::Component* keep)override{if(!keep||!inspector||(keep!=inspector.get()&&!inspector->isParentOf(keep))){callout.reset();inspector.reset();}}
    bool acceptsModulation(juce::RangedAudioParameter& p)override{return targetIndex(p)>=0;}
    void selectModulationTarget(juce::RangedAudioParameter& p)override{getTopLevelComponent()->getProperties().set("inspectedParameter","SS_"+p.paramID);}
    juce::RangedAudioParameter* activeModulationAmount(juce::RangedAudioParameter& p)override{
        const int target=targetIndex(p);if(target<0||!native->hasFlexibleModulationRoutes())return nullptr;
        const int preferred=selectedSource(getTopLevelComponent()->getProperties()["selectedModSource"].toString());
        const auto find=[&](int source)->juce::RangedAudioParameter*{
            for(int slot=0;slot<16;++slot)if(native->flexibleSourceTarget(source,slot)==target)
                return native->state.getParameter(native->flexibleDepthId(source,slot));
            return nullptr;
        };
        if(preferred>=0)if(auto* amount=find(preferred))return amount;
        for(int source=0;source<11;++source)if(source!=preferred)if(auto* amount=find(source))return amount;
        return nullptr;
    }
    bool dropModulation(const juce::String& source,juce::RangedAudioParameter& p,juce::Component& control)override{
        if(!native||!native->dropModulation(source,"SS_"+p.paramID))return false;
        getTopLevelComponent()->getProperties().set("selectedModSource",source);selectModulationTarget(p);
        dismissPopupsFor(nullptr);control.repaint();getTopLevelComponent()->repaint();return true;
    }
    void removeModulation(juce::RangedAudioParameter& p,juce::RangedAudioParameter& depth)override{
        if(!native)return;const int target=targetIndex(p);if(target<0)return;
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)
            if(native->flexibleSourceTarget(source,slot)==target&&native->flexibleDepthId(source,slot)==depth.paramID){
                native->assignFlexibleSource(source,slot,-1);getTopLevelComponent()->repaint();return;
            }
    }
    void toggleModulationPolarity(juce::RangedAudioParameter& p,juce::RangedAudioParameter& depth)override{
        if(!native)return;const int target=targetIndex(p);if(target<0)return;
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)
            if(native->flexibleSourceTarget(source,slot)==target&&native->flexibleDepthId(source,slot)==depth.paramID){
                const auto id=SpaceInfinityProcessor::modulationPolarityId(source,slot);
                if(id.isNotEmpty())if(auto* polarity=native->state.getParameter(id)){
                    const float next=polarity->convertFrom0to1(polarity->getValue())>.5f?0.f:1.f;
                    polarity->beginChangeGesture();polarity->setValueNotifyingHost(polarity->convertTo0to1(next));polarity->endChangeGesture();getTopLevelComponent()->repaint();
                }
                return;
            }
    }
    void inspectModulation(juce::RangedAudioParameter& p,juce::Component& control)override{if(!native)return;dismissPopupsFor(nullptr);if(auto* host=popupHostFor(getParentComponent()))if(host!=this)host->dismissPopupsFor(this);inspector=std::make_unique<ModulationInspector>(*native,"SS_"+p.paramID);auto* parent=dynamic_cast<juce::Component*>(popupHostFor(getParentComponent()));if(!parent)parent=this;callout=std::make_unique<juce::CallOutBox>(*inspector,parent->getLocalArea(&control,control.getLocalBounds()),parent);callout->setAlwaysOnTop(true);callout->toFront(false);callout->enterModalState(false,nullptr,false);}
    void visibilityChanged()override{if(!isShowing()){dismissPopupsFor(nullptr);juce::PopupMenu::dismissAllActiveMenus();}}
};
}
struct SpaceStackFx::Impl:private juce::AudioProcessorListener,private juce::AsyncUpdater {
    SpaceStackFx& owner;infinity_space_stack::Rack rack;SuiteClock clock;juce::AudioBuffer<float> work;std::vector<std::unique_ptr<ParameterMirror>> mirrors;juce::MemoryBlock blank;
    SpaceInfinityProcessor* native=nullptr;
    std::atomic<int> count{0};std::atomic<bool> content{false};
    void clearOffsets(){const auto clear=[](infinity_space_stack::State& state){for(auto& entry:state.audioCache)entry.second->offset.store(0,std::memory_order_relaxed);};clear(rack.globals);for(auto& slot:rack.slots)clear(slot->state);}
    void contentChanged(){if(count.load()>0||rack.input->load()!=0||rack.output->load()!=0||rack.wet->load()!=100||rack.protect->load()>.5f)content.store(true);}
    void audioProcessorParameterChanged(juce::AudioProcessor*,int,float)override{contentChanged();}
    void audioProcessorChanged(juce::AudioProcessor*,const juce::AudioProcessor::ChangeDetails&)override{count.store(rack.snapshot().count);contentChanged();triggerAsyncUpdate();}
    void handleAsyncUpdate()override{if(owner.onStructureChange)owner.onStructureChange();}
    explicit Impl(SpaceStackFx& o,juce::AudioProcessorValueTreeState& state):owner(o){
        for(auto* p:rack.getParameters())if(auto* inner=dynamic_cast<juce::RangedAudioParameter*>(p)){auto* outer=state.getParameter("SS_"+inner->paramID);jassert(outer);if(outer)mirrors.push_back(std::make_unique<ParameterMirror>(*outer,*inner));}
        rack.captureState(blank,true);rack.addListener(this);rack.setPlayHead(&clock);
        auto buses=rack.getBusesLayout();buses.inputBuses.set(1,juce::AudioChannelSet::stereo());rack.setBusesLayout(buses);
    }
    ~Impl()override{cancelPendingUpdate();rack.removeListener(this);mirrors.clear();rack.setPlayHead(nullptr);}
};
void SpaceStackFx::appendParameters(juce::AudioProcessorValueTreeState::ParameterLayout& p){infinity_space_stack::addLayout(p,"SS_");}
SpaceStackFx::SpaceStackFx(juce::AudioProcessorValueTreeState& p):impl(std::make_unique<Impl>(*this,p)){}
SpaceStackFx::~SpaceStackFx()=default;
void SpaceStackFx::prepare(double rate,int block){impl->clock.rate=rate;impl->work.setSize(4,juce::jmax(1,block));impl->rack.setRateAndBufferSizeDetails(rate,block);impl->rack.prepareToPlay(rate,block);}
void SpaceStackFx::beginBlock(juce::AudioPlayHead* head){impl->clock.base=head?head->getPosition():juce::Optional<juce::AudioPlayHead::PositionInfo>{};}
void SpaceStackFx::process(juce::AudioBuffer<float>& main,const juce::AudioBuffer<float>& side,juce::MidiBuffer& midi,int offset){
    if(!hasContent())return;const int n=main.getNumSamples();jassert(n<=impl->work.getNumSamples());
    impl->clock.offset=offset;
    for(int ch=0;ch<2;++ch){impl->work.copyFrom(ch,0,main,ch,0,n);impl->work.copyFrom(ch+2,0,side,ch,0,n);}
    float* channels[]{impl->work.getWritePointer(0),impl->work.getWritePointer(1),impl->work.getWritePointer(2),impl->work.getWritePointer(3)};juce::AudioBuffer<float> b(channels,4,n);const bool previous=infinity_space_stack::readingAudioModulation;infinity_space_stack::readingAudioModulation=true;impl->rack.processBlock(b,midi);infinity_space_stack::readingAudioModulation=previous;
    for(int ch=0;ch<2;++ch)main.copyFrom(ch,0,impl->work,ch,0,n);
}
bool SpaceStackFx::hasContent()const noexcept{return impl->content.load()||impl->rack.input->offset.load()!=0||impl->rack.output->offset.load()!=0||impl->rack.wet->offset.load()!=0;}
int SpaceStackFx::latency()const noexcept{return impl->rack.getLatencySamples();}
double SpaceStackFx::tail()const noexcept{return impl->rack.getTailLengthSeconds();}
int SpaceStackFx::parameterCount()const{return impl->rack.getParameters().size();}
void SpaceStackFx::reset(){impl->clearOffsets();impl->rack.restore(impl->blank.getData(),int(impl->blank.getSize()),false,true);impl->count.store(0);impl->content.store(false);impl->contentChanged();}
void SpaceStackFx::save(juce::MemoryBlock& b){juce::MemoryBlock raw;impl->rack.getStateInformation(raw);b.reset();juce::MemoryOutputStream out(b,false);{juce::GZIPCompressorOutputStream zip(out,6);zip.write(raw.getData(),raw.getSize());}}
bool SpaceStackFx::restore(const juce::MemoryBlock& b){if(!b.getSize()){reset();return true;}juce::MemoryInputStream in(b,false);juce::GZIPDecompressorInputStream zip(in);juce::MemoryOutputStream raw;const auto bytes=raw.writeFromInputStream(zip,512*1024*1024+1);if(bytes<=0||bytes>512*1024*1024){reset();return false;}impl->clearOffsets();const auto before=impl->rack.revision.load();impl->rack.setStateInformation(raw.getData(),int(raw.getDataSize()));impl->count.store(impl->rack.snapshot().count);impl->content.store(false);impl->contentChanged();if(before==impl->rack.revision.load()){reset();return false;}return true;}
std::unique_ptr<juce::Component> SpaceStackFx::createView(){
    auto view=std::make_unique<EmbeddedSuiteView>(impl->rack,impl->native);
    view->sourceEditor().embeddedRack=true;
    return view;
}
void SpaceStackFx::addEffect(int type,int duplicateSlot){impl->rack.add(type,duplicateSlot);}
void SpaceStackFx::setPresetImpulse(int slot,const juce::MemoryBlock& bytes,const juce::String& name){
    const juce::ScopedLock edit(impl->rack.edit);
    const auto layout=impl->rack.snapshot();
    if(slot<0||slot>=infinity_space_stack::Order::capacity||layout.index(slot)<0||layout.kind[slot]!=2)return;
    juce::ValueTree state("Slot");
    state.setProperty("irName",name,nullptr);
    state.setProperty("irData",bytes.toBase64Encoding(),nullptr);
    impl->rack.slots[size_t(slot)]->conv.restore(state);
}
void SpaceStackFx::moveEffect(int slot,int position){impl->rack.move(slot,position);}
void SpaceStackFx::removeEffect(int slot){impl->rack.remove(slot);}
std::vector<std::pair<int,int>> SpaceStackFx::order()const{std::vector<std::pair<int,int>> out;impl->rack.snapshot().each([&](int id,int kind){out.emplace_back(id,kind);});return out;}
bool SpaceStackFx::loadFactory(int i){return impl->rack.loadFactory(i);}
juce::StringArray SpaceStackFx::effectNames()const{return infinity_space_stack::effects;}
juce::Result SpaceStackFx::exportVisualFrames(const juce::File& out,const juce::File& referenceStates){reset();prepare(48000,128);auto view=std::make_unique<EmbeddedSuiteView>(impl->rack);view->setSize(1200,720);auto result=captureSpaceStackVisuals(impl->rack,view->sourceEditor(),out,referenceStates);view.reset();reset();return result;}

juce::Result SpaceStackFx::verifyDirectSource(juce::String& details){
    using namespace infinity_space_stack;
    const int frames=128;double largest=0;
    auto reference=std::make_unique<Rack>();auto buses=reference->getBusesLayout();buses.inputBuses.set(1,juce::AudioChannelSet::stereo());reference->setBusesLayout(buses);
    juce::AudioBuffer<float> main(2,frames),key(2,frames),expected(4,frames);
    for(int type=0;type<15;++type){
        reset();impl->rack.add(type);
        auto change=[&](const juce::String& id,float physical){if(auto* p=impl->rack.state.getParameter("S1_"+id))p->setValueNotifyingHost(p->convertTo0to1(physical));};
        change("matchGain",0);
        if(type==3){change("fx3p7",65);change("fx3p8",80);}
        if(type==7)change("fx7p12",1);
        juce::MemoryBlock state;impl->rack.captureState(state,true);reference->restore(state.getData(),int(state.getSize()),true);
        prepare(48000,frames);reference->setRateAndBufferSizeDetails(48000,frames);reference->prepareToPlay(48000,frames);beginBlock(nullptr);
        double error=0,energy=0;
        for(int block=0;block<192;++block){
            for(int i=0;i<frames;++i){const double t=(block*frames+i)/48000.;const float l=float(.13*std::sin(2*juce::MathConstants<double>::pi*173*t)+.06*std::sin(2*juce::MathConstants<double>::pi*2101*t));const float r=float(.11*std::sin(2*juce::MathConstants<double>::pi*239*t));main.setSample(0,i,l);main.setSample(1,i,r);key.setSample(0,i,float(.17*std::sin(2*juce::MathConstants<double>::pi*67*t)));key.setSample(1,i,key.getSample(0,i));}
            for(int c=0;c<2;++c){expected.copyFrom(c,0,main,c,0,frames);expected.copyFrom(c+2,0,key,c,0,frames);}
            juce::MidiBuffer midi,refMidi;if(block==0){midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),13);refMidi=midi;}
            process(main,key,midi,0);reference->processBlock(expected,refMidi);
            for(int c=0;c<2;++c)for(int i=0;i<frames;++i){const auto x=main.getSample(c,i);if(!std::isfinite(x))return juce::Result::fail("Nonfinite suite audio");error=std::max(error,double(std::abs(x-expected.getSample(c,i))));energy+=x*x;}
        }
        details+=effects[type]+": max delta "+juce::String(error,10)+"; energy "+juce::String(energy,4)+"\n";largest=std::max(largest,error);
        if(error>1e-6)return juce::Result::fail("Facade differs from direct suite: "+effects[type]);
    }
    reset();details+="All 15 original effect paths verified; largest sample delta "+juce::String(largest,10)+"\n";
    auto& rack=impl->rack;rack.add(3);auto* drive=rack.state.getParameter("S1_fx3p7");
    const auto initial=drive->getValue();rack.checkpoint();drive->setValueNotifyingHost(.72f);rack.checkpoint();rack.travel(false);
    if(std::abs(drive->getValue()-initial)>1e-6)return juce::Result::fail("Original undo failed");rack.travel(true);
    if(std::abs(drive->getValue()-.72f)>1e-6)return juce::Result::fail("Original redo failed");
    auto module=rack.module(0);drive->setValueNotifyingHost(.19f);
    if(!rack.applyModule(0,rack.slots[0]->uid,module)||std::abs(drive->getValue()-.72f)>1e-6)return juce::Result::fail("Original module snapshot failed");
    rack.compare(1);drive->setValueNotifyingHost(.83f);rack.compare(0);
    if(std::abs(drive->getValue()-.72f)>1e-6)return juce::Result::fail("Original A comparison failed");rack.compare(1);
    if(std::abs(drive->getValue()-.83f)>1e-6)return juce::Result::fail("Original B comparison failed");
    rack.add(2);rack.slots[1]->conv.factory(0);juce::ValueTree beforeIR("Slot");rack.slots[1]->conv.save(beforeIR);
    rack.uiZoom=125;rack.foldedIds.add(rack.slots[0]->uid);juce::MemoryBlock session;save(session);reset();
    if(!restore(session)||rack.bank!=1||rack.uiZoom!=125||rack.foldedIds.isEmpty())return juce::Result::fail("Embedded A/B or workspace recall failed");
    juce::ValueTree afterIR("Slot");rack.slots[1]->conv.save(afterIR);
    if(beforeIR["irData"]!=afterIR["irData"]||beforeIR["irName"]!=afterIR["irName"]||beforeIR["irData"].toString().length()<100)return juce::Result::fail("Embedded impulse recall failed");
    rack.compare(0);if(std::abs(drive->getValue()-.72f)>1e-6)return juce::Result::fail("Inactive A state not saved");
    reset();if(rack.bank!=0||rack.alternate.getSize())return juce::Result::fail("Init retained previous A/B state");
    details+="Original undo/redo, module snapshots, A/B, inactive-chain recall, embedded IR and workspace verified\n";return juce::Result::ok();
}

void SpaceStackFx::setModulationHost(SpaceInfinityProcessor* p){impl->native=p;}
std::atomic<float>* SpaceStackFx::modulationOffset(const juce::String& outer){
    if(!outer.startsWith("SS_"))return nullptr;const auto id=outer.substring(3);infinity_space_stack::State::AudioValue* value=nullptr;
    if(id.startsWith("S")&&id.contains("_")){const int slot=id.substring(1).getIntValue()-1;if(slot<0||slot>=16)return nullptr;const auto key=id.fromFirstOccurrenceOf("_",false,false);
        // These prepare convolution kernels on a worker, not in the audio callback.
        if(juce::StringArray{"size","irTone","attack","decay","damp","irStart","irEnd","irReverse"}.contains(key))return nullptr;
        value=impl->rack.slots[size_t(slot)]->state.audioRaw(key);
    }else value=impl->rack.globals.audioRaw(id);
    if(!value||!dynamic_cast<juce::AudioParameterFloat*>(value->parameter))return nullptr;
    return &value->offset;
}

bool SpaceStackFx::modulationTargetAvailable(const juce::String& outer)const{
    if(!outer.startsWith("SS_S"))return true;const auto id=outer.substring(3);const int slot=id.substring(1).getIntValue()-1;const auto key=id.fromFirstOccurrenceOf("_",false,false);int type=2;
    if(key.startsWith("fx"))type=key.substring(2).upToFirstOccurrenceOf("p",false,false).getIntValue();else if(key=="post8")type=8;else if(key.startsWith("f"))type=0;else if(juce::StringArray{"rate","depth","delay","tone","width","mix","level","cut"}.contains(key))type=1;
    bool found=false;impl->rack.snapshot().each([&](int current,int kind){if(current==slot&&kind==type)found=true;});return found;
}

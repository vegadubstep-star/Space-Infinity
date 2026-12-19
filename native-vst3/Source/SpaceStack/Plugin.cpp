#include <juce_audio_utils/juce_audio_utils.h>
#ifndef INFINITY_EMBEDDED_SUITE
#include "../StableNeutralRange.h"
#endif
#include "Chorus.h"
#include "Hardware.h"
using namespace juce;
#include "Brand.h"
#include "Routing.h"
#include <map>
using Tree=AudioProcessorValueTreeState;
#include "Reset.h"
static String prefix(int i){return "S"+String(i+1)+"_";}
inline thread_local bool readingAudioModulation=false;
struct State{
 struct AudioValue {
  std::atomic<float>* base=nullptr;RangedAudioParameter* parameter=nullptr;std::atomic<float> offset{0};
  float load()const {const float value=base->load(std::memory_order_relaxed);const float amount=readingAudioModulation?offset.load(std::memory_order_relaxed):0;return amount==0?value:parameter->convertFrom0to1(juce::jlimit(0.f,1.f,parameter->convertTo0to1(value)+amount));}
 };
 Tree& tree;String pre;
 std::map<std::string,std::unique_ptr<AudioValue>,std::less<>> audioCache;
 std::map<std::string,std::atomic<float>*,std::less<>> cache;
 State(Tree& t,String name):tree(t),pre(name){}
 void cacheID(String id){auto* raw=tree.getRawParameterValue(pre+id);cache.emplace(id.toStdString(),raw);auto value=std::make_unique<AudioValue>();value->base=raw;value->parameter=tree.getParameter(pre+id);audioCache.emplace(id.toStdString(),std::move(value));}
 AudioValue* audioRaw(const String& id){const auto found=audioCache.find(id.toStdString());return found==audioCache.end()?nullptr:found->second.get();}
 float effective(const char* id){return readingAudioModulation?audioCache.find(id)->second->load():cache.find(id)->second->load();}
 using ParameterLayout=Tree::ParameterLayout;
 auto getRawParameterValue(const char* id){return cache.find(id)->second;}
 auto getParameter(const char* id){return tree.getParameter(pre+id);}
 template<class A>struct Link{A link;template<class C>Link(State& s,const char* id,C& c):link(s.tree,s.pre+id,c){}};
 using SliderAttachment=Link<Bound<Tree::SliderAttachment>>;
 using ComboBoxAttachment=Link<Bound<Tree::ComboBoxAttachment>>;
 using ButtonAttachment=Link<Bound<Tree::ButtonAttachment>>;
};
#include "Convolve.h"
#include "WetGraph.h"
#include "Strip.h"
#include "FilterPanel.h"
#include "ModulePanel.h"
#include "CompressorPanel.h"
static const char* ids[]={"rate","depth","delay","tone","width","mix","level","cut"};
static StringArray modes{"Classic","Tri","Silk","Lush","Infinity"},beats{"Free","4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16"};
static void addLayout(State::ParameterLayout& l,const String& ns={}){
 // The old min/max constructor used a 0.01 dB grid. Keep that grid and
 // host range, but snap its neutral step to exact zero on all CPUs.
 for(auto id:{"Input","Output"})l.add(std::make_unique<AudioParameterFloat>(ParameterID{ns+id,1},id,::infinity::stableNeutralRange(-36.f,18.f,.01f),0.f));
 l.add(std::make_unique<AudioParameterFloat>(ParameterID{ns+"Wet",1},"Rack mix",0.f,100.f,100.f));
 l.add(std::make_unique<AudioParameterBool>(ParameterID{ns+"Protect",1},"Sample clip protection",false));
 for(int slot=0;slot<Order::capacity;slot++){auto pre=ns+prefix(slot);
 auto add=[&](int i,float a,float b,float d,float skew,const char* unit){
 l.add(std::make_unique<AudioParameterFloat>(ParameterID{pre+ids[i],1},pre+String(ids[i]).toUpperCase(),NormalisableRange<float>(a,b,.001f,skew),d,AudioParameterFloatAttributes().withLabel(unit)));};
 add(0,.02,8,.32,.4,"Hz");add(1,0,100,35,1,"%");add(2,6,50,16,.7,"ms");add(3,0,100,65,1,"%");add(4,0,160,80,1,"%");add(5,0,100,32,1,"%");add(6,-24,12,0,1,"dB");add(7,30,800,150,.5,"Hz");
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"mode",1},pre+"Mode",modes,1));
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"sync",1},pre+"Rate division",beats,0));
 for(auto id:{"low","bypass"})l.add(std::make_unique<AudioParameterBool>(ParameterID{pre+id,1},pre+id,false));
 cv::parameters(l,pre);sweep::parameters(l,pre);fx5::parameters(l,pre);}for(int i=0;i<Order::capacity;i++)l.add(std::make_unique<AudioParameterFloat>(ParameterID{ns+prefix(i)+"post8",1},prefix(i)+"Compressor output",-36.f,18.f,0.f));for(int i=0;i<Order::capacity;i++){
 auto pre=ns+prefix(i);
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"eqView",1},pre+"EQ display",StringArray{"Off","Spectrum","Heatmap","Both"},2));
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"eqSource",1},pre+"EQ analyser source",StringArray{"Pre","Post"},1));}
 for(int i=0;i<Order::capacity;i++){auto pre=ns+prefix(i);l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"mbView",1},pre+"Dynamics display",StringArray{"Off","Spectrum","Heatmap","Both"},3));}
 for(int i=0;i<Order::capacity;i++)l.add(std::make_unique<AudioParameterBool>(ParameterID{ns+prefix(i)+"matchGain",1},prefix(i)+"Auto Gain",false));
 for(int i=0;i<Order::capacity;i++){
  auto pre=ns+prefix(i);
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"wetView",1},pre+"Wet EQ display",StringArray{"Off","Spectrum","Heatmap","Both"},3));
  l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"wetSource",1},pre+"Wet EQ source",StringArray{"Pre","Post"},1));
 }
 }
static State::ParameterLayout layout(){State::ParameterLayout l;addLayout(l);return l;}

#include "GainMatch.h"
struct Slot{
 InsertRamp insertion;
 String uid=Uuid().toString();State state;fx5::Module extra{state};cv::Unit conv{state};sweep::Module filter{state};Chorus fx;std::atomic<float> motion[16]{};
 std::atomic<bool> clipped[2]{};std::atomic<float> peaks[2]{};float post=1;std::atomic<float>* off8=nullptr;State::AudioValue* trim8=nullptr;
 GainMatch match;std::atomic<float>* enabled=nullptr,*bypassed=nullptr;State::AudioValue* manual=nullptr;
 static bool defaultMatch(int type){return type==1||type==2||type==3||type==4||(type>=7&&type<=13);}
 BlendPower* wetMatcher(int type){
  switch(type){
   case 0:return &filter.dsp.power;
   case 5:case 6:case 7:return &extra.dsp.returnMix;
   case 8:return &extra.dsp.simple.power;
   case 13:return &extra.dsp.time.power;
   case 1:return &fx.power;
   case 2:return &conv.power;
   case 3:return &extra.dsp.driveMix;
   case 4:return &extra.dsp.voiceMix;
   case 9:case 10:case 11:case 12:return &extra.dsp.time.power;
   default:return nullptr;
  }
 }
 void measure(AudioBuffer<float>& b,int type,double sr,const float* ref=nullptr,int lag=0,const AudioBuffer<float>* live=nullptr){
 bool on=enabled&&enabled->load()>.5f&&bypassed->load()<.5f;
 double trim=on?fx5::db(manual->load()):1.;
 int n=b.getNumSamples();float fall=std::exp(-1/(sr*.32));bool hit[2]{};
 float target=type==8&&off8->load()<.5f?float(fx5::db(trim8->load())):1.f;
 float slew=1-std::exp(-1./(.005*sr));float best[2]{peaks[0].load(),peaks[1].load()};
 auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
 auto* wet=live?wetMatcher(type):nullptr;
 int age=wet?wet->wetAge:0;
 const float* a=live?live->getReadPointer(0):nullptr;
 const float* bIn=live?live->getReadPointer(1):nullptr;
 for(int i=0;i<n;i++){if(type==8){post+=slew*(target-post);l[i]*=post;r[i]*=post;}
 if(ref&&(on||match.gain!=1||match.input!=0)){
  double g=match.tick(ref[i],.5*(double(l[i])*l[i]+double(r[i])*r[i]),trim,lag,on);
  if(!on&&std::abs(g-1)<1e-7)g=match.gain=1;
  l[i]*=g;r[i]*=g;
 }
 if(live&&insertion.active)insertion.run(l[i],r[i],a[i],bIn[i],age-n+1+i);
 hit[0]|=std::abs(l[i])>=1;hit[1]|=std::abs(r[i])>=1;best[0]=std::max(best[0]*fall,std::abs(l[i]));best[1]=std::max(best[1]*fall,std::abs(r[i]));}
 for(int c=0;c<2;c++){if(hit[c])clipped[c].store(true);peaks[c].store(best[c]);}
 }
 Slot(Tree& tree,int i):state{tree,prefix(i)}{}
 float val(const char* id){return state.effective(id);}
 void prepare(int type,double sr){insertion={};clipped[0]=clipped[1]=false;peaks[0]=peaks[1]=0;post=1;match.prepare(sr);enabled=state.getRawParameterValue("matchGain");
 bypassed=state.tree.getRawParameterValue(state.pre+(type==0?String("fOff"):type==1?String("bypass"):type==2?String("cvOff"):fx5::key(type,0)));
 manual=state.audioRaw(type==0?String("fLevel"):type==1?String("level"):type==2?String("trim"):type==8?String("post8"):fx5::key(type,1));
 if(type==8){off8=state.tree.getRawParameterValue(state.pre+fx5::key(8,0));trim8=state.audioRaw("post8");}if(type==0){filter.dsp.prepare(sr);filter.sampleRate.store(float(sr));}else if(type==1)fx.prepare(sr);else if(type==2)conv.prepare(sr);else extra.prepare(type,sr);}
 void run(int type,AudioBuffer<float>& b,double bpm,double bar){
 if(type==0){filter.process(b,bpm,bar);return;}if(type==2){conv.process(b,bpm);return;}
 double rate=val("rate");int sync=int(val("sync"));if(sync)rate=bpm/60./(sync<=3?bar*(1<<(3-sync)):2./(1<<(sync-4)));
 fx.process(b.getWritePointer(0),b.getWritePointer(1),b.getNumSamples(),{int(val("mode")),rate,val("depth")/100.,val("delay"),val("tone")/100.,val("width")/100.,val("mix")/100.,val("cut"),val("level"),val("low")>.5,val("bypass")>.5});

 for(int i=0;i<16;i++)motion[i].store(float(fx.motion[i]));
 }
};
struct CutButton:TextButton{
 std::function<void()> menu;
 void mouseDown(const MouseEvent& e)override{if(e.mods.isPopupMenu())menu();else TextButton::mouseDown(e);}
 void mouseUp(const MouseEvent& e)override{if(!e.mods.isPopupMenu())TextButton::mouseUp(e);}
};
struct Panel:Component,Timer{
 Slot& r;Colour cyan{0xffede0ce};ResetSlider s[8];ResetChoice mode,sync;TextButton prev{"<"},next{">"};ResetButton off{"BYPASS"};CutButton low;Label title[7];
 std::unique_ptr<State::SliderAttachment> sa[8];std::unique_ptr<State::ComboBoxAttachment> ma,sy;std::unique_ptr<State::ButtonAttachment> la,ba;
 Panel(Slot& p):r(p){
 setSize(1000,178);
 for(int i=0;i<8;i++){
 auto& k=s[i];k.setSliderStyle(i==6?Slider::LinearVertical:Slider::RotaryHorizontalVerticalDrag);
 k.setTextBoxStyle(Slider::TextBoxBelow,false,76,19);k.setColour(Slider::rotarySliderFillColourId,cyan);k.setColour(Slider::trackColourId,cyan);k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
 sa[i]=std::make_unique<State::SliderAttachment>(r.state,ids[i],k);
 k.setNumDecimalPlacesToDisplay(i==0?2:1);
 if(i==7)continue;
 int x=i==6?900:189+i*87+(i>=3?192:0);
 addAndMakeVisible(k);k.setBounds(x,90,78,98);
 auto& t=title[i];addAndMakeVisible(t);t.setFont(Hardware::type(12,.06f,true));t.setText(String(ids[i]).toUpperCase(),dontSendNotification);t.setJustificationType(Justification::centred);t.setBounds(x,64,78,22);
 }
 mode.addItemList(modes,1);sync.addItemList(beats,1);
 ma=std::make_unique<State::ComboBoxAttachment>(r.state,"mode",mode);sy=std::make_unique<State::ComboBoxAttachment>(r.state,"sync",sync);
 addAndMakeVisible(mode);addAndMakeVisible(sync);mode.setBounds(52,96,97,30);sync.setBounds(195,190,68,23);
 for(TextButton* b:std::array<TextButton*,4>{&prev,&next,&low,&off})addAndMakeVisible(b);
 prev.setBounds(22,96,29,30);next.setBounds(150,96,29,30);off.setBounds(895,14,78,25);low.setBounds(22,144,157,30);
 prev.onClick=[this]{mode.setSelectedItemIndex((mode.getSelectedItemIndex()+4)%5,sendNotificationSync);};
 next.onClick=[this]{mode.setSelectedItemIndex((mode.getSelectedItemIndex()+1)%5,sendNotificationSync);};
 low.setClickingTogglesState(true);off.setClickingTogglesState(true);off.setColour(TextButton::buttonOnColourId,Colours::darkred);
 la=std::make_unique<State::ButtonAttachment>(r.state,"low",low);ba=std::make_unique<State::ButtonAttachment>(r.state,"bypass",off);
 addChildComponent(s[7]);s[7].setBounds(22,173,157,43);s[7].setSliderStyle(Slider::LinearHorizontal);s[7].setTextBoxStyle(Slider::TextBoxRight,false,58,20);
 low.menu=[this]{
 PopupMenu menu;menu.addItem(1,s[7].isVisible()?"Hide cutoff":"Show cutoff");menu.addItem(2,"Reset low cut");menu.addItem(3,"Reset cutoff frequency");
 Component::SafePointer<Panel> self(this);
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&low),[self](int id){
  if(!self)return;
  if(id==1){self->s[7].setVisible(!self->s[7].isVisible());self->repaint();}
  if(id==2||id==3)restoreParameter(*self->r.state.getParameter(id==2?"low":"cut"));
 });
 };
 for(auto* c:getChildren())c->setTopLeftPosition(c->getX(),c->getY()-42);off.setBounds(894,144,82,24);timerCallback();startTimerHz(30);
 }
 ~Panel()override{setLookAndFeel(nullptr);}
 void timerCallback()override{low.setButtonText("LOW CUT   "+String(roundToInt(r.val("cut")))+" Hz");s[0].setEnabled(r.val("sync")==0);repaint(447,24,190,130);}
 void paint(Graphics& g)override{
 Hardware::panel(g,0,0,1000,178,0xff292c30,0xff181a1d);
 g.addTransform(AffineTransform::translation(0,-42));
 g.setFont(Hardware::type(12,.06f,true));g.setColour(cyan);
 g.drawText("VOICE MODE",22,64,157,22,Justification::centred);
 g.drawText("STEREO MOTION",450,48,184,24,Justification::centred);
 g.setFont(Hardware::type(13.f,.02f));g.setColour(Colour(0xffb9b4ae));if(!s[7].isVisible())g.drawText("Right-click to tune",22,177,157,18,Justification::centred);
 Hardware::glass(g,450,78,184,106,6);
 g.setColour(Colour(0x20ffffff));for(int x=470;x<625;x+=24)g.drawVerticalLine(x,86,177);
 for(int y=95;y<175;y+=18)g.drawHorizontalLine(y,458,626);
 g.setColour(cyan);g.drawText("L",459,159,16,18,Justification::centred);g.drawText("R",610,159,16,18,Justification::centred);
  int counts[]={2,3,2,8,16};int n=counts[std::clamp(int(r.val("mode")),0,4)];
 g.setColour(cyan.withAlpha(.2f));g.drawHorizontalLine(131,457,627);
 for(int i=0;i<n;i++){float x=542+(2.f*i/(n-1)-1)*48*r.val("width")/100,y=131-r.motion[i].load()*10;
 auto tint=Colour(0xff82dcff).interpolatedWith(Colour(0xffcb98ff),float(i)/(n-1));g.setColour(tint.withAlpha(.48f));g.drawLine(x,131,x,y,2);g.setColour(tint.withAlpha(.16f));g.fillEllipse(x-8,y-8,16,16);g.setColour(tint);g.fillEllipse(x-4,y-4,8,8);}
 }
};
static const StringArray effects{"Filter","Chorus","Convolve","Distortion","Flux / Space","Utility","Parametric EQ","Multiband Advanced","Multiband","Delay","Reverb","Phaser","Flanger","Enhancer","Trance Gate"};
struct Rack:AudioProcessor{
 int uiZoom=100,uiHeight=382,layoutRevision=0;StringArray foldedIds;
 void layoutChanged(){updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));}
 Tree state{*this,nullptr,"SpaceStack",layout()};
 std::array<std::unique_ptr<Slot>,Order::capacity> slots;
 Routes routes;Master master;AudioBuffer<float> dry,reference,insertDry;
 State globals{state,{}};State::AudioValue* input=nullptr,*output=nullptr,*wet=nullptr;std::atomic<float>* protect=state.getRawParameterValue("Protect");
 double meterPower=0,meterAlpha=0,peakFall=1;std::atomic<float> peak{0},rms{0};std::atomic<bool> overload{false};
 std::atomic<double> tail{0};Order order;CriticalSection edit;std::atomic<int> revision{0};double sr=0;
 Rack():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withInput("Sidechain",AudioChannelSet::stereo(),false).withOutput("Output",AudioChannelSet::stereo(),true)){
 for(auto id:{"Input","Output","Wet"})globals.cacheID(id);input=globals.audioRaw("Input");output=globals.audioRaw("Output");wet=globals.audioRaw("Wet");
 for(int i=0;i<Order::capacity;i++)slots[i]=std::make_unique<Slot>(state,i);
 for(auto* p:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p)){
 auto id=q->paramID;if(id.startsWith("S")&&id.contains("_")){int n=id.substring(1).getIntValue()-1;if(n>=0&&n<Order::capacity)slots[n]->state.cacheID(id.fromFirstOccurrenceOf("_",false,false));}}
 }
 ~Rack()override{
  // Wake all workers before joining any of them. Keep their parameter storage alive.
  for(auto& slot:slots)slot->conv.requestStop();
  routes.publish(Order{});
  for(auto& slot:slots)slot->conv.joinWorker();
 }
 bool isBusesLayoutSupported(const BusesLayout& b)const override{return (b.getChannelSet(true,1).isDisabled()||b.getChannelSet(true,1)==AudioChannelSet::stereo())&&b.getMainInputChannelSet()==AudioChannelSet::stereo()&&b.getMainOutputChannelSet()==AudioChannelSet::stereo();}
 #include "RackTools.inc"
 #include "Factory.inc"
 bool saveFile(File f){MemoryBlock data;captureState(data,false);return f.withFileExtension("stack").replaceWithData(data.getData(),data.getSize());}
 bool loadFile(File f){MemoryBlock data;if(f.getSize()>512*1024*1024||!f.loadFileAsData(data))return false;
 int before=revision.load();restore(data.getData(),int(data.getSize()),true);return revision.load()!=before;}
 Order snapshot(){ScopedLock l(edit);return order;}
 void publish(Order o,bool insertion=false){order=o;routes.publish(o,insertion);double seconds=0;o.each([&](int,int type){seconds+=type==9?960.:type==10?42.:type==2?25.0:type==1?.15:2.;});tail.store(seconds);setLatencySamples(o.latency());++revision;updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));}
 void add(int type,int source=-1){ScopedLock l(edit);auto o=order;int id=o.freeId();if(!o.add(id,type))return;
 for(auto* p:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p))if(q->paramID.startsWith(prefix(id)))p->setValueNotifyingHost(p->getDefaultValue());
 if(Slot::defaultMatch(type))state.getParameter(prefix(id)+"matchGain")->setValueNotifyingHost(1.f);
 slots[id]->uid=Uuid().toString();ValueTree blank("Slot");
 if(source>=0&&order.index(source)>=0&&order.kind[source]==type){
 for(auto* p:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p))if(q->paramID.startsWith(prefix(source))){
 auto* dest=state.getParameter(prefix(id)+q->paramID.fromFirstOccurrenceOf("_",false,false));if(dest)dest->setValueNotifyingHost(p->getValue());}
 if(type==2)slots[source]->conv.save(blank);o.move(id,o.index(source)+1);}
 slots[id]->conv.restore(blank);if(sr>0)slots[id]->prepare(type,sr);slots[id]->insertion.armed=true;publish(o,true);}
 void remove(int id){ScopedLock l(edit);if(order.index(id)<0)return;auto o=order;o.remove(id);publish(o);slots[id]->conv.park();}
 void move(int id,int to){ScopedLock l(edit);auto o=order;o.move(id,to);publish(o);}
 void prepareToPlay(double hz,int block)override{ScopedLock l(edit);sr=hz;meterPower=0;meterAlpha=-std::expm1(-1/(hz*.3));peakFall=std::exp(-1/(hz*.4));peak=0;rms=0;overload=false;master.prepare(hz);dry.setSize(2,std::max(block,65536));reference.setSize(1,dry.getNumSamples());insertDry.setSize(2,dry.getNumSamples());order.each([&](int id,int type){slots[id]->prepare(type,hz);});setLatencySamples(order.latency());}
 void releaseResources()override{}
 void processBlock(AudioBuffer<float>& b,MidiBuffer& midi)override{
 ScopedNoDenormals guard;
 // Host transport queries may wait on the UI. Never pin a retiring route across one.
 double bpm=120,bar=4,ppq=0;bool clocked=false;
 if(auto* ph=getPlayHead())if(auto pos=ph->getPosition()){if(auto q=pos->getPpqPosition();q&&std::isfinite(*q)){ppq=*q;clocked=true;}if(auto t=pos->getBpm())if(std::isfinite(*t)&&*t>0)bpm=*t;if(auto t=pos->getTimeSignature())if(t->numerator>0&&t->denominator>0)bar=4.*t->numerator/t->denominator;}
 Routes::Read view(routes);if(!view.p||dry.getNumSamples()==0||b.getNumSamples()==0){midi.clear();return;}
 const auto& chain=view.p->order;int latency=chain.latency();master.change(view.p->serial,view.p->insertion,latency);
 const float* left=nullptr;const float* right=nullptr;if(getChannelCountOfBus(true,1)==2&&b.getNumChannels()>=4){left=b.getReadPointer(2);right=b.getReadPointer(3);}
 double best=peak.load();bool clipped=false;
 for(int offset=0;offset<b.getNumSamples();){
 int count=std::min(dry.getNumSamples(),b.getNumSamples()-offset);
 AudioBuffer<float> audioMain(b.getArrayOfWritePointers(),2,offset,count);
 auto* L=audioMain.getWritePointer(0);auto* R=audioMain.getWritePointer(1);auto* dl=dry.getWritePointer(0);auto* dr=dry.getWritePointer(1);
 double in=fx5::db(input->load()),out=fx5::db(output->load()),mix=wet->load()*.01;bool guardOn=protect->load()>.5;
 for(int i=0;i<count;i++){master.input(L[i],R[i],in);dl[i]=L[i];dr[i]=R[i];}
 chain.each([&](int id,int type){
 auto& slot=*slots[id];float* ref=nullptr;
 auto& ramp=slot.insertion;
 if(ramp.armed)ramp.begin(sr,type==0?31:type==2?128:type==3?quality::latency(chain.factor):0,master.live(),type==1||type==2||type==9||type==10||type==12);
 if(ramp.active){insertDry.copyFrom(0,0,L,count);insertDry.copyFrom(1,0,R,count);}
 if(auto* wet=slot.wetMatcher(type))wet->match=slot.enabled->load()>.5f;
 else if(slot.enabled->load()>.5f||slot.match.gain!=1||slot.match.input!=0){
  ref=reference.getWritePointer(0);
  for(int j=0;j<count;j++)ref[j]=.5f*(L[j]*L[j]+R[j]*R[j]);
 }
 if(type>=3){slots[id]->extra.dsp.factor=chain.factor;auto& t=slots[id]->extra.dsp.time;t.bpm=bpm;t.bar=bar;if(clocked)t.ppq=ppq+offset*bpm/(60*sr);slots[id]->extra.process(audioMain,midi,left?left+offset:nullptr,right?right+offset:nullptr,offset);}else slots[id]->run(type,audioMain,bpm,bar);slot.measure(audioMain,type,sr,ref,type==0?31:type==2?128:type==3?quality::latency(chain.factor):0,ramp.active?&insertDry:nullptr);
 });
 for(int i=0;i<count;i++){master.output(L[i],R[i],dl[i],dr[i],latency,mix,out,guardOn);
 double samplePeak=std::max(std::abs(L[i]),std::abs(R[i]));
 best=std::max(best*peakFall,samplePeak);clipped|=samplePeak>=1;
 meterPower+=meterAlpha*(.5*(double(L[i])*L[i]+double(R[i])*R[i])-meterPower);}
 offset+=count;}midi.clear();
 peak.store(float(best));rms.store(float(std::sqrt(meterPower)));if(clipped)overload=true;
 }
 const String getName()const override{return "Space Stack Suite Complete";}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return tail.load();}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock& b)override{captureState(b,true);}
 void captureState(MemoryBlock& b,bool session){
 ScopedLock l(edit);auto t=state.copyState();t.setProperty("schema",3,nullptr);t.setProperty("quality",order.factor,nullptr);t.setProperty("qualityLock",int(order.locked),nullptr);ValueTree chain("Chain");
 order.each([&](int id,int type){ValueTree item("Slot");item.setProperty("uid",slots[id]->uid,nullptr);item.setProperty("id",id,nullptr);item.setProperty("type",type,nullptr);if(type==2)slots[id]->conv.save(item);chain.addChild(item,-1,nullptr);});
 if(session){
 ValueTree ui("Workspace");ui.setProperty("zoom",uiZoom,nullptr);ui.setProperty("height",uiHeight,nullptr);
 for(auto& uid:foldedIds){ValueTree f("Fold");f.setProperty("uid",uid,nullptr);ui.appendChild(f,nullptr);}
 t.appendChild(ui,nullptr);
 t.setProperty("bank",bank,nullptr);if(alternate.getSize())t.setProperty("alternate",alternate.toBase64Encoding(),nullptr);}
 t.addChild(chain,-1,nullptr);if(auto x=t.createXml())copyXmlToBinary(*x,b);}
 void setStateInformation(const void* d,int n)override{restore(d,n,false,true);}
 void restore(const void* d,int n,bool fromFile,bool session=false){
 auto x=getXmlFromBinary(d,n);if(!x||!x->hasTagName("SpaceStack"))return;
 ScopedLock l(edit);auto t=ValueTree::fromXml(*x);auto chain=t.getChildWithName("Chain");Order o;
 int version=int(t.getProperty("schema",0));if(version<0||version>3||(version>=2&&!chain.isValid()))return;
 auto integer=[](ValueTree item,const char* key){auto s=item[key].toString();return s.isNotEmpty()&&s.containsOnly("0123456789")&&s==String(s.getIntValue());};
 if(t.hasProperty("schema")&&!integer(t,"schema"))return;
 if(t.hasProperty("qualityLock")&&(!integer(t,"qualityLock")||int(t["qualityLock"])>1))return;
 int chains=0;for(auto child:t)if(child.hasType("Chain"))++chains;
 if(chains>1)return;
 StringArray identities;
 for(auto item:chain){
  auto uid=item["uid"].toString();
  if(uid.isNotEmpty()){if(identities.contains(uid))return;identities.add(uid);}
  if(int(item["type"])==2&&!cv::Unit::validEmbedded(item))return;
 }
 if(t.hasProperty("quality")&&!integer(t,"quality"))return;
 o.factor=int(t.getProperty("quality",0));if(!quality::valid(o.factor))return;
 o.locked=fromFile?order.locked:bool(t.getProperty("qualityLock",false));
 if(fromFile&&order.locked)o.factor=order.factor;
 for(auto item:chain)if(!integer(item,"id")||!integer(item,"type"))return;
 if(version<3&&chain.isValid())for(auto item:chain)if(int(item["type"])==2){
 auto pre=prefix(int(item["id"]));auto old=t.getChildWithProperty("id",pre+"tone");
 if(old.isValid()&&!t.getChildWithProperty("id",pre+"irTone").isValid()){auto copy=old.createCopy();copy.setProperty("id",pre+"irTone",nullptr);t.appendChild(copy,nullptr);}
 }
 Order check;for(auto item:chain)if(!item.hasType("Slot")||!item.hasProperty("id")||!item.hasProperty("type")||!check.add(int(item["id"]),int(item["type"])))return;
 if(!chain.isValid()&&!t.getChildWithProperty("id","rate").isValid())return;
 std::map<String,bool> supplied;
 for(auto item:t)if(item.hasType("PARAM")){
 auto id=item["id"].toString(),value=item["value"].toString();char* end=nullptr;
 double number=std::strtod(value.toRawUTF8(),&end);
 if(id.isEmpty()||value.isEmpty()||*end||!std::isfinite(number)||!std::isfinite(float(number))||!supplied.emplace(id,true).second)return;
 }
 // Older chains and factory recipes may omit the new time-effect controls.
 for(auto item:chain){
  const int kind=int(item["type"]);
  if(kind!=9&&kind!=10)continue;
  const auto spec=fx5::specs(kind);
  for(int i=kind==9?23:25;i<int(spec.size());++i){
   const auto id=prefix(int(item["id"]))+fx5::key(kind,i);
   if(supplied.count(id))continue;
   ValueTree parameter("PARAM");
   parameter.setProperty("id",id,nullptr);
   parameter.setProperty("value",spec[size_t(i)].d,nullptr);
   t.appendChild(parameter,nullptr);
   supplied[id]=true;
  }
 }
 // Older racks shared Low's four dynamics settings across all bands.
 for(auto item:chain)if(int(item["type"])==8){
  String pre=prefix(int(item["id"]));
  for(int i=13;i<=20;i++){
   auto dest=pre+fx5::key(8,i);
   if(supplied.count(dest))continue;
   auto old=t.getChildWithProperty("id",pre+fx5::key(8,2+(i-13)%4));
   if(old.isValid()){auto copy=old.createCopy();copy.setProperty("id",dest,nullptr);t.appendChild(copy,nullptr);supplied[dest]=true;}
  }
 }
 if(chain.isValid())for(auto* p:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(p))if(!supplied.count(q->paramID)){
 ValueTree missing("PARAM");missing.setProperty("id",q->paramID,nullptr);missing.setProperty("value",state.getParameter(q->paramID)->convertFrom0to1(q->getDefaultValue()),nullptr);t.appendChild(missing,nullptr);
 }
 auto ui=t.getChildWithName("Workspace");if(ui.isValid())t.removeChild(ui,nullptr);
 if(session){
  int z=int(ui.getProperty("zoom",100));uiZoom=(z==75||z==125||z==150||z==200)?z:100;
  uiHeight=jlimit(382,1100,int(ui.getProperty("height",382)));foldedIds.clear();
  for(auto f:ui)if(f.hasType("Fold")&&f["uid"].toString().isNotEmpty())foldedIds.addIfNotAlreadyThere(f["uid"].toString());
  ++layoutRevision;
  bank=int(t.getProperty("bank",0))==1?1:0;alternate.reset();
  if(t.hasProperty("alternate"))alternate.fromBase64Encoding(t["alternate"].toString());
  histories[0]={};histories[1]={};lastSignature=0;
 }
 t.removeProperty("alternate",nullptr);t.removeProperty("bank",nullptr);
 // Preserve DSP histories for parameter-only undo and comparison.
 bool same=!session&&!fromFile&&chain.isValid()&&check.count==order.count&&o.factor==order.factor;
 for(auto item:chain){
  int id=int(item["id"]);
  if(!same)break;
  same=order.index(id)==check.index(id)&&order.kind[id]==check.kind[id]&&slots[id]->uid==item["uid"].toString();
  if(same&&order.kind[id]==2){
   ValueTree ir("Slot");slots[id]->conv.save(ir);
   same=ir["irData"].toString()==item["irData"].toString()&&ir["irName"].toString()==item["irName"].toString();
  }
 }
 if(same){
  t.removeChild(chain,nullptr);state.replaceState(t);order.locked=o.locked;
  ++revision;updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));return;
 }
 order=Order{};routes.publish(order);
 for(auto& slot:slots)slot->conv.requestStop();
 for(auto& slot:slots)slot->conv.park();
 if(chain.isValid()){t.removeChild(chain,nullptr);state.replaceState(t);
 for(auto item:chain){int id=int(item["id"]),type=int(item["type"]);if(o.add(id,type)){slots[id]->uid=item.getProperty("uid",Uuid().toString()).toString();if(type==2)slots[id]->conv.restore(item);}}}
 else{
 // Import earlier fixed Chorus and Chorus + Convolve projects.
 o.add(0,1);bool hasIR=false;
 for(auto item:t)if(item["id"].toString()=="ir")hasIR=true;
 if(hasIR){o.add(1,2);slots[1]->conv.restore(t);}
 for(auto item:t)for(int i=0;i<o.count;i++)if(auto* p=state.getParameter(prefix(i)+(i==1&&item["id"].toString()=="tone"?String("irTone"):item["id"].toString())))p->setValueNotifyingHost(p->convertTo0to1(float(item["value"])));
 }
 if(sr>0)o.each([&](int id,int type){slots[id]->prepare(type,sr);});publish(o);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
#include "OutputRail.h"
#include "ModuleIcons.h"
struct Row:Component,SettableTooltipClient,private Timer{
 double openedAt=0;
 void timerCallback()override{
  float t=jlimit(0.f,1.f,float((Time::getMillisecondCounterHiRes()-openedAt)/125.0));
  body->setAlpha(.64f+.36f*t*(2-t));
  if(t>=1){body->setAlpha(1);stopTimer();}
 }
 int kind=0;bool folded=false;String uid;
 std::function<void()> toggle;
 std::function<void(int)> preview;
 void collapse(bool small){
  stopTimer();body->setAlpha(1);
  if(folded&&!small&&isShowing()){openedAt=Time::getMillisecondCounterHiRes();body->setAlpha(.64f);startTimerHz(60);}
  folded=small;body->setVisible(!small);
  rail.setCompact(small);
  rail.setBounds(small?Rectangle<int>(258,0,352,34):Rectangle<int>(1000,34,96,body->getHeight()));
  setSize(1096,small?34:34+body->getHeight());repaint();
 }
 TextButton presets{"Presets"};ResetButton autoGain{"Auto Gain"};
 std::unique_ptr<Bound<Tree::ButtonAttachment>> matchLink;
 OutputRail rail;
 Rack& r;int id,index;TextButton copy{"Duplicate"},up{"Up"},down{"Down"},del{"Remove"};std::unique_ptr<Component> body;
 std::function<int(int)> destination;String caption;
 Row(Rack& rack,int slot,int type,int i,int count):rail(rack,slot,type),r(rack),id(slot),index(i){
 auto& s=*r.slots[id];kind=type;uid=s.uid;setTooltip("Click the heading to fold or expand. Drag it to move this effect.");setColour(0x2345678,marks::tint(kind));int h=152;
 if(type==0)body=std::make_unique<sweep::Face>(s.filter);
 else if(type==1){body=std::make_unique<Panel>(s);h=178;}
 else if(type==2){body=std::make_unique<Strip>(s.conv);h=214;}else if(type==8){body=std::make_unique<CompressorPanel>(s.extra);h=224;}else{auto panel=std::make_unique<fx5::Face>(s.extra,type);h=panel->height();body=std::move(panel);}
#if INFINITY_EMBEDDED_SUITE
 const auto typedEntry=[](Slider& slider,const char* name,const char* unit){
  slider.setName(name);slider.getProperties().set("rackEntryUnit",unit);
 };
 if(auto* p=dynamic_cast<Panel*>(body.get()))typedEntry(p->s[0],"Rack chorus rate","rate");
 if(auto* p=dynamic_cast<Strip*>(body.get()))typedEntry(p->knobs[2],"Rack convolver attack","ms");
 if(auto* p=dynamic_cast<fx5::Face*>(body.get())){
  if(type==3)typedEntry(p->controls[4]->knob,"Rack distortion filter frequency","frequency");
  if(type==9){
   typedEntry(p->controls[2]->knob,"Rack left delay time","ms");
   typedEntry(p->controls[3]->knob,"Rack right delay time","ms");
  }
  if(type==11)typedEntry(p->controls[2]->knob,"Rack phaser rate","rate");
  if(type==12)typedEntry(p->controls[2]->knob,"Rack flanger rate","rate");
 }
#endif
 caption=String(i+1).paddedLeft('0',2);
 if(auto* p=dynamic_cast<sweep::Face*>(body.get())){p->off.setVisible(false);p->knobs[6].setVisible(false);}
 if(auto* p=dynamic_cast<Panel*>(body.get())){p->off.setVisible(false);p->s[6].setVisible(false);p->title[6].setVisible(false);}
 if(auto* p=dynamic_cast<Strip*>(body.get())){p->off.setVisible(false);p->knobs[8].setVisible(false);p->labels[8].setVisible(false);}
 if(auto* p=dynamic_cast<CompressorPanel*>(body.get()))p->off.setVisible(false);
 if(auto* p=dynamic_cast<fx5::Face*>(body.get()))for(int i:{0,1}){auto& c=*p->controls[i];c.label.setVisible(false);c.menu.setVisible(false);c.knob.setVisible(false);}
 addAndMakeVisible(presets);addAndMakeVisible(autoGain);
 presets.setBounds(708,4,90,26);autoGain.setBounds(614,4,90,26);
 presets.setTooltip("Save, load, copy or paste this module");
 autoGain.setTooltip("Match average loudness while keeping output trim available. Leave off for intentional cuts or rhythmic silence.");
 autoGain.setClickingTogglesState(true);
 if(Slot::defaultMatch(type))autoGain.resetValue=1.f;
 matchLink=std::make_unique<Bound<Tree::ButtonAttachment>>(r.state,prefix(id)+"matchGain",autoGain);
 addAndMakeVisible(rail);rail.setBounds(1000,34,96,h);
 setSize(1096,h+34);addAndMakeVisible(*body);body->setBounds(0,34,1000,h);
 for(auto* b:{&copy,&up,&down,&del}){addAndMakeVisible(b);b->getProperties().set("tool",true);b->setTooltip(b->getButtonText()+" module");}
 copy.setBounds(806,4,40,26);copy.setEnabled(count<Order::capacity);copy.onClick=[this,type]{r.add(type,id);};
 up.setBounds(850,4,40,26);down.setBounds(894,4,40,26);del.setBounds(938,4,40,26);
 up.setEnabled(i>0);down.setEnabled(i+1<count);
 up.onClick=[this]{r.move(id,index-1);};down.onClick=[this]{r.move(id,index+1);};del.onClick=[this]{r.remove(id);};
 }
 void paint(Graphics& g)override{g.fillAll(Colour(0xff141619));Hardware::panel(g,0,0,1096,34,0xff34383d,0xff24272b);Hardware::engravedTitle(g,caption);marks::draw(g,kind);
 {Graphics::ScopedSaveState save(g);g.addTransform(AffineTransform::translation(63,0));Hardware::engravedTitle(g,folded&&kind==7?String("MULTIBAND ADV."):effects[kind].toUpperCase());}
 g.setColour(Colour(0xffd0d9e2));Path arrow;
 if(folded){arrow.startNewSubPath(1044,12);arrow.lineTo(1049,17);arrow.lineTo(1044,22);}
 else{arrow.startNewSubPath(1041,15);arrow.lineTo(1046,20);arrow.lineTo(1051,15);}
 g.strokePath(arrow,PathStrokeType(1.5f));g.setColour(marks::tint(kind));g.fillRect(8,8,3,18);g.setColour(Colour(0x88c4d4e0));if(!folded)for(int j=0;j<3;j++)g.drawHorizontalLine(13+j*4,490,512);}
 void mouseDrag(const MouseEvent& e)override{if(e.getDistanceFromDragStart()>4&&preview)preview(getY()+e.y);}
 void mouseUp(const MouseEvent& e)override{
  if(preview)preview(-99999);
  if(e.getDistanceFromDragStart()>4&&destination)r.move(id,destination(getY()+e.y));
  else if(e.y>=0&&e.y<34&&toggle)toggle();
 }
};
#include "OrbitalMark.h"
struct Editor:AudioProcessorEditor,Timer{
 bool showBranding=true;
 // Infinity's recalled effects live in the same scrolling rack. Their original
 // host parameters and processing order are retained for project compatibility.
 bool embeddedRack=false;

 TextButton foldAll{"Fold all"};
 int layoutSeen=-1;bool sizing=false;
 void syncLayout(){
  int z,h;
  {ScopedLock lock(r.edit);if(layoutSeen==r.layoutRevision)return;
   layoutSeen=r.layoutRevision;z=r.uiZoom;h=r.uiHeight;}
  zoom.setSelectedId(z,dontSendNotification);setZoom(z,h);
 }
 void remember(Row& row,bool folded){
  row.collapse(folded);ScopedLock lock(r.edit);
  if(folded)r.foldedIds.addIfNotAlreadyThere(row.uid);else r.foldedIds.removeString(row.uid);
 }
 void updateFoldButton(){
  foldAll.setEnabled(!rows.empty());
  foldAll.setButtonText(!rows.empty()&&std::all_of(rows.begin(),rows.end(),[](auto& row){return row->folded;})?"Expand all":"Fold all");
 }
 ComboBox zoom;float scale=1;
 struct Marker:Component{void paint(Graphics& g)override{g.fillAll(Colour(0xff65c8ff));}} marker;
 int logicalHeight()const{return roundToInt(getHeight()/scale);}
 void setZoom(int percent,int restoredHeight=0){
  int h=restoredHeight?restoredHeight:logicalHeight();sizing=true;scale=percent*.01f;
  int w=roundToInt(1188*scale);
  setResizeLimits(w,roundToInt(382*scale),w,roundToInt(1100*scale));
  setSize(w,roundToInt(jlimit(382,1100,h)*scale));resized();repaint();sizing=false;
  if(!restoredHeight){{ScopedLock lock(r.edit);r.uiZoom=percent;r.uiHeight=logicalHeight();}r.layoutChanged();}
 }
 void arrange(){
  int y=0;for(auto& row:rows){row->setTopLeftPosition(0,y);y+=row->getHeight()+4;}
  stack.setSize(1096,std::max(1,y));stack.repaint();
 }
 ComboBox qualityMenu;TextButton pin{"Lock"};
 Hardware skin;Rack& r;Component stack;Viewport view;TextButton add{"+ Add FX"};Label hint;std::vector<std::unique_ptr<Row>> rows;int seen=-1;bool end=false;
 TextButton preset{"Chains"};ResetButton protect{"Clip guard"};std::unique_ptr<FileChooser> picker;ResetSlider master[3];Label labels[3];std::unique_ptr<Bound<Tree::SliderAttachment>> links[3];std::unique_ptr<Bound<Tree::ButtonAttachment>> guardLink;
#if INFINITY_EMBEDDED_SUITE
 ::HelpTooltipWindow tips{this,650};
#else
 TooltipWindow tips{this,650};
#endif
 File folder(){return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("SpaceStack Preview").getChildFile("Chains");}
 File current,previous;
 MemoryBlock undoLoad;
 static Array<File> saved(const File& dir){
 auto list=dir.findChildFiles(File::findFiles,false,"*.stack");
 list.sort();return list;
 }
 void displayChain(File f){
 current=f;preset.setButtonText(f==File{}?"Chains":"Chains  /  "+f.getFileNameWithoutExtension());
 preset.setTooltip(f==File{}?"Save or load an effects chain":f.getFullPathName());
 }
 void warning(String message){AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"SpaceStack chains",message);}
 bool recall(File f){
 r.checkpoint();MemoryBlock old;r.captureState(old,false);
 if(!r.loadFile(f))return false;
 undoLoad.swapWith(old);previous=current;displayChain(f);view.setViewPosition(0,0);return true;
 }
 void revertLoad(){
 if(!undoLoad.getSize())return;
 r.checkpoint();r.restore(undoLoad.getData(),int(undoLoad.getSize()),false);undoLoad.reset();displayChain(previous);
 }
 void writeChain(File f){
 if(r.saveFile(f))displayChain(f);else warning("Could not save the chain. Try a different folder.");
 }
 void files(int id){
 auto dir=folder();dir.createDirectory();if(id==3){dir.revealToUser();return;}
 if(id==4){revertLoad();return;}
 picker=std::make_unique<FileChooser>(id==1?"Load chain":"Save chain as",dir,"*.stack");
 Component::SafePointer<Editor> self(this);
 picker->launchAsync(FileBrowserComponent::canSelectFiles|(id==1?FileBrowserComponent::openMode:FileBrowserComponent::saveMode),[self,id](const FileChooser& f){
 if(!self)return;auto file=f.getResult();if(file==File{})return;
 if(id==1){if(!self->recall(file))self->warning("Cannot open this chain. Check the file and version.");return;}
 file=file.withFileExtension("stack");
 if(!file.exists()){self->writeChain(file);return;}
 AlertWindow::showOkCancelBox(MessageBoxIconType::WarningIcon,"Replace saved chain?",file.getFullPathName(),"Replace","Cancel",self.getComponent(),ModalCallbackFunction::create([self,file](int ok){if(ok&&self)self->writeChain(file);}));
 });}
 #include "EditorTools.inc"
 Editor(Rack& rack):AudioProcessorEditor(rack),r(rack){
 addMouseListener(this,true);setupTools();setLookAndFeel(&skin);addAndMakeVisible(view);view.setViewedComponent(&stack,false);view.setScrollBarsShown(true,false);
 addAndMakeVisible(add);addAndMakeVisible(hint);hint.setJustificationType(Justification::centred);hint.setInterceptsMouseClicks(false,false);
 hint.setText("Choose + Add FX to start your chain.",dontSendNotification);
 addAndMakeVisible(qualityMenu);addAndMakeVisible(pin);
 qualityMenu.addItem("Draft  1x",2);qualityMenu.addItem("High  2x",3);qualityMenu.addItem("Ultra  4x",5);qualityMenu.addItem("Legacy",1);
 qualityMenu.setName("Quality");qualityMenu.setTooltip("Distortion quality. High uses 2x, Ultra uses 4x. Change with playback stopped so the host can realign latency.");
 pin.setTooltip("Keep this quality when loading chains");pin.setClickingTogglesState(true);
 auto changeQuality=[this]{ScopedLock guard(r.edit);auto o=r.order;o.factor=qualityMenu.getSelectedId()-1;o.locked=pin.getToggleState();if(!quality::valid(o.factor))return;if(o.factor!=r.order.factor)r.publish(o);else{r.order.locked=o.locked;r.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));}};
 qualityMenu.onChange=changeQuality;pin.onClick=changeQuality;
 addAndMakeVisible(preset);addAndMakeVisible(protect);protect.setClickingTogglesState(true);guardLink=std::make_unique<Bound<Tree::ButtonAttachment>>(r.state,"Protect",protect);
 protect.setTooltip("Optional sample clip at -0.1 dBFS. No true-peak limiting.");
 for(int i=0;i<3;i++){auto& s=master[i];addAndMakeVisible(s);addAndMakeVisible(labels[i]);String id=StringArray{"Input","Wet","Output"}[i];labels[i].setFont(Hardware::type(12,.06f,true));labels[i].setText(id.toUpperCase(),dontSendNotification);
 s.setSliderStyle(Slider::LinearHorizontal);s.setTextBoxStyle(Slider::TextBoxRight,false,56,22);links[i]=std::make_unique<Bound<Tree::SliderAttachment>>(r.state,id,s);s.setTextValueSuffix(i==1?" %":" dB");}
 preset.setTooltip("Save or load an effects chain");
 preset.onClick=[this]{
 auto list=saved(folder());PopupMenu menu;
 menu.addItem(2,"Save chain as...");menu.addItem(1,"Load chain from file...");
 menu.addItem(3,"Open chains folder");menu.addItem(4,"Restore rack before last load",undoLoad.getSize()>0);
 PopupMenu factory;auto names=Rack::factoryNames();
 for(int j=0;j<names.size();j++){if(j&&j%3==0)factory.addSeparator();factory.addItem(10+j,names[j]);}
 menu.addSubMenu("Orbital Trance  /  Factory chains",factory);
 menu.addSeparator();menu.addSectionHeader("Saved chains");
 if(list.isEmpty())menu.addItem(5,"No saved chains yet",false);
 for(int i=0;i<list.size();++i)menu.addItem(100+i,list[i].getFileNameWithoutExtension(),true,list[i]==current);
 Component::SafePointer<Editor> self(this);
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&preset),[self,list](int i){
 if(!self||!i)return;
 if(i>=10&&i<22){
  auto& rack=self->r;rack.checkpoint();MemoryBlock old;rack.captureState(old,false);
  if(!rack.loadFactory(i-10)){self->warning("Could not load the factory chain.");return;}
  self->undoLoad.swapWith(old);self->previous=self->current;self->displayChain(File{});
  auto title=Rack::factoryNames()[i-10];self->preset.setButtonText(title.upToFirstOccurrenceOf("   /",false,false));
  self->preset.setTooltip("Chains  /  "+title);self->view.setViewPosition(0,0);return;
 }
 if(i>=100){if(!self->recall(list[i-100]))self->warning("Could not load the selected chain.");}
 else self->files(i);
 });};
 add.onClick=[this]{PopupMenu m;for(int i=0;i<effects.size();i++){
  m.addItem(i+1,effects[i]);}
 Component::SafePointer<Editor> self(this);m.showMenuAsync(PopupMenu::Options().withTargetComponent(&add),[self](int i){if(!self||!i)return;self->end=true;self->r.add(i-1);});};
 marker.setInterceptsMouseClicks(false,false);stack.addChildComponent(marker);
 addAndMakeVisible(zoom);zoom.setTooltip("Interface size");zoom.setName("Interface size");
 for(int n:{75,100,125,150,200})zoom.addItem(String(n)+"%",n);
 addAndMakeVisible(foldAll);foldAll.setBounds(876,64,108,26);
 foldAll.setTooltip("Show or hide all effect controls. Audio keeps playing.");
 foldAll.onClick=[this]{
  bool fold=std::any_of(rows.begin(),rows.end(),[](auto& row){return !row->folded;});
  for(auto& row:rows)remember(*row,fold);
  arrange();updateFoldButton();r.layoutChanged();
 };
 add.setTooltip("Add an effect to the end of the chain. Drag its heading to move it.");
 undo.setTooltip("Undo the last edit on this comparison side.");
 redo.setTooltip("Reapply the last undone edit on this side.");
 master[0].setTooltip("Adjust the signal entering the whole chain.");
 master[1].setTooltip("Blend the original signal with the processed chain.");
 master[2].setTooltip("Adjust the final level before Clip guard.");
 zoom.onChange=[this]{setZoom(zoom.getSelectedId());};
 setResizable(true,true);setSize(1188,382);syncLayout();timerCallback();startTimerHz(25);
 }
 ~Editor()override{removeMouseListener(this);stopTimer();view.setViewedComponent(nullptr,false);rows.clear();setLookAndFeel(nullptr);}
 static void tidy(Component& c){
 if(bool(c.getProperties()["infinityNativeEffects"]))return;
 if(auto* s=dynamic_cast<Slider*>(&c)){
 if(s->getTooltip().isEmpty())s->setTooltip("Drag to adjust. Shift for fine control. Right-click to reset. Click the value to type.");
 // Preserve the host parameter mapping and saved automation. Adjust pointer travel only.
 if(s->isRotary())s->setMouseDragSensitivity(310);
 s->setVelocityModeParameters(.13,0,0,true,ModifierKeys::shiftModifier);
 s->setTextBoxIsEditable(true);
 s->textFromValueFunction=[](double x){double a=std::abs(x);int digits=a>=100?0:a>=10?1:a>=1?2:3;
 String text(std::abs(x)<.0005?0.:x,digits);
 if(digits>0)text=text.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
 return text;};
#if INFINITY_EMBEDDED_SUITE
 const auto unit=s->getProperties()["rackEntryUnit"].toString();
 if(unit=="rate"){
  s->textFromValueFunction=[](double rate){return String(rate,rate<1?3:2)+" Hz";};
  s->valueFromTextFunction=[](const String& text){return ::timingui::frequencyFromText(text);};
 }else if(unit=="ms"){
  s->textFromValueFunction=[](double ms){return String(ms,ms<10?2:1)+" ms";};
  s->valueFromTextFunction=[](const String& text){
   const auto entry=text.trim().toLowerCase();
   return entry.contains("ms")||(!entry.endsWith("s")&&!entry.contains("sec"))?entry.getDoubleValue():1000*::timingui::secondsFromText(entry);
  };
 }else if(unit=="frequency"){
  s->textFromValueFunction=[](double hz){return hz>=1000?String(hz/1000,2)+" kHz":String(hz,0)+" Hz";};
  s->valueFromTextFunction=[](const String& text){return text.getDoubleValue()*(text.containsIgnoreCase("khz")?1000:1);};
 }
#endif
 s->setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);s->setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);s->updateText();return;}
 for(auto* child:c.getChildren())tidy(*child);}
 void resized()override{
 if(!sizing&&layoutSeen>=0){
  bool changed=false;
  {ScopedLock lock(r.edit);int h=jlimit(382,1100,logicalHeight());
   if(layoutSeen==r.layoutRevision&&r.uiHeight!=h){r.uiHeight=h;changed=true;}}
  if(changed)r.layoutChanged();
 }
 for(Component* child:getChildren())if(!dynamic_cast<ResizableCornerComponent*>(child))child->setTransform(AffineTransform::scale(scale));
 if(embeddedRack){
  for(auto* control:std::array<Component*,8>{&zoom,&preset,&protect,&a,&b,&undo,&redo,&copyBank})control->setVisible(false);
  for(int i=0;i<3;++i){master[i].setVisible(false);labels[i].setVisible(false);}
  const bool inserts=!rows.empty();qualityMenu.setVisible(inserts);pin.setVisible(inserts);
  view.setBounds(36,94,1116,logicalHeight()-106);add.setBounds(387,12,143,34);qualityMenu.setBounds(543,12,146,34);pin.setBounds(697,12,60,34);hint.setBounds(36,logicalHeight()/2-21,1116,42);return;
 }
 zoom.setBounds(665,logicalHeight()-44,94,29);
 view.setBounds(36,94,1116,logicalHeight()-154);qualityMenu.setBounds(543,12,146,34);pin.setBounds(697,12,60,34);preset.setBounds(768,12,198,34);protect.setBounds(555,logicalHeight()-44,101,29);for(int i=0;i<3;i++){labels[i].setBounds(45+169*i,logicalHeight()-42,54,26);master[i].setBounds(96+169*i,logicalHeight()-42,114,26);}add.setBounds(387,12,143,34);hint.setBounds(0,logicalHeight()/2+int(.68f*std::min(154.f,(logicalHeight()-197)/1.42f)),1188,42);}
 void timerCallback()override{
 syncLayout();if(!embeddedRack)refreshTools();repaint(roundToInt(776*scale),getHeight()-roundToInt(59*scale),roundToInt(375*scale),roundToInt(59*scale));int rev=r.revision.load();if(rev==seen)return;seen=rev;auto o=r.snapshot();qualityMenu.setSelectedId(o.factor+1,dontSendNotification);pin.setToggleState(o.locked,dontSendNotification);int old=view.getViewPositionY();marker.setVisible(false);rows.clear();int y=0;
 o.each([&](int id,int type){auto row=std::make_unique<Row>(r,id,type,int(rows.size()),o.count);
 auto* item=row.get();item->presets.onClick=[this,item]{moduleMenu(*item);};
 {ScopedLock lock(r.edit);if(r.foldedIds.contains(item->uid))item->collapse(true);}
 item->toggle=[this,item]{
  remember(*item,!item->folded);arrange();updateFoldButton();r.layoutChanged();
 };
 item->destination=[this,item](int point){int k=0;for(auto& q:rows)if(q.get()!=item&&point>q->getY()+q->getHeight()/2)++k;return k;};
 item->preview=[this](int point){
  if(point==-99999){marker.setVisible(false);return;}
  int line=0;for(auto& q:rows)if(point>q->getY()+q->getHeight()/2)line=q->getBottom()+1;
  marker.setBounds(0,line,1096,2);marker.setVisible(true);marker.toFront(false);
 };
 stack.addAndMakeVisible(*row);row->setTopLeftPosition(0,y);y+=row->getHeight()+4;rows.push_back(std::move(row));});
 updateFoldButton();tidy(*this);arrange();if(embeddedRack)resized();view.setViewPosition(0,end?stack.getHeight():old);end=false;hint.setVisible(o.count==0);add.setEnabled(o.count<Order::capacity);repaint();}
 void mouseDown(const MouseEvent& e)override{if(!embeddedRack)r.checkpoint();
 if(e.mods.isPopupMenu()&&dynamic_cast<Label*>(e.originalComponent)){
  if(auto* s=e.originalComponent->findParentComponentOfClass<ResetSlider>())
   if(s->parameter)resetMenu(*s,{s->parameter});
 }
 if(e.originalComponent==this&&e.y>getHeight()-60*scale)r.overload=false;}
 void paint(Graphics& g)override{g.addTransform(AffineTransform::scale(scale));Hardware::panel(g,36,0,1116,logicalHeight(),0xff202326,0xff141619);
 for(int x:{0,1152}){Hardware::carbon(g,x,36,logicalHeight());g.setColour(Colour(0x66000000));g.drawRect(x,0,36,logicalHeight(),2);}
 g.addTransform(AffineTransform::translation(36,0));
 if(!embeddedRack){int y=logicalHeight()-59;Hardware::panel(g,0,y,1116,59,0xff222529,0xff121416);
 Hardware::glass(g,739,y+4,357,51);
 g.setColour(Colour(0x44577285));g.drawRoundedRectangle(739,y+4,357,51,5,.8f);
 g.setFont(Hardware::type(10,.01f));g.setColour(Colour(0xffabbac5));
 for(int d:{60,48,36,24,12,6,0})g.drawText(d?"-"+String(d):String("0"),roundToInt(1020-228*d/60.f)-12,y+21,24,13,Justification::centred);
 g.drawText("dBFS",1037,y+21,48,13,Justification::centredRight);
 g.setFont(Hardware::type(12,.05f,true));
 for(int i=0;i<2;i++){double d=20*std::log10(std::max(1e-6f,i?r.rms.load():r.peak.load()));int h=y+13+24*i;
 g.setColour(Colour(0xffe2d8cb));g.drawText(i?"RMS":"PEAK",741,h-7,47,19,Justification::centred);g.drawText(d<-90?String("--"):String(d,1),1036,h-7,49,19,Justification::centredRight);
 Hardware::outputMeter(g,792,h,228,5,float(d),false,!i&&r.overload.load());}}
 Hardware::panel(g,0,0,1116,59,0xff24272b,0xff131518);

 if(showBranding)badge::draw(g,23,4,52);
 else {g.setFont(Hardware::type(22,.07f,true));g.setColour(Colour(0xffd9e4eb));g.drawText(embeddedRack?"MAIN FX RACK":"EFFECTS RACK",23,12,300,35,Justification::centredLeft);}
 if(rows.empty()){
 float size=std::min(154.f,(logicalHeight()-197)/1.42f);
 Hardware::panel(g,0,94,1116,logicalHeight()-(embeddedRack?106:154),0xff1c1c1e,0xff080809);
 if(showBranding)badge::draw(g,558-.5f*size,logicalHeight()*.5f-.71f*size-17,size,true);
 }
 Hardware::panel(g,0,60,1116,34,0xff212429,0xff181a1d);
 if(embeddedRack){g.setFont(Hardware::type(11,.02f));g.setColour(Colour(0xffb9cbd6));g.drawText("SYNTH  >  RACK INSERTS  >  MASTER",23,64,800,26,Justification::centredLeft);}
 if(showBranding)orbital::draw(g,953,13,130);}
};
AudioProcessorEditor* Rack::createEditor(){return new Editor(*this);}
#ifndef INFINITY_EMBEDDED_SUITE
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Rack();}
#endif

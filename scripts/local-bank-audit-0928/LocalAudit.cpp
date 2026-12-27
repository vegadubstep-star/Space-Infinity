#include "../../native-vst3/Source/PluginProcessor.h"
#include <iostream>
#include <cmath>
#include <vector>
#include <algorithm>
#include <chrono>
#include <stdexcept>
namespace {
void need(bool passed,const juce::String& msg){if(!passed)throw std::runtime_error(msg.toStdString());}
void set(SpaceInfinityProcessor& p,const juce::String& id,float value){auto* a=p.state.getParameter(id);need(a!=nullptr,"Missing parameter "+id);a->setValueNotifyingHost(a->convertTo0to1(value));}
struct Biquad {double b0,b1,b2,a1,a2,z1=0,z2=0;double tick(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}};
// ITU-R BS.1770 K weighting at the fixed 48 kHz authoring rate; stereo weights 1,1.
struct Meter {
    std::array<Biquad,2> shelf{{{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585},{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585}}};
    std::array<Biquad,2> high{{{1,-2,1,-1.99004745483398,.99007225036621},{1,-2,1,-1.99004745483398,.99007225036621}}};
    std::array<double,19200> ring{};std::vector<double> windows;double sum=0;int position=0,window=19200,hop=4800;
    explicit Meter(int frames=19200):window(frames),hop(std::max(1,frames/4)){}
    void tick(float l,float r){const double a=high[0].tick(shelf[0].tick(l)),b=high[1].tick(shelf[1].tick(r)),e=a*a+b*b;sum+=e-ring[size_t(position%window)];ring[size_t(position%window)]=e;++position;if(position>=window&&(position-window)%hop==0)windows.push_back(std::max(0.0,sum/window));}
    static double db(double x){return -.691+10*std::log10(std::max(1.e-30,x));}
    double loudness()const{double total=0;int count=0;for(auto e:windows)if(db(e)>=-70){total+=e;++count;}if(!count)return -150;const double gate=std::max(-70.0,db(total/count)-10);total=0;count=0;for(auto e:windows)if(db(e)>=gate){total+=e;++count;}return count?db(total/count):-150;}
};
struct Clock final:juce::AudioPlayHead{
 double bpm=140; int64_t pos=0;
 juce::Optional<PositionInfo> getPosition()const override{
  PositionInfo p;p.setBpm(bpm);p.setTimeInSamples(pos);p.setTimeInSeconds(double(pos)/48000.0);p.setPpqPosition(double(pos)*bpm/(48000.0*60.0));p.setIsPlaying(true);return p;
 }
};
struct Event{int frame,pitch,velocity;};
struct Test{juce::String name;int scene;bool dry;int block;bool stress;};
juce::var measure(SpaceInfinityProcessor& p,const juce::MemoryBlock& state,const juce::String& cat,double bpm,const Test& t,const juce::File& wav){
 auto x=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));need(x!=nullptr,"Invalid state");
 p.setStateInformation(state.getData(),int(state.getSize()));
 need(p.state.state.getProperty("presetDisplayName").toString()==x->getStringAttribute("presetDisplayName"),"State did not load");
 // Every explicit non-rack setting must round-trip; absent and sparse values are not forced.
 int explicitParams=0;
 for(auto* child:x->getChildIterator()){
  if(!child->hasTagName("PARAM")||!child->hasAttribute("value"))continue;
  const auto id=child->getStringAttribute("id");if(id.startsWith("SS_"))continue;
  auto* raw=p.state.getRawParameterValue(id);if(!raw)continue;
  auto* pp=p.state.getParameter(id);if(!pp)continue;
  const auto expected=pp->convertFrom0to1(pp->convertTo0to1(float(child->getDoubleAttribute("value"))));
  need(std::abs(raw->load()-expected)<=std::max(1.e-4f,std::abs(expected)*2.e-5f),"Native parameter mismatch: "+id);++explicitParams;
 }
 if(t.dry){p.suiteFx().reset();for(const char* id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled"})set(p,id,0);}
 Clock clock;clock.bpm=bpm;p.setPlayHead(&clock);
 if(t.scene>=0){for(int m=0;m<4;++m){float v=t.scene==4?1.f:(m==t.scene?1.f:0.f);set(p,"freeMacro"+juce::String(m),v);set(p,"macro"+juce::String(m),v);}}
 p.prepareToPlay(48000,t.block);need(p.rateArchitectureForTesting()==1&&!p.nativeEdgeQualityRequestedForTesting(),"Mismatch with shipped render architecture");
 const bool bass=cat.equalsIgnoreCase("Bass"),pad=cat.containsIgnoreCase("Pad")||cat.containsIgnoreCase("Choir"),chords=pad||cat.containsIgnoreCase("Keys")||cat.containsIgnoreCase("Stab");
 const int root=bass?40:60;const double beat=60.0/bpm;
 const double seconds=pad?10.0:6.0;const int frames=int(seconds*48000);std::vector<Event> events;
 auto note=[&](double time,double duration,int pitch,int vel,bool chord){
  const std::vector<int> steps=chord?std::vector<int>{0,3,7,12}:std::vector<int>{0};
  for(int k:steps){events.push_back({int(time*48000),pitch+k,vel});events.push_back({int((time+duration)*48000),pitch+k,0});}
 };
 if(t.stress){ // overlapping retriggers and registers; bass remains monophonic/offbeat
  for(int j=0;j<8;++j)note(j*beat*.5,beat*.86,root+(j%3==0?12:j%3==1?-5:0),127,!bass);
  note(beat*4.8,pad?3:beat*1.5,root-12,127,!bass);note(beat*5.3,pad?2.9:beat*1.3,root,127,!bass);
 }else if(pad){note(.04,3.8,root,100,true);note(3.3,2.5,root+5,110,true);}
 else if(bass){for(int j=0;j<12;++j)note((j+.5)*beat*.5,beat*.30,root+(j%4==3?7:0),j%3==0?116:100,false);}
 else if(cat.containsIgnoreCase("Arp")){note(.03,beat*6,root,105,true);note(beat*6.5,beat*3,root+5,110,true);}
 else {for(int j=0;j<6;++j)note(j*beat*.5,beat*.32,root+(j%3==1?3:j%3==2?7:0),100+j*3,chords);note(beat*3.5,beat*2.0,root+7,110,chords);}
 std::sort(events.begin(),events.end(),[](auto a,auto b){if(a.frame!=b.frame)return a.frame<b.frame;return a.velocity<b.velocity;});
 Meter meter,noteMeter(2400);juce::AudioBuffer<float> audio(2,t.block);
 juce::dsp::Oversampling<float> tpMeter(2,2,juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple);tpMeter.initProcessing(t.block);
 juce::AudioBuffer<float> audition;if(wav!=juce::File{})audition.setSize(2,frames);
 juce::dsp::FFT fft(11);std::array<std::array<float,4096>,2> spec{};std::array<double,48> bands{},contour{};int fill=0;double peak=0,tp=0,raw=0,energy=0,mid=0,side=0,step=0,priorL=0,priorR=0;std::vector<double> timings;size_t next=0;int missed=0;
 p.takeOutputPeak();
 for(int pos=0;pos<frames;pos+=t.block){
  const int n=std::min(t.block,frames-pos);audio.setSize(2,n,false,false,true);audio.clear();juce::MidiBuffer midi;
  while(next<events.size()&&events[next].frame<pos+n){auto e=events[next++];midi.addEvent(e.velocity?juce::MidiMessage::noteOn(1,e.pitch,juce::uint8(e.velocity)):juce::MidiMessage::noteOff(1,e.pitch),e.frame-pos);}
  clock.pos=pos;auto start=std::chrono::steady_clock::now();p.processBlock(audio,midi);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();timings.push_back(ms);missed+=ms>1000.0*n/48000.0;
  raw=std::max(raw,double(p.takeOutputPeak()));
  if(audition.getNumSamples())for(int ch=0;ch<2;++ch)audition.copyFrom(ch,pos,audio,ch,0,n);
  auto up=tpMeter.processSamplesUp(juce::dsp::AudioBlock<const float>(audio));for(size_t ch=0;ch<up.getNumChannels();++ch)for(size_t j=0;j<up.getNumSamples();++j)tp=std::max(tp,double(std::abs(up.getSample(int(ch),int(j)))));
  for(int i=0;i<n;++i){double l=audio.getSample(0,i),r=audio.getSample(1,i);need(std::isfinite(l)&&std::isfinite(r),"Nonfinite audio");meter.tick(float(l),float(r));noteMeter.tick(float(l),float(r));contour[size_t(std::min(47,(pos+i)*48/frames))]+=(l*l+r*r)*.5;
   spec[0][size_t(fill)]=float(l);spec[1][size_t(fill)]=float(r);
   if(++fill==2048){for(auto& channel:spec){for(int j=0;j<2048;++j)channel[size_t(j)]*=.5f-.5f*std::cos(2*juce::MathConstants<float>::pi*j/2047);fft.performFrequencyOnlyForwardTransform(channel.data());for(int j=1;j<1024;++j){double hz=j*48000.0/2048;int idx=juce::jlimit(0,47,int(std::log(hz/20)/std::log(20000.0/20)*48));bands[size_t(idx)]+=double(channel[size_t(j)])*channel[size_t(j)];}channel.fill(0);}fill=0;}
   peak=std::max({peak,std::abs(l),std::abs(r)});energy+=(l*l+r*r)*.5;mid+=(l+r)*(l+r)*.25;side+=(l-r)*(l-r)*.25;step=std::max({step,std::abs(l-priorL),std::abs(r-priorR)});priorL=l;priorR=r;}
 }
 if(audition.getNumSamples()){wav.getParentDirectory().createDirectory();need(!wav.existsAsFile(),"Audition file exists");auto out=wav.createOutputStream();juce::WavAudioFormat f;std::unique_ptr<juce::AudioFormatWriter>w(f.createWriterFor(out.release(),48000,2,24,{},0));need(w&&w->writeFromAudioSampleBuffer(audition,0,frames),"Cannot write audition");}
 need(energy>1.e-10&&raw>0&&peak>0,"Silent/no pre-safety measurement");p.releaseResources();p.setPlayHead(nullptr);std::sort(timings.begin(),timings.end());
 auto* out=new juce::DynamicObject;
 auto profile=[](const auto& values){double total=0;for(double v:values)total+=v;juce::Array<juce::var> result;for(double v:values)result.add(std::sqrt(v/std::max(1.e-30,total)));return result;};
 out->setProperty("spectrum_profile",profile(bands));out->setProperty("envelope_profile",profile(contour));
 out->setProperty("test",t.name);out->setProperty("bpm",bpm);out->setProperty("block",t.block);out->setProperty("explicit_parameters",explicitParams);out->setProperty("lufs",meter.loudness());out->setProperty("active_level_db",noteMeter.loudness());out->setProperty("peak",peak);out->setProperty("true_peak_4x",tp);out->setProperty("pre_safety_peak",raw);out->setProperty("rms",std::sqrt(energy/frames));out->setProperty("mono_energy_fraction",mid/std::max(1.e-30,mid+side));out->setProperty("max_step",step);out->setProperty("max_ms",timings.back());out->setProperty("p99_ms",timings[size_t(.99*(timings.size()-1))]);out->setProperty("misses",missed);out->setProperty("callbacks",int(timings.size()));return juce::var(out);
}
juce::MemoryBlock member(juce::ZipFile& z,const juce::String& path,int64_t max){int i=z.getIndexOfFileName(path);auto* e=i<0?nullptr:z.getEntry(i);need(e&&e->uncompressedSize>0&&e->uncompressedSize<=max,"Invalid member size");std::unique_ptr<juce::InputStream> s(z.createStreamForEntry(i));juce::MemoryBlock b;need(s&&s->readIntoMemoryBlock(b,e->uncompressedSize)==e->uncompressedSize,"Invalid member");return b;}
void writeReport(const juce::File& dest,const juce::var& rows,int expected,const juce::String& hash){auto* report=new juce::DynamicObject;report->setProperty("bank_sha256",hash);report->setProperty("expected",expected);report->setProperty("completed",rows.size());report->setProperty("render_rate","48000 host / exact shipped native rate");report->setProperty("presets",rows);need(dest.replaceWithText(juce::JSON::toString(juce::var(report))),"Cannot write report");}
int run(const juce::File& bank,const juce::File& out,bool smoke){
 need(bank.existsAsFile(),"Bank ZIP missing");need(out.createDirectory().wasOk(),"Cannot create report directory");
 need(!out.getChildFile("Measurements.json").existsAsFile(),"Use a new empty output directory");
 juce::ZipFile z(bank);auto manifest=member(z,"Bank.json",1024*1024);
 auto data=juce::JSON::parse(manifest.toString());auto* list=data["presets"].getArray();need(list&&list->size()>0&&list->size()<=512,"Invalid bank manifest");
 auto hash=juce::SHA256(bank).toHexString();juce::Array<juce::var> rows;int count=0;juce::StringArray ids;
 for(const auto& row:*list){
  juce::String id=row["id"].toString(),cat=row["category"].toString();
  need(id.isNotEmpty()&&id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")&&!ids.contains(id),"Invalid or duplicate ID");ids.add(id);
  auto b=member(z,row["file"].toString(),128ll*1024*1024);need(juce::SHA256(b).toHexString()==row["sha256"].toString(),"Digest mismatch "+id);
  auto x=juce::AudioProcessor::getXmlFromBinary(b.getData(),int(b.getSize()));need(x&&x->hasTagName("PARAMETERS"),"Invalid preset");
  auto tags=x->getStringAttribute("tags")+" "+x->getStringAttribute("presetDisplayName");double bpm=tags.containsIgnoreCase("Makina")?170:tags.containsIgnoreCase("Hard Trance")?150:138;
  auto p=std::make_unique<SpaceInfinityProcessor>(out.getChildFile("ScratchLibrary"),false);
  auto* result=new juce::DynamicObject;result->setProperty("id",id);result->setProperty("sha256",row["sha256"]);result->setProperty("category",cat);result->setProperty("name",x->getStringAttribute("presetDisplayName"));juce::Array<juce::var> cases;
  try{
   cases.add(measure(*p,b,cat,bpm,{"wet",-1,false,512,false},out.getChildFile("Auditions").getChildFile(id+"-WET.wav")));
   cases.add(measure(*p,b,cat,bpm,{"dry",-1,true,512,false},out.getChildFile("Auditions").getChildFile(id+"-DRY.wav")));
   if(!smoke){cases.add(measure(*p,b,cat,bpm,{"overlap",-1,false,128,true},{}));
    for(int i=0;i<5;++i)cases.add(measure(*p,b,cat,bpm,{"macro"+juce::String(i),i,false,256,true},{}));}
   result->setProperty("success",true);
  }catch(const std::exception& ex){result->setProperty("success",false);result->setProperty("error",ex.what());}
  result->setProperty("cases",cases);rows.add(juce::var(result));writeReport(out.getChildFile("Measurements.json"),juce::var(rows),list->size(),hash);std::cout<<++count<<"/"<<list->size()<<" "<<id<<" "<<(bool(result->getProperty("success"))?"OK":"FAILED")<<std::endl;
 }
 for(const auto& row:rows)if(!(bool)row["success"])return 1;
 return 0;
}
}
int main(int argc,char** argv){try{juce::ScopedJuceInitialiser_GUI gui;if(argc<3){std::cerr<<"Usage: SpaceInfinityReview.exe <Bank.zip> <NewOutputFolder> [--smoke]\n";return 2;}return run(juce::File(argv[1]),juce::File(argv[2]),argc==4&&juce::String(argv[3])=="--smoke");}catch(const std::exception&e){std::cerr<<e.what()<<std::endl;return 1;}}

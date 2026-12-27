#pragma once
// Native sample-by-sample transition audit; the input fixture is synthetic and intentionally
// begins / ends away from zero so a broken onset, trim, loop or retirement is measurable.
#include <array>
#include <vector>
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace clickaudit {
inline void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
inline void put(SpaceInfinityProcessor& p,const char* id,float v){auto* a=p.state.getParameter(id);require(a!=nullptr,id);a->setValueNotifyingHost(a->convertTo0to1(v));}
inline void wav(const juce::File& f,const juce::AudioBuffer<float>& b,int sr){
 auto stream=f.createOutputStream();require(bool(stream),"audio stream");juce::WavAudioFormat format;
 auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),sr,2,24,{},0));require(bool(writer),"audio writer");stream.release();require(writer->writeFromAudioSampleBuffer(b,0,b.getNumSamples()),"audio write");
}
struct Spec{const char* name;int mode;bool sample,sub,loop,reverse,live,saw;float attack,release;};
inline int run(const juce::File& report){
 try{
 require(report.createDirectory().wasOk(),"report directory");
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityClicks",{});
 require(folder.createDirectory().wasOk(),"fixture directory");juce::ScopeGuard cleanup{[&]{folder.deleteRecursively();}};
 const auto fixture=folder.getChildFile("Fixture.wav");juce::AudioBuffer<float> raw(2,12017);
 for(int n=0;n<raw.getNumSamples();++n){const double t=double(n)/48000.;raw.setSample(0,n,float(.19*std::sin(juce::MathConstants<double>::twoPi*73*t+1.12)+.05*std::sin(juce::MathConstants<double>::twoPi*139*t+.7)));raw.setSample(1,n,float(.17*std::sin(juce::MathConstants<double>::twoPi*73*t+1.62)+.04*std::sin(juce::MathConstants<double>::twoPi*139*t+.3)));}
 wav(fixture,raw,48000);
 const Spec specs[]={
  {"sub-only-fast-mono",1,false,true,false,false,false,false,0,0},
  {"sub-only-poly-overlap",0,false,true,false,false,true,false,.002f,.03f},
  {"sub-legato",2,false,true,false,false,false,false,0,.15f},
  {"sampler-one-shot",0,true,false,false,false,false,false,0,0},
  {"sampler-trim-loop",1,true,false,true,false,false,false,0,.005f},
  {"sampler-reverse",0,true,false,false,true,false,false,0,.01f},
  {"sampler-live-trim-reverse",1,true,false,true,false,true,false,0,.005f},
  {"sampler-plus-sub",0,true,true,true,false,true,false,0,.03f},
  {"synth-sine-retrigger",1,false,false,false,false,true,false,0,0},
  {"synth-eight-unison",0,false,false,false,false,false,true,.001f,.15f}
 };
 int failures=0,total=0;
 auto csv=report.getChildFile("CLICK_AUDIT.csv").createOutputStream();require(bool(csv),"csv");
 csv->writeText("case,rate,block,peak,max_step,max_curvature,max_step_at_s,max_curvature_at_s,tail_rms,passed\n",false,false,nullptr);
 for(int rate:{44100,48000,96000})for(int block:{64,512})for(const auto& spec:specs){
  auto p=std::make_unique<SpaceInfinityProcessor>(folder.getChildFile(juce::String(++total)),false);
  p->loadPreset(0);
  if(spec.sample)require(p->importSample(fixture,true).wasOk(),"sample import");
  for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","analogueUpgrade","drive","filterInputDrive","soundLife","noiseLevel","analogueCharacter","motionDepth","lfodepth","ampVelocity","filterEnvAmount","presetTrim","presetReferenceGain","lowWeight","levelMatch","ampLong","padEnvelopeRange","ampHold","osc2Enabled","subLevel","routeA","routeB","routeSub","routeNoise"})put(*p,id,0);
  put(*p,"declickEnabled",1);put(*p,"outputSafety",1);put(*p,"gain",spec.saw?.20f:.45f);put(*p,"engineMode",0);put(*p,"voiceMode",float(spec.mode));put(*p,"manualUnison",1);
  put(*p,"wave",spec.saw?0.f:2.f);put(*p,"osc1Unison",spec.saw?8.f:1.f);put(*p,"osc1PhaseReset",1);put(*p,"osc1Rand",0);put(*p,"osc1Enabled",(!spec.sample&&!spec.sub)?1.f:0.f);put(*p,"mix",0);
  put(*p,"ampTimed",1);put(*p,"ampSustain",1);put(*p,"attack",spec.attack);put(*p,"release",spec.release);put(*p,"filterMode",5);put(*p,"cutoff",spec.saw?1100.f:16000.f);put(*p,"res",0);
  if(spec.saw)put(*p,"routeA",1);
  put(*p,"subEnabled",spec.sub?1.f:0.f);put(*p,"subLevel",spec.sub?.8f:0.f);put(*p,"subWave",0);put(*p,"subOctave",-1);put(*p,"sampleOscEnabled",spec.sample&&spec.sub?1.f:0.f);
  if(spec.sample){put(*p,"source",3);put(*p,"sampleRoot",48);put(*p,"sampleFidelity",1);put(*p,"sampleGain",-3);put(*p,"sampleLoop",spec.loop?1.f:0.f);put(*p,"sampleReverse",spec.reverse?1.f:0.f);put(*p,"sampleLoopFade",0);put(*p,"sampleStart",.11f);put(*p,"sampleEnd",.88f);}
  p->prepareToPlay(rate,block);
  using M=juce::MidiMessage;struct Event{int at;M m;};std::vector<Event> events;
  const auto add=[&](double at,M m){events.push_back({int(rate*at),m});};
  add(.038,M::noteOn(1,48,.85f));add(.107,M::noteOff(1,48));add(.113,M::noteOn(1,48,.85f));add(.174,M::noteOn(1,50,.72f));add(.203,M::noteOff(1,48));add(.257,M::noteOff(1,50));
  add(.315,M::noteOn(1,48,.85f));add(.398,M::noteOn(1,43,.7f));add(.472,M::noteOff(1,43));add(.53,M::noteOff(1,48));
  add(.61,M::noteOn(1,48,.85f));add(1.01,M::noteOff(1,48));
  const int len=rate*2;juce::AudioBuffer<float> all(2,len);all.clear();juce::AudioBuffer<float> b(2,block);
  size_t cursor=0;float peak=0,step=0,curve=0;int stepAt=0,curveAt=0;std::array<float,2> previous{},previousStep{};double tail=0;bool finite=true,edit1=false,edit2=false;
  for(int off=0;off<len;off+=block){
   int sz=std::min(block,len-off);b.setSize(2,sz,false,false,true);b.clear();juce::MidiBuffer m;
   while(cursor<events.size()&&events[cursor].at<off+sz){m.addEvent(events[cursor].m,events[cursor].at-off);++cursor;}
   if(spec.live&&off>=int(rate*.34)&&!edit1){edit1=true;if(spec.sample){put(*p,"sampleReverse",1);put(*p,"sampleStart",.32f);}if(spec.sub)put(*p,"subLevel",0);if(!spec.sample&&!spec.sub)put(*p,"gain",.15f);}
   if(spec.live&&off>=int(rate*.43)&&!edit2){edit2=true;if(spec.sample){put(*p,"sampleReverse",0);put(*p,"sampleEnd",.74f);}if(spec.sub)put(*p,"subLevel",.8f);if(!spec.sample&&!spec.sub)put(*p,"gain",.45f);}
   p->processBlock(b,m);
   for(int ch=0;ch<2;++ch){all.copyFrom(ch,off,b,ch,0,sz);for(int n=0;n<sz;++n){const float x=b.getSample(ch,n);finite=finite&&std::isfinite(x);peak=std::max(peak,std::abs(x));const float d=x-previous[size_t(ch)],dd=d-previousStep[size_t(ch)];if(std::abs(d)>step){step=std::abs(d);stepAt=off+n;}if(std::abs(dd)>curve){curve=std::abs(dd);curveAt=off+n;}previous[size_t(ch)]=x;previousStep[size_t(ch)]=d;if(off+n>=len-rate/4)tail+=double(x)*x;}}
  }
  // The low-frequency fixture has no legitimate impulse. The band-limited
  // saw has more HF so its threshold is deliberately different.
  const double tailRms=std::sqrt(tail/(2*(rate/4)));
  const bool pass=finite&&peak>.002f&&peak<.99f&&tailRms<.002&&step<std::max(.025f,peak*(spec.saw?.35f:.13f))&&curve<std::max(.005f,peak*(spec.saw?.25f:.055f));
  if(!pass)++failures;
  const juce::String line=juce::String(spec.name)+","+juce::String(rate)+","+juce::String(block)+","+juce::String(peak,8)+","+juce::String(step,8)+","+juce::String(curve,8)+","+juce::String(double(stepAt)/rate,7)+","+juce::String(double(curveAt)/rate,7)+","+juce::String(tailRms,9)+","+(pass?"PASS":"REVIEW");
  csv->writeText(line+"\n",false,false,nullptr);csv->flush();std::cout<<line<<std::endl;
  if(!pass||(rate==48000&&block==512))wav(report.getChildFile(juce::String(spec.name)+"-"+juce::String(rate)+"-"+juce::String(block)+".wav"),all,rate);
  p->releaseResources();
 }
 std::cout<<"CLICK_AUDIT_RESULT cases="<<total<<" failures="<<failures<<std::endl;
 return failures?201:0;
 }catch(const std::exception& e){std::cerr<<"CLICK_AUDIT_ERROR "<<e.what()<<std::endl;return 202;}
}
}

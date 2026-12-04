#pragma once
#include "Blend.h"
#include "WetEQ.h"
#include "Engine.h"
#include <SpaceStackIR.h>
namespace cv {
static const StringArray names{"Hall A","Hall B","Piano A","Piano B","Cab A","Cab B","Metallic A","Metallic B","Wood A","Wood B","User IR"};
static const StringArray bonus{"SmallRoom","GrandChamber","SilverPlate","GlassResonator","ReverseBloom","DarkVault","TranceCloud","Orbit165"};
static const char* keys[]={"size","irTone","attack","decay","damp","predelay","irgain","blend","trim","irHP","irLP","irWidth","irStart","irEnd","irBass","irMid","irTreble","irBassEdge","irTopEdge","irWetHP","irWetLP","irLowHz","irMidHz","irHighHz"};
static const StringArray divisions{"ms","1/64","1/32","1/16","1/8","1/4","1/2"};
inline void parameters(State::ParameterLayout& l,String pre){
 auto add=[&](int i,float a,float b,float d,const char* u){l.add(std::make_unique<AudioParameterFloat>(ParameterID{pre+keys[i],1},pre+"Convolve "+(i==1?String("Tone"):String(keys[i])),NormalisableRange<float>(a,b,.01f),d,AudioParameterFloatAttributes().withLabel(u)));};
 add(0,50,200,100,"%");add(1,-100,100,0,"%");add(2,0,1500,0,"ms");add(3,0,100,100,"%");add(4,0,100,0,"%");add(5,0,1000,0,"ms");add(6,-36,18,0,"dB");add(7,0,100,28,"%");add(8,-36,12,0,"dB");
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"ir",1},pre+"Impulse",names,0));
 l.add(std::make_unique<AudioParameterChoice>(ParameterID{pre+"division",1},pre+"Pre-delay sync",divisions,0));
 add(9,20,20000,20,"Hz");add(10,20,20000,20000,"Hz");add(11,0,200,100,"%");add(12,0,99,0,"%");add(13,1,100,100,"%");
 for(int i=14;i<17;i++)add(i,-15,15,0,"dB");
 add(17,40,900,220,"Hz");add(18,1000,16000,3200,"Hz");add(19,20,20000,20,"Hz");add(20,20,20000,20000,"Hz");for(int i=21;i<24;i++)add(i,0,20000,0,"Hz");
 for(auto id:{"minimum","cvOff","irReverse"})l.add(std::make_unique<AudioParameterBool>(ParameterID{pre+id,1},pre+id,false));
}
struct Pair{
 std::unique_ptr<impulse::FIR> f[4];
 explicit Pair(impulse::V* y,int n){for(int i=0;i<n;i++)f[i]=std::make_unique<impulse::FIR>(y[i]);}
 void run(float a,float b,float* out){
  if(f[3]){out[0]=f[0]->tick(a)+f[2]->tick(b);out[1]=f[1]->tick(a)+f[3]->tick(b);}
  else{out[0]=f[0]->tick(a);out[1]=f[1]->tick(b);}
 }
};
struct Unit:private Thread{
 WetTap wetTap;BlendPower power;ReturnEQ eq;
 State& st;double sr=48000;CriticalSection files;MemoryBlock user;String filename,status;std::array<float,140> graph{};std::atomic<int> revision{0};
 SpinLock gate;std::unique_ptr<Pair> current,next,ready,trash;int fade=0,span=1,pos=0,di=0;
 float dry[2][128]{};impulse::V line[2];double delay=0,wet=0,level=1,irGain=1;
 Unit(State& s):Thread("IR preparation"),st(s){}
 std::atomic<bool> cancelling{false};
 void requestStop(){cancelling.store(true);signalThreadShouldExit();notify();}
 void joinWorker(){requestStop();waitForThreadToExit(-1);}
 void park(){joinWorker();current.reset();next.reset();ready.reset();for(auto& x:line)impulse::V().swap(x);}
 ~Unit(){joinWorker();}
 float v(const char* id){return st.getRawParameterValue(id)->load();}
 void save(ValueTree& tree){ScopedLock lock(files);tree.setProperty("irName",filename,nullptr);tree.setProperty("irData",user.toBase64Encoding(),nullptr);}
 void restore(ValueTree& tree){ScopedLock lock(files);filename=tree["irName"].toString();user.reset();user.fromBase64Encoding(tree["irData"].toString());++revision;}
 void factory(int i){int bytes=0;auto name=bonus[i]+"_wav";auto ptr=::SpaceStackIRData::getNamedResource(name.toRawUTF8(),bytes);if(!ptr)return;
 {ScopedLock lock(files);user=MemoryBlock(ptr,size_t(bytes));filename=bonus[i];++revision;}
 auto* p=st.getParameter("ir");p->beginChangeGesture();p->setValueNotifyingHost(1);p->endChangeGesture();}
 // Validate an import before replacing the user's last working impulse.
 static bool validAudio(const MemoryBlock& data){
  if(!data.getSize()||data.getSize()>64000000)return false;
  AudioFormatManager fm;fm.registerBasicFormats();
  std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(std::make_unique<MemoryInputStream>(data,false)));
  if(!rd||!std::isfinite(rd->sampleRate)||rd->sampleRate<8000||rd->sampleRate>384000
    ||rd->lengthInSamples<1||rd->lengthInSamples>10*rd->sampleRate
    ||(rd->numChannels!=1&&rd->numChannels!=2&&rd->numChannels!=4))return false;
  AudioBuffer<float> b(int(rd->numChannels),4096);
  for(int64 pos=0;pos<rd->lengthInSamples;pos+=4096){
   int n=int(std::min<int64>(4096,rd->lengthInSamples-pos));
   if(!rd->read(b.getArrayOfWritePointers(),b.getNumChannels(),pos,n))return false;
   for(int c=0;c<b.getNumChannels();c++)for(int i=0;i<n;i++)if(!std::isfinite(b.getSample(c,i)))return false;
  }
  return true;
 }
 static bool validEmbedded(const ValueTree& t){
  auto text=t["irData"].toString();if(text.isEmpty()||text=="0.")return true;
  auto size=text.upToFirstOccurrenceOf(".",false,false);
  if(size.isEmpty()||size.length()>8||!size.containsOnly("0123456789")||size.getIntValue()>64000000)return false;
  MemoryBlock data;return data.fromBase64Encoding(text)&&data.toBase64Encoding()==text&&validAudio(data);
 }
 void load(File f){MemoryBlock data;if(f.getSize()>64000000||!f.loadFileAsData(data)){ScopedLock lock(files);status="Cannot read file (64 MB max)";return;}
 if(!validAudio(data)){ScopedLock lock(files);status="Invalid IR. Previous response retained.";return;}
 {ScopedLock lock(files);user.swapWith(data);filename=f.getFileName();++revision;}
 auto* p=st.getParameter("ir");p->beginChangeGesture();p->setValueNotifyingHost(1);p->endChangeGesture();}
 using Key=std::array<double,11>;
 Key key(){return {v("ir"),v("size"),v("irTone"),v("attack"),v("decay"),v("damp"),v("minimum"),double(revision.load()),v("irStart"),v("irEnd"),v("irReverse")};}
 std::unique_ptr<Pair> build(Key k){
 MemoryBlock data;String label;int idx=int(k[0]);if(idx==10){ScopedLock lock(files);data=user;label=filename;}
 else{label=names[idx];int bytes=0;auto name=label.removeCharacters(" ")+"_wav";auto* ptr=::SpaceStackIRData::getNamedResource(name.toRawUTF8(),bytes);if(ptr)data.append(ptr,bytes);}
 AudioFormatManager fm;fm.registerBasicFormats();
 std::unique_ptr<AudioFormatReader> rd;if(data.getSize())rd.reset(fm.createReaderFor(std::make_unique<MemoryInputStream>(data,false)));
 auto fail=[&](String reason){ScopedLock lock(files);status=reason+" (dry)";graph.fill(0);return std::unique_ptr<Pair>{};};
 if(!rd||!rd->numChannels||rd->sampleRate<8000||rd->lengthInSamples<1)return fail("Load a valid IR");
 if(!std::isfinite(rd->sampleRate)||rd->sampleRate>384000||(rd->numChannels!=1&&rd->numChannels!=2&&rd->numChannels!=4))return fail("Use mono, stereo or 4 channels");
 if(rd->lengthInSamples>rd->sampleRate*10)return fail("10 second maximum");
 int total=int(rd->lengthInSamples),start=std::min(total-1,int(total*k[8]*.01)),end=std::min(total,int(total*k[9]*.01));
 if(end<=start)return fail("End must follow start");
 int n=end-start,channels=rd->numChannels==4?4:2;AudioBuffer<float> audio(channels,n);audio.clear();
 if(!rd->read(audio.getArrayOfWritePointers(),channels,start,n))return fail("Decode failed");
 impulse::V y[4];for(int c=0;c<channels;c++){
 if(cancelling.load())return {};auto* a=audio.getWritePointer(rd->numChannels==1?0:c);
 if(!std::all_of(a,a+n,[](float x){return std::isfinite(x);}))return fail("Non-finite IR samples");impulse::V original(a,a+n);if(k[10])std::reverse(original.begin(),original.end());
 if(rd->sampleRate!=sr)original=impulse::resampleIR(original,sr/rd->sampleRate,&cancelling);if(cancelling.load())return {};
 y[c]=impulse::shape(original,k[1]/100,sr,k[2]/100,k[6]>.5,k[3]/1000,k[4]/100,k[5]/100,&cancelling);if(cancelling.load())return {};
 for(float x:y[c])if(!std::isfinite(x))return fail("Invalid samples");
 }
 std::array<float,140> peaks{};float mx=1e-8f;
 for(auto& channel:y)for(size_t i=0;i<channel.size();i++){auto& p=peaks[i*140/channel.size()];p=std::max(p,std::abs(channel[i]));mx=std::max(mx,p);}
 for(auto& x:peaks)x=std::sqrt(x/mx);
 if(cancelling.load())return {};auto pair=std::make_unique<Pair>(y,channels);{ScopedLock lock(files);graph=peaks;status=label;}return pair;
 }
 double hp[2]{},lp[2]{},width=1;
 Key last{};bool pending=false,firstBlock=true;
 void run()override{while(!threadShouldExit()){wait(45);if(threadShouldExit())break;auto k=key();if(k==last)continue;auto p=build(k);if(threadShouldExit())break;if(k!=key())continue;
 {SpinLock::ScopedLockType lock(gate);ready.swap(p);pending=true;}last=k;}}
 void prepare(double hz){joinWorker();cancelling.store(false);sr=hz;power.prepare(sr);power.perceptual(sr);eq.prepare(sr);wetTap.rate.store(sr);eq.tap=&wetTap;firstBlock=true;hp[0]=hp[1]=lp[0]=lp[1]=0;width=1;span=int(.045*sr);pos=di=fade=0;delay=wet=0;level=irGain=1;for(auto& d:dry)std::fill_n(d,128,0.f);
 for(auto& b:line)b.assign(int(4*sr)+4,0);next.reset();ready.reset();trash.reset();pending=false;last=key();current=build(last);startThread();}
 void process(AudioBuffer<float>& b,double bpm){
 if(!fade){SpinLock::ScopedTryLockType lock(gate);if(lock.isLocked()&&pending){next.swap(ready);pending=false;fade=span;}}
 int div=int(v("division"));double target=sr*std::min(4.,div?60./bpm*std::pow(2.,div-5):v("predelay")*.001);
 double w=v("cvOff")>.5?0:v("blend")*.01,g=std::pow(10.,v("irgain")/20.),o=v("cvOff")>.5?1:std::pow(10.,v("trim")/20.),s=1-std::exp(-1/(sr*.012));
 eq.shape(v("irBassEdge"),v("irTopEdge"),v("irWetHP"),v("irWetLP"),v("irLowHz"),v("irMidHz"),v("irHighHz"));eq.set(v("irBass"),v("irMid"),v("irTreble"));
 double high=v("irHP"),low=v("irLP"),stereo=v("irWidth")*.01;
 double kh=-std::expm1(-6.28318530718*high/sr),kl=-std::expm1(-6.28318530718*low/sr);
 if(firstBlock&&b.getNumSamples()>0){
  delay=target;wet=w;level=o;irGain=g;width=stereo;firstBlock=false;
 }
 int n=int(line[0].size());
 for(int i=0;i<b.getNumSamples();i++){
 delay+=s*(target-delay);wet+=s*(w-wet);level+=s*(o-level);irGain+=s*(g-irGain);
 int d=int(delay),a=(pos+n-d)%n,h=(a+n-1)%n;float t=float(delay-d),z=fade?1-float(fade)/span:0;
 float input[2],u[2],y[2],other[2];width+=s*(stereo-width);
 for(int c=0;c<2;c++){float x=b.getSample(c,i);u[c]=dry[c][di];dry[c][di]=x;line[c][pos]=x;input[c]=line[c][a]*(1-t)+line[c][h]*t;}
 auto render=[&](Pair* engine,float* result){if(engine)engine->run(input[0],input[1],result);else{result[0]=u[0];result[1]=u[1];}};
 render(current.get(),y);if(fade)render(next.get(),other);
 for(int c=0;c<2;c++){if(fade)y[c]+=z*(other[c]-y[c]);hp[c]+=kh*(y[c]-hp[c]);if(high>20)y[c]-=float(hp[c]);lp[c]+=kl*(y[c]-lp[c]);if(low<20000)y[c]=float(lp[c]);}
 double left=y[0],right=y[1];eq.tick(left,right);
 double mid=.5*(left+right),side=.5*width*(left-right);
 double balance=power.gain(u[0],u[1],irGain*(mid+side),irGain*(mid-side),wet);
 for(int c=0;c<2;c++)b.setSample(c,i,float(!current&&!fade?u[c]:balance*level*(u[c]+wet*(power.scale*irGain*(mid+(c?-side:side))-u[c]))));
 if(++pos==n)pos=0;di=(di+1)%128;
 if(fade&&!--fade){current.swap(next);}
 }}
};
}

#include "../Source/PluginProcessor.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <functional>
#include "SoundAuditMeter.h"
namespace {
constexpr double pi=juce::MathConstants<double>::pi;
bool forceLegacySound=false,measureCallback=false,maximumVelocity=false;int referenceVelocity=110;
void selectLegacy(SpaceInfinityProcessor& p){if(!forceLegacySound||!p.refinedSoundEnabled())return;juce::MemoryBlock state;p.getStateInformation(state);auto xml=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));xml->setAttribute("soundQualityRevision",0);juce::AudioProcessor::copyXmlToBinary(*xml,state);p.setStateInformation(state.getData(),int(state.getSize()));}
void put(SpaceInfinityProcessor& p,const juce::String& id,float value){auto* a=p.state.getParameter(id);if(!a)throw std::runtime_error("Missing parameter "+id.toStdString());a->setValueNotifyingHost(a->convertTo0to1(value));}
float get(SpaceInfinityProcessor& p,const char* id){return p.state.getRawParameterValue(id)->load();}
struct Audio {
 double sr;std::array<std::vector<float>,2> ch;
 double preSafetyPeak=0,dspSeconds=0,maxCallback=0;int measuredFrames=0;
 // Full start-inclusive factory timing, distinct from the original
 // post-.25s mean and max. Preallocate before entering render loop.
 std::vector<double> callbackMs,slackMs;
 int deadlineMisses=0,eventCallbacks=0,eventMisses=0,steadyMisses=0;
 double minBudgetMs=1.e30,maxBudgetMs=0;
};
Audio render(SpaceInfinityProcessor& p,double sr,int block,double seconds,const std::vector<int>& notes,double off=-1,std::function<void(double)> automation={},std::vector<std::pair<double,juce::MidiMessage>> extra={}){
 selectLegacy(p);p.prepareToPlay(sr,block);p.takeOutputPeak();Audio a{sr,{}};const int frames=int(sr*seconds);for(auto& c:a.ch)c.reserve(size_t(frames));
 if(measureCallback){const auto count=size_t((frames+block-1)/block);a.callbackMs.reserve(count);a.slackMs.reserve(count);}
 for(int pos=0;pos<frames;pos+=block){const int size=std::min(block,frames-pos);juce::AudioBuffer<float> b(2,size);juce::MidiBuffer midi;
  if(!pos)for(int n:notes)midi.addEvent(juce::MidiMessage::noteOn(1,n,juce::uint8(maximumVelocity?127:referenceVelocity)),0);
  if(off>=0&&int(off*sr)>=pos&&int(off*sr)<pos+size)for(int n:notes)midi.addEvent(juce::MidiMessage::noteOff(1,n),int(off*sr)-pos);
  for(const auto& event:extra)if(int(event.first*sr)>=pos&&int(event.first*sr)<pos+size){auto message=event.second;if(maximumVelocity&&message.isNoteOn())message.setVelocity(1.f);midi.addEvent(message,int(event.first*sr)-pos);}
  if(automation)automation(pos/sr);
  const bool eventCallback=measureCallback&&!midi.isEmpty();
  const double began=measureCallback?juce::Time::getMillisecondCounterHiRes():0;
  p.processBlock(b,midi);
  if(measureCallback){
   const double elapsedMs=juce::Time::getMillisecondCounterHiRes()-began,budgetMs=1000.*size/sr;
   a.callbackMs.push_back(elapsedMs);a.slackMs.push_back(budgetMs-elapsedMs);
   a.minBudgetMs=std::min(a.minBudgetMs,budgetMs);a.maxBudgetMs=std::max(a.maxBudgetMs,budgetMs);
   a.eventCallbacks+=eventCallback;
   if(elapsedMs>budgetMs){++a.deadlineMisses;if(eventCallback)++a.eventMisses;else ++a.steadyMisses;}
   // Preserve the original warm-region fields unchanged for comparisons.
   if(pos>=int(sr*.25)){const double elapsed=elapsedMs*.001;a.dspSeconds+=elapsed;a.maxCallback=std::max(a.maxCallback,elapsed);a.measuredFrames+=size;}
  }a.preSafetyPeak=std::max(a.preSafetyPeak,double(p.takeOutputPeak()));for(int n=0;n<size;++n)for(int c=0;c<2;++c)a.ch[size_t(c)].push_back(b.getSample(c,n));
 }return a;
}
double rms(const Audio& a,double begin=0,double end=-1){double sum=0;const int first=std::min(int(a.ch[0].size()),int(begin*a.sr)),last=end<0?int(a.ch[0].size()):std::min(int(a.ch[0].size()),int(end*a.sr));for(int n=first;n<last;++n)for(int c=0;c<2;++c)sum+=double(a.ch[size_t(c)][size_t(n)])*a.ch[size_t(c)][size_t(n)];return std::sqrt(sum/std::max(1,2*(last-first)));}
double tone(const Audio& a,double hz,int ch,double begin=.15,double end=.55){double re=0,im=0;const int first=int(begin*a.sr),last=std::min(int(a.ch[0].size()),int(end*a.sr));for(int n=first;n<last;++n){const double phase=2*pi*hz*n/a.sr;re+=a.ch[size_t(ch)][size_t(n)]*std::cos(phase);im+=a.ch[size_t(ch)][size_t(n)]*std::sin(phase);}return 2*std::hypot(re,im)/std::max(1,last-first);}
double db(double x){return 20*std::log10(std::max(1.e-12,x));}
juce::var metrics(const Audio& a){auto* m=new juce::DynamicObject;
 if(!a.callbackMs.empty()){
  auto* t=new juce::DynamicObject;
  auto durations=a.callbackMs,slack=a.slackMs;
  std::sort(durations.begin(),durations.end());
  std::sort(slack.begin(),slack.end());
  const auto quantile=[](const std::vector<double>& values,double q){return values[std::min(values.size()-1,size_t(std::ceil(q*values.size()))-1)];};
  double sum=0;for(double ms:durations)sum+=ms;
  t->setProperty("count",int(durations.size()));t->setProperty("mean_ms",sum/durations.size());
  t->setProperty("p50_ms",quantile(durations,.5));t->setProperty("p95_ms",quantile(durations,.95));
  t->setProperty("p99_ms",quantile(durations,.99));t->setProperty("p999_ms",quantile(durations,.999));t->setProperty("max_ms",durations.back());
  t->setProperty("minimum_budget_ms",a.minBudgetMs);t->setProperty("maximum_budget_ms",a.maxBudgetMs);
  t->setProperty("worst_slack_ms",slack.front());
  t->setProperty("deadline_misses",a.deadlineMisses);t->setProperty("event_callbacks",a.eventCallbacks);
  t->setProperty("event_misses",a.eventMisses);t->setProperty("steady_misses",a.steadyMisses);
  t->setProperty("includes_startup",true);t->setProperty("uses_actual_block_size",true);
  m->setProperty("full_callback_timing",juce::var(t));
 }double peak=0,energyL=0,energyR=0,cross=0,dc=0,maxStep=0,lowL=0,lowR=0,lowLL=0,lowRR=0,lowLR=0;const double lowPole=1-std::exp(-2*pi*160/a.sr);bool finite=true;
 for(size_t n=0;n<a.ch[0].size();++n){const double l=a.ch[0][n],r=a.ch[1][n];if(!std::isfinite(l)||!std::isfinite(r)){finite=false;continue;}peak=std::max({peak,std::abs(l),std::abs(r)});energyL+=l*l;energyR+=r*r;cross+=l*r;dc+=l+r;lowL+=lowPole*(l-lowL);lowR+=lowPole*(r-lowR);lowLL+=lowL*lowL;lowRR+=lowR*lowR;lowLR+=lowL*lowR;if(n)maxStep=std::max({maxStep,std::abs(l-a.ch[0][n-1]),std::abs(r-a.ch[1][n-1])});}
 m->setProperty("pre_safety_peak",a.preSafetyPeak);m->setProperty("audio_left_sha256",juce::SHA256(a.ch[0].data(),a.ch[0].size()*sizeof(float)).toHexString());m->setProperty("audio_right_sha256",juce::SHA256(a.ch[1].data(),a.ch[1].size()*sizeof(float)).toHexString());m->setProperty("finite",finite);m->setProperty("peak",peak);m->setProperty("rms",rms(a));m->setProperty("dc",dc/std::max(size_t(1),2*a.ch[0].size()));m->setProperty("max_sample_step",maxStep);m->setProperty("low_band_correlation",lowLR/std::sqrt(std::max(1.e-30,lowLL*lowRR)));m->setProperty("correlation",cross/std::sqrt(std::max(1.e-30,energyL*energyR)));
 soundaudit::Meter loudness;juce::dsp::Oversampling<float> oversample(2,2,juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple);oversample.initProcessing(256);double tp=0;
 for(size_t pos=0;pos<a.ch[0].size();pos+=256){const int size=int(std::min(size_t(256),a.ch[0].size()-pos));juce::AudioBuffer<float> b(2,size);for(int n=0;n<size;++n){const float l=a.ch[0][pos+size_t(n)],r=a.ch[1][pos+size_t(n)];b.setSample(0,n,l);b.setSample(1,n,r);if(a.sr==48000)loudness.tick(l,r);}const auto high=oversample.processSamplesUp(juce::dsp::AudioBlock<const float>(b));for(size_t c=0;c<2;++c)for(size_t n=0;n<high.getNumSamples();++n)tp=std::max(tp,double(std::abs(high.getSample(int(c),int(n)))));}
 m->setProperty("true_peak_4x",tp);if(a.sr==48000)m->setProperty("lufs",loudness.loudness());
 juce::dsp::FFT fft(12);std::array<double,64> bands{};std::array<float,8192> scratch{};double sum=0,weighted=0,low=0,mid=0,side=0,subBand=0,warmBand=0,bodyBand=0,presenceBand=0,definitionBand=0,airBand=0;
 for(size_t start=0;start+4096<=a.ch[0].size();start+=4096)for(int c=0;c<2;++c){for(size_t i=0;i<4096;++i)scratch[i]=a.ch[size_t(c)][start+i]*(.5f-.5f*std::cos(float(2*pi*i/4095)));fft.performFrequencyOnlyForwardTransform(scratch.data());for(int i=1;i<2048;++i){const double hz=i*a.sr/4096, e=double(scratch[size_t(i)])*scratch[size_t(i)];if(hz<20||hz>18000)continue;const int band=juce::jlimit(0,63,int(std::log(hz/20)/std::log(900.)*64));bands[size_t(band)]+=e;sum+=e;weighted+=e*hz;if(hz<180)low+=e;if(hz>=180&&hz<2000)mid+=e;if(hz>=40&&hz<120)subBand+=e;else if(hz>=120&&hz<350)warmBand+=e;else if(hz>=350&&hz<800)bodyBand+=e;else if(hz>=800&&hz<2000)presenceBand+=e;else if(hz>=2000&&hz<5000)definitionBand+=e;else if(hz>=5000)airBand+=e;}scratch.fill(0);}
 for(size_t n=0;n<a.ch[0].size();++n){const double x=a.ch[0][n]+a.ch[1][n],y=a.ch[0][n]-a.ch[1][n];side+=y*y;}
 m->setProperty("left_rms",std::sqrt(energyL/std::max(size_t(1),a.ch[0].size())));m->setProperty("right_rms",std::sqrt(energyR/std::max(size_t(1),a.ch[0].size())));m->setProperty("left_right_db",10*std::log10(std::max(1.e-30,energyL)/std::max(1.e-30,energyR)));m->setProperty("mono_loss_db",10*std::log10(std::max(1.e-30,.5*(energyL+energyR+2*cross))/std::max(1.e-30,energyL+energyR)));
 m->setProperty("centroid_hz",weighted/std::max(1.e-30,sum));m->setProperty("low_fraction",low/std::max(1.e-30,sum));m->setProperty("mid_fraction",mid/std::max(1.e-30,sum));m->setProperty("side_fraction",side/std::max(1.e-30,2*(energyL+energyR)));const double denom=std::max(1.e-30,sum);m->setProperty("sub_40_120_fraction",subBand/denom);m->setProperty("warm_120_350_fraction",warmBand/denom);m->setProperty("body_350_800_fraction",bodyBand/denom);m->setProperty("presence_800_2000_fraction",presenceBand/denom);m->setProperty("definition_2000_5000_fraction",definitionBand/denom);m->setProperty("air_5000_plus_fraction",airBand/denom);
 m->setProperty("body_to_presence_db",10*std::log10(std::max(1.e-15,warmBand+bodyBand)/std::max(1.e-15,presenceBand+definitionBand)));
 juce::Array<juce::var> spec,env;for(auto x:bands)spec.add(std::sqrt(x/std::max(1.e-30,sum)));for(int i=0;i<16;++i)env.add(rms(a,a.ch[0].size()/a.sr*i/16,a.ch[0].size()/a.sr*(i+1)/16));m->setProperty("spectrum",spec);m->setProperty("envelope",env);return juce::var(m);
}
void wav(const juce::File& file,const Audio& a){file.deleteFile();auto stream=file.createOutputStream();juce::WavAudioFormat format;auto writer=std::unique_ptr<juce::AudioFormatWriter>(format.createWriterFor(stream.get(),a.sr,2,24,{},0));if(!writer)throw std::runtime_error("WAV writer");stream.release();for(size_t pos=0;pos<a.ch[0].size();pos+=512){const int size=int(std::min(size_t(512),a.ch[0].size()-pos));juce::AudioBuffer<float> b(2,size);for(int c=0;c<2;++c)b.copyFrom(c,0,a.ch[size_t(c)].data()+pos,size);writer->writeFromAudioSampleBuffer(b,0,size);}}
// Disable *both* FX systems. Preset-level switches do not clear the
// embedded rack, and a hidden rack otherwise contaminates "dry" auditions.
void dryEffects(SpaceInfinityProcessor& p){
 p.suiteFx().reset();
 for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","tranceArpEnabled","patternMode"})put(p,id,0);
}
void clean(SpaceInfinityProcessor& p){p.loadPreset(0);dryEffects(p);for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","analogueUpgrade","osc2Enabled","filterInputDrive","drive","soundLife","noiseLevel","subLevel","analogueCharacter","motionDepth","lfodepth","ampVelocity","filterEnvAmount","presetTrim","presetReferenceGain","oscMelt"})put(p,id,0);
 put(p,"engineMode",1);put(p,"manualUnison",1);put(p,"osc1Unison",1);put(p,"osc1PhaseReset",1);put(p,"osc1Rand",0);put(p,"osc1Gain",0);put(p,"osc1Pan",0);put(p,"osc1Octave",0);put(p,"osc1Semitone",0);put(p,"osc1Tune",0);put(p,"osc1Width",0);put(p,"osc1Warp",0);put(p,"mix",0);put(p,"routeA",0);put(p,"ampTimed",1);put(p,"ampHold",0);put(p,"ampDecay",.3f);put(p,"ampSustain",1);put(p,"attack",.002f);put(p,"release",.02f);put(p,"gain",.65f);put(p,"cutoff",16000);put(p,"res",0);put(p,"outputSafety",1);for(int i=0;i<3;++i)put(p,p.lfoParameterId(i,"Enabled"),0);}
int wave(SpaceInfinityProcessor& p,const juce::String& name){const auto names=p.oscillatorWaves();for(int i=0;i<names.size();++i)if(names[i].equalsIgnoreCase(name))return i;for(int i=0;i<names.size();++i)if(names[i].containsIgnoreCase(name))return i;throw std::runtime_error("Wave missing "+name.toStdString());}
struct Report{juce::File out;juce::Array<juce::var> rows;juce::String inputHash;int failed=0;void add(int id,const juce::String& group,const juce::String& name,juce::var measurements,juce::StringArray errors={}){if(inputHash.isNotEmpty())if(auto* m=measurements.getDynamicObject())m->setProperty("native_input_sha256",inputHash);auto* r=new juce::DynamicObject;r->setProperty("id",id);r->setProperty("group",group);r->setProperty("name",name);r->setProperty("metrics",measurements);r->setProperty("passed",errors.isEmpty());juce::Array<juce::var> e;for(auto& x:errors)e.add(x);r->setProperty("failures",e);rows.add(juce::var(r));if(!errors.isEmpty())++failed;out.replaceWithText(juce::JSON::toString(rows));std::cout<<id<<" "<<group<<" "<<name<<" "<<(errors.isEmpty()?"PASS":"REVIEW: "+errors.joinIntoString("; "))<<std::endl;}};
juce::StringArray safety(const juce::var& m,bool audible=true){juce::StringArray errors;if(!bool(m["finite"]))errors.add("Non-finite output");if(double(m["peak"])>1.00001)errors.add("Sample peak clipping");if(double(m["true_peak_4x"])>1.002)errors.add("Reconstructed peak above 0 dBTP");if(audible&&double(m["rms"])<1.e-6)errors.add("Silent output");return errors;}
}
int main(int argc,char** argv){try{juce::ScopedJuceInitialiser_GUI gui;if(argc<3)return 2;const juce::File out(argv[1]);out.createDirectory();const juce::String requestedGroup(argv[2]);forceLegacySound=requestedGroup.endsWith("-legacy");const juce::String group=forceLegacySound?requestedGroup.dropLastCharacters(7):requestedGroup;const int first=argc>3?juce::String(argv[3]).getIntValue():1,last=argc>4?juce::String(argv[4]).getIntValue():501;const bool premiumFactory=group=="collection-premium-dry";const bool authored=group.startsWith("collection"),shared=authored&&argc>5&&juce::File(argv[5]).isDirectory(),keep=shared||(argc>6&&juce::String(argv[6])=="keep");const auto runtime=shared?juce::File(argv[5]):out.getChildFile("Runtime_"+group+"_"+juce::String(first));struct Cleanup{juce::File path;bool keep;~Cleanup(){if(!keep)path.deleteRecursively();}} cleanup{runtime,keep};auto p=std::make_unique<SpaceInfinityProcessor>(runtime,group=="bank");Report report{out.getChildFile(requestedGroup+"_"+juce::String(first)+".json")};
 maximumVelocity=group=="collection-max"||group=="collection-curation"||group=="collection-controls-max";
 if(authored){
  if(argc<6)throw std::runtime_error("Collection mode needs a preset-bank ZIP or prepared runtime directory");if(!shared){int imported=0;const auto loaded=p->presetBank().importBank(juce::File(argv[5]),imported);if(loaded.failed())throw std::runtime_error(loaded.getErrorMessage().toStdString());}
  const auto focus=argc>7?juce::JSON::parse(juce::File(argv[7])):juce::var{};
  const auto entries=p->presetBank().entries();int ordinal=0;for(size_t index=0;index<entries.size();++index){const auto entry=entries[index];if(entry.factory==0)continue;
   referenceVelocity=entry.category=="Piano & Keys"&&group=="collection-controls-max"?100:110;maximumVelocity=(group=="collection-max"||group=="collection-curation"||group=="collection-controls-max")&&referenceVelocity!=100;++ordinal;const int stableId=entry.key.fromLastOccurrenceOf("_A",false,false).getIntValue();const int id=stableId>0?stableId:ordinal;if(id<first||id>=last||(focus.isObject()&&!focus.hasProperty(juce::String(id))))continue;
   if(p->loadBankPreset(int(index)).failed())throw std::runtime_error("Collection preset load failure");report.inputHash=juce::SHA256(runtime.getChildFile(entry.file)).toHexString();juce::MemoryBlock state;p->getStateInformation(state);const bool bass=entry.category.containsIgnoreCase("bass")||(premiumFactory&&entry.category=="Acid"),pad=entry.category.containsIgnoreCase("pad");const int root=bass?40:60;
   if(group.startsWith("collection-design-")){
    const auto restore=[&]{p->setStateInformation(state.getData(),int(state.getSize()));};
    // Keep the real host tempo available to the rack's synced effects.
    const bool acid=entry.category=="Acid",low=bass||acid,pluck=entry.category=="Pluck",stab=entry.category=="Stabs",arp=entry.category=="Arps & Sequences";
    const bool fast=stab||entry.name.containsIgnoreCase("Afterburner")||entry.name.containsIgnoreCase("Fast Forward")||entry.name.containsIgnoreCase("Needle");
    const double bpm=pad?138.:acid?160.:fast?165.:low?140.:arp?150.:pluck?140.:140.;
    struct Clock final:juce::AudioPlayHead{
      double bpm=140.,t=0.;juce::Optional<PositionInfo> getPosition()const override{
       PositionInfo pos;pos.setBpm(bpm);pos.setPpqPosition(t*bpm/60.);pos.setIsPlaying(true);return pos;
      }
    } clock;
    clock.bpm=bpm;p->setPlayHead(&clock);
    const double beat=60./bpm;
    const int key=low?40:60;
    const double duration=pad?9.5:3.4;
    std::vector<std::pair<double,juce::MidiMessage>> events;
    auto note=[&](int n,double on,double length,int velocity){events.push_back({on,juce::MidiMessage::noteOn(1,n,juce::uint8(velocity))});events.push_back({on+length,juce::MidiMessage::noteOff(1,n)});};
    if(pad){for(int chord=0;chord<3;++chord){const int progression[3][4]={{0,3,7,12},{-4,0,3,7},{-5,-1,2,7}};for(int i=0;i<4;++i)note(key+progression[chord][i],chord*beat*3,beat*3.25,95+i*3);}}
    else if(low){const int riff[]{0,0,7,0,3,0,0,5,0,0,7,0,12,7,3,0};for(int i=0;i<16;++i)note(key+riff[i],i*beat*.25,beat*.19,95+(i%4==0?24:0));}
    else if(stab){for(int hit=0;hit<4;++hit)for(int interval:{0,3,7})note(key+interval,beat*.5+hit*beat,beat*.24,105+hit*3);}
    else {const int phrase[]{0,7,12,10,7,3,5,7,0,0,12,10,7,3,2,0};for(int i=0;i<16;++i)note(key+phrase[i],i*beat*.25,beat*(i%4==3?.31:.19),95+(i%4==0?22:0));}
    std::stable_sort(events.begin(),events.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    auto* data=new juce::DynamicObject;data->setProperty("key",entry.key);data->setProperty("category",entry.category);data->setProperty("bpm",bpm);juce::StringArray errors;
    const auto auditionDir=out.getChildFile("Audio");auditionDir.createDirectory();
    const auto filename=juce::String(id)+"_"+entry.name.replaceCharacter('/','_');
    measureCallback=true;
    auto clockUpdate=[&](double t){clock.t=t;};
    for(int dry=0;dry<2;++dry){
      restore();if(dry)dryEffects(*p);
      auto audio=render(*p,48000,256,duration,{},-1,clockUpdate,events);
      auto m=metrics(audio);auto* obj=m.getDynamicObject();obj->setProperty("mean_callback_realtime_pct",audio.measuredFrames>0?100*audio.dspSeconds*48000/audio.measuredFrames:0);
      obj->setProperty("max_callback_ms",audio.maxCallback*1000.);obj->setProperty("tail_rms_last_half_second",rms(audio,duration-.5,duration));
      obj->setProperty("render_seconds",duration);data->setProperty(dry?"dry":"wet",m);
      for(auto e:safety(m))errors.add(juce::String(dry?"dry: ":"wet: ")+e);
      if(group!="collection-design-alternative"||dry){
       wav(auditionDir.getChildFile(filename+(dry?"_dry.wav":"_wet.wav")),audio);
      }
      // Render a mono fold-down using the actual stereo audio rather than replacing oscillators.
      if(dry&&group=="collection-design-candidate"){
       for(size_t i=0;i<audio.ch[0].size();++i)audio.ch[0][i]=audio.ch[1][i]=.5f*(audio.ch[0][i]+audio.ch[1][i]);
       wav(auditionDir.getChildFile(filename+"_mono.wav"),audio);
      }
    }
    if(group=="collection-design-candidate"){
      juce::Array<juce::var> macros;
      for(int knob=0;knob<5;++knob){
       restore();const auto macroId=knob<4?"freeMacro"+juce::String(knob):juce::String("macro3");
       const double segment=pad?1.7:beat;
       std::vector<std::pair<double,juce::MidiMessage>> phrase;
       for(int step=0;step<5;++step){const double t=step*segment;phrase.push_back({t,juce::MidiMessage::noteOn(1,key+step%2*7,juce::uint8(110))});phrase.push_back({t+segment*.74,juce::MidiMessage::noteOff(1,key+step%2*7)});}
       int lastStep=-1;
       auto audio=render(*p,48000,256,segment*5,{},-1,[&](double t){clock.t=t;const int step=juce::jlimit(0,4,int(t/segment));if(step!=lastStep){lastStep=step;put(*p,macroId,knob<4?float(step)*.25f:float(step)*.5f-1.f);}},phrase);
       auto* row=new juce::DynamicObject;row->setProperty("parameter",macroId);
       juce::Array<juce::var> positions;
       for(int step=0;step<5;++step){
        const auto begin=std::min(audio.ch[0].size(),size_t(step*segment*audio.sr));
        const auto end=std::min(audio.ch[0].size(),size_t((step+1)*segment*audio.sr));
        Audio section{audio.sr,{}};for(int c=0;c<2;++c)section.ch[size_t(c)].assign(audio.ch[size_t(c)].begin()+begin,audio.ch[size_t(c)].begin()+end);
        auto m=metrics(section);m.getDynamicObject()->setProperty("position",knob<4?step*.25:step*.5-1.);positions.add(m);
        for(auto e:safety(m))errors.add(macroId+" position "+juce::String(step)+": "+e);
       }
       row->setProperty("positions",positions);macros.add(juce::var(row));
      }
      data->setProperty("macros",macros);
      // Representative extended benchmark in each category, selected by explicit name.
      if(entry.name=="Apex Meridian"||entry.name=="Wide Horizon"||entry.name=="Rolling Voltage"||entry.name=="Black Diode"||entry.name=="Prism Pluck"||entry.name=="Chrome Siren"||entry.name=="Anthem Clock"){
       juce::Array<juce::var> benchmarks;
       for(double rate:{44100.,48000.,96000.})for(int block:{64,256,512})for(int taps:{1,4,8,16}){
        restore();put(*p,"osc1Unison",float(taps));put(*p,"osc2Unison",float(taps));auto audio=render(*p,rate,block,pad?1.9:.8,low?std::vector<int>{key}:std::vector<int>{key,key+3,key+7,key+12},-1,clockUpdate);
        auto m=metrics(audio);auto* row=m.getDynamicObject();row->setProperty("sample_rate",rate);row->setProperty("buffer",block);row->setProperty("unison_per_oscillator",taps);row->setProperty("mean_callback_realtime_pct",audio.measuredFrames?100*audio.dspSeconds*rate/audio.measuredFrames:0.);row->setProperty("max_callback_ms",1000*audio.maxCallback);benchmarks.add(m);
        // Safety is a gate; realtime percentages are reported, not a claim about Daniel's hardware.
        for(auto e:safety(m,false))errors.add("CPU matrix "+juce::String(rate)+" / "+juce::String(block)+" / "+juce::String(taps)+": "+e);
       }
       data->setProperty("cpu_matrix",benchmarks);
      }
    }
    measureCallback=false;p->setPlayHead(nullptr);report.add(id,"real musical performance / native macro sweep",entry.name,juce::var(data),errors);continue;
   }
   if(group=="collection-dry"||premiumFactory){
    // Preserve the actual programmed envelopes, filters, oscillator mix,
    // core colour and user gain. Audit each patch in three registers and,
    // where appropriate, a chord, with the rack genuinely empty.
    const auto restore=[&]{p->setStateInformation(state.getData(),int(state.getSize()));};
    auto* data=new juce::DynamicObject;data->setProperty("key",entry.key);data->setProperty("category",entry.category);
    data->setProperty("fx_rack_bypassed",true);juce::StringArray errors;
    if(premiumFactory){
     const auto signature=get(*p,"signatureVoicing"),mode=get(*p,"engineMode"),source=get(*p,"source");
     data->setProperty("signature_strength",signature);data->setProperty("engine_mode",mode);data->setProperty("source",source);
     if(signature<=0||mode>.5f||source>.5f)errors.add("Premium factory engine not active");
    }
    measureCallback=true;
    const auto audition=[&](const juce::String& label,std::vector<int> notes,double duration){
     restore();dryEffects(*p);const auto rendered=render(*p,48000,256,duration,notes,duration*.7);
     auto m=metrics(rendered);m.getDynamicObject()->setProperty("mean_callback_realtime_pct",rendered.measuredFrames>0?100*rendered.dspSeconds*48000/rendered.measuredFrames:0);
     m.getDynamicObject()->setProperty("max_callback_ms",rendered.maxCallback*1000);
     data->setProperty(label,m);for(const auto& e:safety(m,false))errors.add(label+": "+e);
     if(label=="mid"&&double(m["rms"])<1.e-6)errors.add("mid: silent dry patch");
    };
    const double duration=pad?2.6:1.8;
    audition("low",{juce::jmax(0,root-12)},duration);audition("mid",{root},duration);audition("high",{juce::jmin(127,root+12)},duration);
    if(!bass&&get(*p,"voiceMode")<.5f)audition("chord",{root,root+3,root+7,root+10},duration);
    if(premiumFactory){
        restore();const auto wet=render(*p,48000,256,duration,{root},duration*.7);auto m=metrics(wet);
        data->setProperty("wet_mid",m);for(const auto& e:safety(m,false))errors.add("wet mid: "+e);
        if(double(m["rms"])<1.e-6)errors.add("wet mid: silent");
    }
    measureCallback=false;report.add(id,"dry register, wet mid note and CPU audit",entry.name,juce::var(data),errors);continue;
   }
   if(group=="collection-curation"){
    // Compare at the same played fundamental, without ambience masking a shared voice.
    const bool sampled=get(*p,"source")>.5f;const bool second=!sampled&&get(*p,"osc1Enabled")<.5f&&get(*p,"osc2Enabled")>.5f;
    const double transpose=get(*p,"masterOctave")*12+(sampled?get(*p,"sampleOctave")*12+get(*p,"sampleSemitone"):second?get(*p,"osc2Octave")*12+get(*p,"osc2Semitone"):get(*p,"osc1Octave")*12+get(*p,"osc1Semitone"));
    const int note=juce::jlimit(0,127,57-juce::roundToInt(transpose));
    dryEffects(*p);
    put(*p,"gain",.1f);put(*p,"presetReferenceGain",0);put(*p,"presetTrim",0);
    auto* data=new juce::DynamicObject;data->setProperty("key",entry.key);data->setProperty("category",entry.category);data->setProperty("comparison_note",note);data->setProperty("primary_transpose",transpose);
    const auto dry=render(*p,48000,256,pad?2.4:1.6,{note});data->setProperty("dry",metrics(dry));
    put(*p,"ampTimed",1);put(*p,"ampLong",0);put(*p,"attack",.003f);put(*p,"ampHold",0);put(*p,"ampDecay",.25f);put(*p,"ampSustain",1);put(*p,"release",.04f);
    const auto body=render(*p,48000,256,1.25,{note});data->setProperty("body",metrics(body));
    if(get(*p,"filterMode")!=2&&get(*p,"characterFilterMode")!=3){put(*p,"cutoff",18000);put(*p,"filterEnvAmount",0);}
    const auto bright=render(*p,48000,256,1.25,{note});data->setProperty("bright",metrics(bright));
    auto errors=safety(data->getProperty("body"));for(auto key:{"dry","bright"})for(const auto& e:safety(data->getProperty(key),false))errors.add(juce::String(key)+": "+e);
    report.add(id,"core-tone curation",entry.name,juce::var(data),errors);continue;
   }
   if(group=="collection-controls"||group=="collection-controls-max"){
    const auto restore=[&]{p->setStateInformation(state.getData(),int(state.getSize()));};
    std::vector<std::pair<double,juce::MidiMessage>> notes{{.25,juce::MidiMessage::noteOn(1,root+7,juce::uint8(referenceVelocity))},{.65,juce::MidiMessage::noteOff(1,root)},{pad?1.6:.85,juce::MidiMessage::noteOff(1,root+7)}};
    const double duration=pad?2.6:1.8;const bool isolated=group=="collection-controls-max";
    const auto isolatedRender=[&](const juce::String& id,float endpoint){auto instance=std::make_unique<SpaceInfinityProcessor>(runtime,false);instance->setStateInformation(state.getData(),int(state.getSize()));if(id.isNotEmpty())put(*instance,id,endpoint);return render(*instance,48000,256,duration,{root},-1,{},notes);};
    auto base=isolated?isolatedRender({},0):render(*p,48000,256,duration,{root},-1,{},notes);restore();auto repeat=isolated?isolatedRender({},0):render(*p,48000,256,duration,{root},-1,{},notes);
    const auto difference=[](const Audio& a,const Audio& b){double delta=0,energy=0;for(int ch=0;ch<2;++ch)for(size_t n=0;n<a.ch[size_t(ch)].size();++n){const double x=a.ch[size_t(ch)][n],y=b.ch[size_t(ch)][n];delta+=(x-y)*(x-y);energy+=x*x+y*y;}return std::sqrt(delta/std::max(1.e-20,energy));};
    const double variation=difference(base,repeat);auto* data=new juce::DynamicObject;data->setProperty("key",entry.key);data->setProperty("category",entry.category);data->setProperty("normal",metrics(base));data->setProperty("repeat_variation",variation);data->setProperty("reference_velocity",maximumVelocity?127:referenceVelocity);data->setProperty("fresh_instance_per_render",isolated);auto errors=safety(data->getProperty("normal"));
    for(int knob=0;knob<6;++knob){restore();const auto id=knob<3?"freeMacro"+juce::String(knob):"macro"+juce::String(knob-3);const float endpoint=get(*p,id.toRawUTF8())>=.5f?0.f:1.f;if(!isolated)put(*p,id,endpoint);auto audio=isolated?isolatedRender(id,endpoint):render(*p,48000,256,duration,{root},-1,{},notes);auto m=metrics(audio);m.getDynamicObject()->setProperty("test_endpoint",endpoint);const double change=difference(base,audio);m.getDynamicObject()->setProperty("relative_audio_change",change);const bool audible=change>std::max(.0005,variation*3);m.getDynamicObject()->setProperty("audible_change",audible);data->setProperty(id,m);for(const auto& error:safety(m))errors.add(id+": "+error);if(!audible)errors.add(id+": no reliable audible change");}
    report.add(id,"six performance controls",entry.name,juce::var(data),errors);continue;
   }
   if(group=="collection-performance"){
    measureCallback=true;
    std::vector<std::pair<double,juce::MidiMessage>> events;
    // Real pad workload: four-note chords every beat, held for 0.40 s. The
    // remaining note tails overlap instead of benchmarking one isolated note.
    for(int chord=0;chord<20;++chord)for(int interval:{0,3,7,12}){
     const int note=48+(chord%4)*2+interval;const double time=chord*.5;
     events.push_back({time,juce::MidiMessage::noteOn(1,note,juce::uint8(100))});
     events.push_back({time+.40,juce::MidiMessage::noteOff(1,note)});
    }
    std::stable_sort(events.begin(),events.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    const auto audio=render(*p,48000,128,12.,{},-1,{},events);auto m=metrics(audio);
    m.getDynamicObject()->setProperty("callback_seconds",audio.dspSeconds);
    m.getDynamicObject()->setProperty("cpu_ratio",audio.dspSeconds/(audio.measuredFrames/audio.sr));
    m.getDynamicObject()->setProperty("max_callback_seconds",audio.maxCallback);
    m.getDynamicObject()->setProperty("release",get(*p,"release"));m.getDynamicObject()->setProperty("amp_long",get(*p,"ampLong"));
    report.add(id,"overlapping pad chords",entry.name,m,safety(m));continue;
   }
   if(group=="collection-stability"){
    const double interval=pad?5.:.75,hold=pad?3.5:.30;std::vector<std::pair<double,juce::MidiMessage>> notes;
    for(double t=interval;t<44.5;t+=interval){notes.push_back({t,juce::MidiMessage::noteOn(1,root,juce::uint8(110))});notes.push_back({t+hold,juce::MidiMessage::noteOff(1,root)});}
    const auto audio=render(*p,48000,257,45.5,{root},hold,{},notes);auto m=metrics(audio);std::vector<double> early,late;
    for(double t=0;t<44.5;t+=interval){const double level=rms(audio,t+(pad?2.:.02),t+(pad?3.:.25));if(t<10)early.push_back(level);if(t>=35)late.push_back(level);}
    const auto median=[](std::vector<double> x){std::sort(x.begin(),x.end());return x[x.size()/2];};const double ratio=median(late)/std::max(1.e-12,median(early));
    m.getDynamicObject()->setProperty("duration_seconds",45.5);m.getDynamicObject()->setProperty("late_to_early_note_rms",ratio);auto errors=safety(m);if(ratio<.65)errors.add("Fresh notes fade by more than 3.74 dB over time");report.add(id,"long repeated-note stability",entry.name,m,errors);continue;
   }
   const auto restore=[&]{p->setStateInformation(state.getData(),int(state.getSize()));};
   std::vector<std::pair<double,juce::MidiMessage>> events;
   if(!pad){for(double t:{.55,1.1,1.65}){events.push_back({t,juce::MidiMessage::noteOn(1,root,juce::uint8(110))});events.push_back({t+.24,juce::MidiMessage::noteOff(1,root)});}events.push_back({2.2,juce::MidiMessage::noteOn(1,root,juce::uint8(110))});events.push_back({3.5,juce::MidiMessage::noteOff(1,root)});}
   auto normalAudio=render(*p,48000,256,pad?5.:4.2,{root},pad?3.8:.24,{},events);auto normal=metrics(normalAudio);normal.getDynamicObject()->setProperty("first_hit_rms",rms(normalAudio,.02,.22));normal.getDynamicObject()->setProperty("fourth_hit_rms",rms(normalAudio,1.67,1.87));
   auto* data=new juce::DynamicObject;data->setProperty("key",entry.key);data->setProperty("category",entry.category);data->setProperty("normal",normal);data->setProperty("source",get(*p,"source"));data->setProperty("sample_start",get(*p,"sampleStart"));data->setProperty("reference_gain_db",get(*p,"presetReferenceGain"));auto errors=safety(normal);
   data->setProperty("reference_velocity",maximumVelocity?127:referenceVelocity);
   if(group!="collection-survey"&&(p->state.state.getProperty("macroLabel0").toString()=="OPEN"||bass)){
    for(float open:{0.f,.5f,1.f}){restore();put(*p,"freeMacro0",open);const auto m=metrics(render(*p,48000,256,pad?3.8:2.2,{root},pad?3.2:1.7));data->setProperty("open_"+juce::String(int(open*100)),m);for(const auto& error:safety(m))errors.add("OPEN "+juce::String(open)+": "+error);}
    restore();auto sweep=metrics(render(*p,48000,257,3.2,{root},2.7,[&](double time){put(*p,"freeMacro0",float(juce::jlimit(0.,1.,time/2.5)));}));data->setProperty("sweep",sweep);for(const auto& error:safety(sweep))errors.add("Sweep: "+error);
   }
   restore();for(int macro=0;macro<3;++macro){put(*p,"freeMacro"+juce::String(macro),1);put(*p,"macro"+juce::String(macro),1);}const auto stress=metrics(render(*p,48000,257,pad?3.8:2.2,bass?std::vector<int>{root-12}:std::vector<int>{root,root+3,root+7,root+12},pad?3.1:1.6));data->setProperty("stress",stress);for(const auto& error:safety(stress))errors.add("Stress: "+error);
   if(group=="collection-max")for(int key:{36,48,60,72,84})for(int extreme:{0,1}){
    if(key==60&&extreme==1)continue;restore();if(extreme)for(int m=0;m<3;++m){put(*p,"freeMacro"+juce::String(m),1);put(*p,"macro"+juce::String(m),1);}
    const auto range=metrics(render(*p,48000,256,2.2,{key,key+3,key+7,key+12},1.6));const auto label="key"+juce::String(key)+(extreme?"_max":"_normal");data->setProperty(label,range);for(const auto& error:safety(range))errors.add(label+": "+error);
   }
   if(group=="collection-max"&&entry.category=="Piano & Keys")for(int knob=0;knob<6;++knob){
    restore();const auto parameter=knob<3?"freeMacro"+juce::String(knob):"macro"+juce::String(knob-3);put(*p,parameter,1);
    const auto m=metrics(render(*p,48000,256,2.2,{root,root+3,root+7,root+12},1.6));const auto label="velocity127_"+parameter;data->setProperty(label,m);for(const auto& error:safety(m))errors.add(label+": "+error);
   }
   report.add(id,"authored collection",entry.name,juce::var(data),errors);if(argc>6&&juce::String(argv[6])=="preview")wav(out.getChildFile("Audition_"+juce::String(id)+".wav"),normalAudio);
  }
 }
 if(group=="design-calibration"){
  int id=1;
  for(int mode=0;mode<5;++mode)for(float amount:{0.f,.05f,.2f,.5f,1.f})for(int key:{48,84}){
   clean(*p);put(*p,"engineMode",0);put(*p,"cleanVCO",1);put(*p,"manualUnison",1);put(*p,"osc1Unison",1);
   put(*p,"wave",mode==1||mode==4?2.f:1.f);put(*p,"osc2Wave",3);put(*p,"osc2Octave",1);
   put(*p,"osc2Enabled",1);put(*p,"osc2Gain",-60);put(*p,"osc1Warp",float(mode));put(*p,"osc1WarpAmount",amount);
   put(*p,"subLevel",0);put(*p,"subOctave",0);
   auto audio=render(*p,48000,256,.55,{key},.5);
   auto m=metrics(audio);auto* d=m.getDynamicObject();d->setProperty("warp_mode",mode);d->setProperty("warp_amount",amount);d->setProperty("note",key);
   const double fundamental=440.*std::exp2((key-69.)/12.);d->setProperty("fundamental_amplitude",tone(audio,fundamental,0,.15,.45));d->setProperty("second_harmonic",tone(audio,2*fundamental,0,.15,.45));d->setProperty("third_harmonic",tone(audio,3*fundamental,0,.15,.45));
   report.add(id++,"warp calibration","mode "+juce::String(mode)+" amount "+juce::String(amount)+" note "+juce::String(key),m,safety(m,false));
  }
  for(float amount:{0.f,.25f,.5f,.75f,1.f}){
   clean(*p);put(*p,"engineMode",0);put(*p,"cleanVCO",1);put(*p,"wave",2);put(*p,"manualUnison",1);put(*p,"ensembleUnison",1);put(*p,"modernUnison",1);put(*p,"osc1Unison",3);put(*p,"osc1Range",48);put(*p,"osc1Detune",amount);put(*p,"osc1Blend",.85f);
   auto audio=render(*p,48000,256,1.4,{69});auto m=metrics(audio);auto* d=m.getDynamicObject();
   const double cents=48*amount*(.28+.72*amount),ratio=std::exp2(cents/1200.);
   d->setProperty("detune_amount",amount);d->setProperty("source_predicted_edge_cents",cents);d->setProperty("central_440_amplitude",tone(audio,440,0,.25,1.35));d->setProperty("lower_edge_amplitude",tone(audio,440/ratio,0,.25,1.35));d->setProperty("upper_edge_amplitude",tone(audio,440*ratio,0,.25,1.35));
   report.add(id++,"ensemble detune calibration","detune "+juce::String(amount),m,safety(m,false));
  }
  for(float dbGain:{-18.f,-12.f,-6.f,0.f}){
   clean(*p);put(*p,"wave",2);put(*p,"osc1Gain",dbGain);auto m=metrics(render(*p,48000,256,.65,{60}));
   m.getDynamicObject()->setProperty("osc_gain_db",dbGain);report.add(id++,"oscillator gain calibration","gain "+juce::String(dbGain),m,safety(m,false));
  }
  // Engine integration for the new parameters, in addition to isolated core math.
  for(int mode:{0,1,2,3}){
   clean(*p);put(*p,"wave",2);put(*p,"routeA",1);put(*p,"filterMode",1);
   put(*p,"filter2Mode",float(mode));put(*p,"filter2Cutoff",500);put(*p,"filter2Res",0);
   auto audio=render(*p,48000,256,.65,{69},.6);auto m=metrics(audio);auto* d=m.getDynamicObject();
   d->setProperty("secondary_mode",mode);d->setProperty("fundamental_440",tone(audio,440,0,.2,.55));
   report.add(id++,"secondary filter integration","mode "+juce::String(mode),m,safety(m));
  }
  for(float sustain:{.25f,.85f}){
   clean(*p);put(*p,"osc1LayerEnv",1);put(*p,"osc1LayerAttack",.12f);put(*p,"osc1LayerDecay",.12f);put(*p,"osc1LayerSustain",sustain);
   put(*p,"osc1LayerRelease",.18f);auto audio=render(*p,48000,256,.85,{60},.62);auto m=metrics(audio);auto errors=safety(m);
   const double early=rms(audio,.015,.04),late=rms(audio,.35,.55);m.getDynamicObject()->setProperty("early_rms",early);m.getDynamicObject()->setProperty("sustain_rms",late);
   m.getDynamicObject()->setProperty("layer_sustain",sustain);if(sustain>.5f&&late<=early*1.3)errors.add("Oscillator-local attack not audible");
   report.add(id++,"layer envelope integration","layer A sustain "+juce::String(sustain),m,errors);
  }
  for(float tracking:{0.f,1.f}){
   clean(*p);put(*p,"wave",0);put(*p,"routeA",1);put(*p,"filterMode",1);put(*p,"cutoff",1000);put(*p,"filterKeyTrack",tracking);
   auto low=render(*p,48000,256,.65,{48},.6);auto high=render(*p,48000,256,.65,{72},.6);auto m=metrics(high);
   m.getDynamicObject()->setProperty("tracking",tracking);m.getDynamicObject()->setProperty("lower_register_centroid_hz",metrics(low)["centroid_hz"]);
   auto errors=safety(m);for(auto e:safety(metrics(low)))errors.add(e);
   report.add(id++,"key tracking integration","tracking "+juce::String(tracking),m,errors);
  }
  // Matched-configuration tests through the actual oscillator/VCA path,
  // not a separate approximation or a gain-only final output plugin.
  for(int key:{48,72}){
   clean(*p);put(*p,"engineMode",0);put(*p,"osc1Gain",-4);put(*p,"wave",0);put(*p,"osc2Enabled",1);
   put(*p,"osc2Wave",4);put(*p,"osc2Gain",-6);put(*p,"osc2PhaseReset",1);put(*p,"osc2Rand",0);put(*p,"osc2Unison",1);
   put(*p,"mix",.4f);put(*p,"routeA",1);put(*p,"routeB",1);put(*p,"filterMode",1);put(*p,"cutoff",7000);
   put(*p,"subLevel",0);put(*p,"lowWeight",0);put(*p,"bodyDensity",0);
   auto original=metrics(render(*p,48000,256,.72,{key},.65));
   put(*p,"bodyDensity",1);auto m=metrics(render(*p,48000,256,.72,{key},.65));auto errors=safety(m);
   for(auto e:safety(original))errors.add(e);
   m.getDynamicObject()->setProperty("original_body_to_presence_db",original["body_to_presence_db"]);
   m.getDynamicObject()->setProperty("original_rms",original["rms"]);
   if(double(m["rms"])<double(original["rms"])*1.03)errors.add("Oscillator blend did not restore power");
   if(double(m["body_to_presence_db"])<double(original["body_to_presence_db"])-.2)errors.add("Body circuit weakened lower harmonics");
   report.add(id++,"body density integration","matched oscillator blend note "+juce::String(key),m,errors);
  }
  for(int key:{40,43,47}){
   clean(*p);put(*p,"wave",0);put(*p,"masterOctave",0);put(*p,"osc1Octave",0);put(*p,"subEnabled",1);put(*p,"subWave",0);
   put(*p,"subOctave",-1);put(*p,"routeSub",0);put(*p,"bodyDensity",.8f);put(*p,"lowWeight",.22f);
   put(*p,"subLevel",.05f);auto original=render(*p,48000,256,.8,{key},.65);
   put(*p,"subLevel",.30f);auto audio=render(*p,48000,256,.8,{key},.65);auto m=metrics(audio);auto errors=safety(m);
   const double hz=220.*std::exp2((key-69.)/12.);
   const double before=tone(original,hz,0,.18,.60),after=tone(audio,hz,0,.18,.60);
   m.getDynamicObject()->setProperty("sub_hz",hz);m.getDynamicObject()->setProperty("sub_fundamental_before",before);m.getDynamicObject()->setProperty("sub_fundamental_boosted",after);
   if(after<before*1.5||after<1.e-5)errors.add("Sub boost did not reinforce the fundamental");
   report.add(id++,"protected sub integration","sub boost note "+juce::String(key),m,errors);
  }
  {
   clean(*p);put(*p,"filterKeyTrack",.2f);juce::StringArray errors;
   if(!p->dropModulation("INFINITY:MACRO:3","filterKeyTrack"))errors.add("Macro 4 drag route failed");
   const auto depth=p->modulationDepthFor("INFINITY:MACRO:3","filterKeyTrack");if(depth.isEmpty())errors.add("Macro 4 route missing");else put(*p,depth,.5f);
   put(*p,"freeMacro3",.8f);auto m=metrics(render(*p,48000,256,.5,{60},.4));
   const float actual=p->effectiveParameter("filterKeyTrack");m.getDynamicObject()->setProperty("expected",.6f);m.getDynamicObject()->setProperty("actual",actual);
   if(std::abs(actual-.6f)>.002f)errors.add("Macro 4 target is not modulated correctly");for(auto e:safety(m))errors.add(e);
   juce::MemoryBlock state;p->getStateInformation(state);auto xml=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));
   for(auto k:{"filterKeyTrack","filter2Mode","freeMacro3","bodyDensity"})if(auto* node=xml->getChildByAttribute("id",k))xml->removeChildElement(node,true);
   xml->removeAttribute("freeMacroTarget3_0");juce::AudioProcessor::copyXmlToBinary(*xml,state);p->setStateInformation(state.getData(),int(state.getSize()));
   if(get(*p,"filterKeyTrack")!=0||get(*p,"freeMacro3")!=0||get(*p,"bodyDensity")!=0||p->flexibleSourceTarget(10,0)>=0)errors.add("Old patch extension defaults failed");
   report.add(id++,"macro 4 integration","drag, signed depth and legacy recall",m,errors);
  }
 }
 if(group=="sampler-spectral"){
  Audio source{48000,{}};for(auto& c:source.ch)c.resize(192000);for(int n=0;n<192000;++n)source.ch[0][size_t(n)]=source.ch[1][size_t(n)]=float(.09*std::sin(2*pi*37*n/48000)+.03*std::sin(2*pi*22000*n/48000));runtime.createDirectory();const auto file=runtime.getChildFile("SpectralReference.wav");wav(file,source);
  int id=1;for(double rate:{44100.,48000.,96000.}){if(p->importSample(file,true).failed())throw std::runtime_error("Spectral source import");put(*p,"sampleRoot",60);put(*p,"sampleOctave",3);const auto audio=render(*p,rate,257,.45,{60},.4);auto m=metrics(audio);const double bass=tone(audio,296,0,.1,.35),alias=tone(audio,rate==44100?400:16000,0,.1,.35);m.getDynamicObject()->setProperty("bass_amplitude",bass);m.getDynamicObject()->setProperty("alias_amplitude",alias);m.getDynamicObject()->setProperty("host_rate",rate);auto errors=safety(m);if(bass<.085)errors.add("Pitch transposition weakens bass fundamental");if(!forceLegacySound&&alias>.001)errors.add("Pitched-up sampler has audible alias energy");report.add(id++,"sampler transposition spectrum",juce::String(rate)+" Hz host / +3 oct",m,errors);}
 }
 if(group=="release-pressure"){
  measureCallback=true;clean(*p);put(*p,"osc1Unison",7);put(*p,"osc2Enabled",1);put(*p,"osc2Wave",1);put(*p,"osc2Unison",7);put(*p,"mix",.5f);put(*p,"release",2);put(*p,"ampLong",1);put(*p,"gain",.035f);put(*p,"manualUnison",1);put(*p,"modernUnison",1);put(*p,"osc1Detune",.3f);put(*p,"osc2Detune",.26f);put(*p,"osc1Width",.65f);put(*p,"osc2Width",.65f);
  juce::MemoryBlock reference;p->getStateInformation(reference);
  for(int revision:{0,1}){auto xml=juce::AudioProcessor::getXmlFromBinary(reference.getData(),int(reference.getSize()));xml->setAttribute("circuitVoicingRevision",1);juce::MemoryBlock bytes;juce::AudioProcessor::copyXmlToBinary(*xml,bytes);p->setStateInformation(bytes.getData(),int(bytes.getSize()));p->useAdaptiveReleaseBudgetForTesting(revision!=0);std::vector<std::pair<double,juce::MidiMessage>> events;
   for(int chord=0;chord<24;++chord)for(int interval:{0,3,7,12}){const int note=48+(chord%4)*2+interval;const double at=chord*.25;events.push_back({at,juce::MidiMessage::noteOn(1,note,juce::uint8(100))});events.push_back({at+.18,juce::MidiMessage::noteOff(1,note)});}std::stable_sort(events.begin(),events.end(),[](const auto& a,const auto& b){return a.first<b.first;});
   const auto audio=render(*p,48000,128,8.,{},-1,{},events);auto m=metrics(audio);m.getDynamicObject()->setProperty("cpu_ratio",audio.dspSeconds/(audio.measuredFrames/audio.sr));m.getDynamicObject()->setProperty("max_callback_seconds",audio.maxCallback);report.add(revision+1,"release pressure",revision?"new released-voice budget":"legacy overlapping tails",m,safety(m));
  }
 }
 if(group=="performance"){
  measureCallback=true;Audio source{48000,{}};for(auto& c:source.ch)c.resize(192000);for(int n=0;n<192000;++n){source.ch[0][size_t(n)]=float(.08*std::sin(2*pi*55*n/48000)+.02*std::sin(2*pi*660*n/48000));source.ch[1][size_t(n)]=float(.08*std::sin(2*pi*55*n/48000)+.02*std::cos(2*pi*660*n/48000));}runtime.createDirectory();const auto file=runtime.getChildFile("PerformanceReference.wav");wav(file,source);
  int id=1;for(int kind=0;kind<6;++kind)for(int count:{1,8,16}){clean(*p);if(kind>=3){if(p->importSample(file,true).failed())throw std::runtime_error("Performance sample import");put(*p,"sampleRoot",60);if(kind==4){put(*p,"sampleOscEnabled",1);put(*p,"osc2Enabled",1);put(*p,"osc2Wave",1);put(*p,"osc2Gain",-18);}if(kind==5)put(*p,"source",4);}else {put(*p,"wave",0);put(*p,"osc1Unison",7);put(*p,"routeA",1);put(*p,"filterMode",kind==0?0:kind==1?5:6);put(*p,"cutoff",4000);}put(*p,"gain",.04f);std::vector<int> notes;for(int n=0;n<count;++n)notes.push_back(48+n);const auto audio=render(*p,48000,128,1.,notes);auto m=metrics(audio);m.getDynamicObject()->setProperty("callback_seconds",audio.dspSeconds);m.getDynamicObject()->setProperty("audio_seconds",audio.measuredFrames/audio.sr);m.getDynamicObject()->setProperty("cpu_ratio",audio.dspSeconds/(audio.measuredFrames/audio.sr));m.getDynamicObject()->setProperty("max_callback_seconds",audio.maxCallback);m.getDynamicObject()->setProperty("voice_count",count);m.getDynamicObject()->setProperty("kind",kind);report.add(id++,"performance reference",juce::String(kind)+" / "+juce::String(count)+" voices",m,safety(m));}
 }
 if(group=="sampler"||group=="matrix"){
  int id=1;for(double rate:{44100.,48000.,88200.,96000.})for(double hz:{30.,50.,100.,1000.,8000.})for(int mode=0;mode<4;++mode,++id){if(id<first||id>=last)continue;
   Audio reference{44100,{}};for(auto& c:reference.ch)c.resize(88200);for(int n=0;n<88200;++n){const float x=.15f*std::sin(float(2*pi*hz*n/44100));reference.ch[0][size_t(n)]=mode==2?0:x;reference.ch[1][size_t(n)]=mode==1?-x:x;}const auto file=runtime.getChildFile("Known.wav");runtime.createDirectory();if(mode==3){file.deleteFile();auto stream=file.createOutputStream();juce::WavAudioFormat fmt;auto wr=std::unique_ptr<juce::AudioFormatWriter>(fmt.createWriterFor(stream.get(),44100,1,24,{},0));stream.release();const float* data[]{reference.ch[0].data(),nullptr};wr->writeFromFloatArrays(data,1,88200);}else wav(file,reference);
   auto imported=p->importSample(file,true);if(imported.failed())throw std::runtime_error(imported.getErrorMessage().toStdString());const auto a=render(*p,rate,id%2?64:257,.7,{60});auto m=metrics(a);auto errors=safety(m);double worst=0;for(int c=0;c<2;++c){const double actual=tone(a,hz,c);if(mode==2&&c==0){if(actual>1.e-5)errors.add("Right-only file leaks into left channel");}else{const double delta=db(actual/.15);worst=std::max(worst,std::abs(delta));if(std::abs(delta)>(hz>=8000?1.5:.5))errors.add("Source gain/frequency balance changed: "+juce::String(delta,3)+" dB");}}
   m.getDynamicObject()->setProperty("max_source_error_db",worst);m.getDynamicObject()->setProperty("source_hz",hz);m.getDynamicObject()->setProperty("host_rate",rate);m.getDynamicObject()->setProperty("stereo_mode",mode);report.add(id,"sampler fidelity",juce::String(hz)+" Hz / "+juce::String(rate)+" / mode "+juce::String(mode),m,errors);
  }
 }
 if(group=="filter-drive"){
  int id=1;
  for(int mode:{0,1,4,5,6,11,14})for(int scene=0;scene<6;++scene){
   clean(*p);put(*p,"wave",float(wave(*p,"Sine")));put(*p,"routeA",1);put(*p,"engineMode",0);put(*p,"analogueUpgrade",1);put(*p,"analogueCharacter",.15f);put(*p,"gain",.2f);put(*p,"res",.85f);put(*p,"cutoff",450);
   put(*p,"filterMode",float(std::min(mode,6)));put(*p,"characterFilterMode",float(mode>=7?mode-6:0));
   const float input=scene==1?.1f:scene==2?1.f:scene==5?.5f:0.f,output=scene==3?.1f:scene==4?1.f:scene==5?.1f:0.f;
   put(*p,"filterInputDrive",input);put(*p,"drive",output);
   const auto audio=render(*p,48000,128,scene==5?1.2:.6,{45},-1,scene==5?std::function<void(double)>([&](double t){put(*p,"cutoff",float(90*std::pow(140.,t/1.2)));}):std::function<void(double)>{});
   auto m=metrics(audio);m.getDynamicObject()->setProperty("filter_mode",mode);m.getDynamicObject()->setProperty("input_drive",input);m.getDynamicObject()->setProperty("output_saturation",output);m.getDynamicObject()->setProperty("fundamental",tone(audio,110,0,.1,scene==5?1.:.5));m.getDynamicObject()->setProperty("third_harmonic",tone(audio,330,0,.1,scene==5?1.:.5));
   auto errors=safety(m);if(std::abs(double(m["dc"]))>.02)errors.add("Excessive DC offset");report.add(id++,"filter and drive",juce::String(mode)+" / scene "+juce::String(scene),m,errors);
  }
 }
 if(group=="matrix"){
  int id=81;for(auto name:{"Sine","Triangle","Saw","Pulse","303 Saw"})for(int note:{24,31,36,43})for(int route=0;route<2;++route,++id){if(id<first||id>=last)continue;clean(*p);put(*p,"wave",float(wave(*p,name)));put(*p,"routeA",float(route));const auto a=render(*p,48000,128,.8,{note});auto m=metrics(a);auto e=safety(m);const double fundamental=tone(a,juce::MidiMessage::getMidiNoteInHertz(note),0);if(fundamental<.004)e.add("Weak bass fundamental");m.getDynamicObject()->setProperty("fundamental",fundamental);report.add(id,"bass weight",juce::String(name)+" / "+juce::String(note)+" / route "+juce::String(route),m,e);}
  for(auto name:{"303 Saw","303 Square"})for(float resonance:{.25f,.6f,.85f})for(float drive:{0.f,.2f,.5f,.9f}){if(id>=first&&id<last){clean(*p);put(*p,"wave",float(wave(*p,name)));put(*p,"routeA",1);put(*p,"filterMode",6);put(*p,"res",resonance);put(*p,"filterInputDrive",drive);put(*p,"distEnabled",1);put(*p,"distHot",1);put(*p,"distDrive",.45f);put(*p,"distMix",.8f);put(*p,"distFollowCutoff",1);const auto a=render(*p,48000,128,1.6,{36},-1,[&](double t){put(*p,"cutoff",float(180*std::pow(45.,t/1.6)));});auto m=metrics(a);auto e=safety(m);m.getDynamicObject()->setProperty("early_rms",rms(a,.1,.35));m.getDynamicObject()->setProperty("late_rms",rms(a,1.2,1.5));report.add(id,"acid sweep",juce::String(name)+" res "+juce::String(resonance)+" drive "+juce::String(drive),m,e);if(resonance==.6f&&drive==.5f)wav(out.getChildFile("Acid_"+juce::String(name).replaceCharacter(' ','_')+".wav"),a);}++id;}
  for(int voices:{1,3,7})for(float width:{0.f,.25f,.6f,1.f})for(bool chord:{false,true}){if(id>=first&&id<last){clean(*p);put(*p,"wave",float(wave(*p,"Saw")));put(*p,"osc1Unison",float(voices));put(*p,"osc1Width",width);put(*p,"osc1Detune",.18f);const auto a=render(*p,48000,128,1.5,chord?std::vector<int>{60,64,67}:std::vector<int>{60});auto m=metrics(a);auto e=safety(m);if(width==0&&double(m["side_fraction"])>.001)e.add("Mono lead has unexpected stereo difference");report.add(id,"lead body and width",juce::String(voices)+" voices / width "+juce::String(width)+" / chord "+juce::String(int(chord)),m,e);}++id;}
  // Sample octave, loop and hybrid combinations retain a low anchor.
  for(int octave:{-1,0,1,2})for(bool loop:{false,true}){if(id>=first&&id<last){Audio source{48000,{}};for(auto& c:source.ch)c.resize(48000);for(int n=0;n<48000;++n)for(auto& c:source.ch)c[size_t(n)]=.12f*std::sin(float(2*pi*100*n/48000));runtime.createDirectory();const auto file=runtime.getChildFile("Performance.wav");wav(file,source);if(p->importSample(file,true).failed())throw std::runtime_error("Performance import");put(*p,"sampleOctave",float(octave));put(*p,"sampleLoop",loop?1:0);put(*p,"sampleLoopFade",15);put(*p,"sampleOscEnabled",1);put(*p,"osc2Enabled",1);put(*p,"osc2Wave",float(wave(*p,"Sine"))+1);put(*p,"osc2Gain",-18);put(*p,"mix",0);put(*p,"routeB",0);const auto a=render(*p,48000,128,.7,{60});auto m=metrics(a);auto e=safety(m);const double f=tone(a,100*std::exp2(octave),0,octave==2&&!loop?.04:.15,octave==2&&!loop?.20:.55);if(f<.1)e.add("Sample transposition loses fundamental");m.getDynamicObject()->setProperty("fundamental",f);report.add(id,"sample performance",juce::String(octave)+" oct / loop "+juce::String(int(loop))+" / hybrid",m,e);}++id;}
  for(float seconds:{.015f,.03f,.08f,.2f})for(bool down:{false,true}){if(id>=first&&id<last){Audio source{48000,{}};for(auto& c:source.ch)c.resize(96000);for(int n=0;n<96000;++n)for(auto& c:source.ch)c[size_t(n)]=.12f*std::sin(float(2*pi*440*n/48000));runtime.createDirectory();const auto file=runtime.getChildFile("Glide.wav");wav(file,source);if(p->importSample(file,true).failed())throw std::runtime_error("Glide import");put(*p,"sampleRoot",69);put(*p,"voiceMode",2);put(*p,"glideTime",seconds);const auto a=render(*p,48000,128,1.0,{down?81:69},-1,{},{{.3,juce::MidiMessage::noteOn(1,down?69:81,juce::uint8(110))}});auto m=metrics(a);auto e=safety(m);const double expected=down?440:880,level=tone(a,expected,0,.7,.95);if(level<.1)e.add("Sample glide does not reach the destination pitch");m.getDynamicObject()->setProperty("target_hz",expected);m.getDynamicObject()->setProperty("target_amplitude",level);report.add(id,"sample glide",juce::String(seconds)+" s / down "+juce::String(int(down)),m,e);}++id;}
  for(float warmth:{0.f,.2f,.5f,.8f})for(float movement:{0.f,.1f,.3f,.6f}){if(id>=first&&id<last){clean(*p);put(*p,"wave",float(wave(*p,"Saw")));put(*p,"engineMode",0);put(*p,"analogueLabEnabled",1);put(*p,"labWarmth",warmth);put(*p,"labMovement",movement);put(*p,"labVariation",.15f);const auto a=render(*p,48000,128,1.5,{36});auto m=metrics(a);auto e=safety(m);if(std::abs(double(m["dc"]))>.02)e.add("Excessive DC offset");report.add(id,"analogue stability",juce::String(warmth)+" warmth / "+juce::String(movement)+" movement",m,e);}++id;}
  if(id!=201)throw std::runtime_error("Matrix count must be 200");
 }
 if(group=="bank"){
  const juce::var wanted=argc>5?juce::JSON::parse(juce::File(argv[5])):juce::var{};const auto entries=p->presetBank().entries();if(entries.size()!=301)throw std::runtime_error("Expected 300 installed presets plus Init");
  int ordinal=0;for(size_t i=0;i<entries.size();++i){const auto entry=entries[i];if(entry.factory==0)continue;const int id=200+(++ordinal);if(id<first||id>=last)continue;if(wanted.isObject()&&!wanted.hasProperty(entry.key))continue;if(p->loadBankPreset(int(i)).failed())throw std::runtime_error("Preset load failure");juce::MemoryBlock state;p->getStateInformation(state);const bool bass=entry.category.containsIgnoreCase("bass")||entry.category=="Acid";const int root=bass?36:60;
   std::vector<std::pair<double,juce::MidiMessage>> phrase;for(double t:{.4,.8}){phrase.push_back({t,juce::MidiMessage::noteOn(1,root,juce::uint8(110))});phrase.push_back({t+.18,juce::MidiMessage::noteOff(1,root)});}phrase.push_back({1.3,juce::MidiMessage::noteOn(1,root,juce::uint8(110))});phrase.push_back({3.3,juce::MidiMessage::noteOff(1,root)});auto a=render(*p,48000,256,4.0,{root},.18,{},phrase);auto normal=metrics(a);normal.getDynamicObject()->setProperty("first_hit_rms",rms(a,.02,.18));normal.getDynamicObject()->setProperty("third_hit_rms",rms(a,.82,.98));p->setStateInformation(state.getData(),int(state.getSize()));for(int macro=0;macro<3;++macro){put(*p,"freeMacro"+juce::String(macro),1);put(*p,"macro"+juce::String(macro),1);}auto b=render(*p,48000,257,1.3,bass?std::vector<int>{root}:std::vector<int>{root,root+7,root+12});auto stress=metrics(b);auto errors=safety(normal);for(auto error:safety(stress))errors.add("Macro/chord: "+error);auto* m=new juce::DynamicObject;m->setProperty("key",entry.key);m->setProperty("category",entry.category);m->setProperty("source",get(*p,"source"));m->setProperty("normal",normal);m->setProperty("stress",stress);m->setProperty("sample_start",get(*p,"sampleStart"));m->setProperty("filter_cutoff",get(*p,"cutoff"));m->setProperty("reference_gain_db",get(*p,"presetReferenceGain"));report.add(id,"factory preset",entry.name,juce::var(m),errors);
   if(i%40==1)wav(out.getChildFile("Audition_"+juce::String(i)+".wav"),a);
  }
 }
 if(premiumFactory&&first==1&&last==501&&report.rows.size()!=119)throw std::runtime_error("Premium factory audit expected 119 patches");
 std::cout<<"Completed "<<report.rows.size()<<" cases; "<<report.failed<<" require review\n";return report.failed?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 2;}}

#include "../Source/PluginProcessor.h"
#include "../Source/CustomTableQuality.h"
#include <set>
#include <iostream>
#include <stdexcept>

namespace {
constexpr int size=4096,fundamental=137;
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Measurement{double alias=0,fundamentalAmplitude=0,dc=0;};
Measurement measureFunction(const std::function<float(double)>& read,int bin){
    juce::dsp::FFT fft(12);std::array<float,size*2> data{};
    const double increment=double(bin)/size;
    for(int n=0;n<size;++n){data[size_t(n)]=read(n*increment);need(std::isfinite(data[size_t(n)]),"non-finite oscillator");}
    fft.performFrequencyOnlyForwardTransform(data.data());double total=0,unwanted=0;
    for(int i=1;i<size/2;++i){const double energy=double(data[size_t(i)])*data[size_t(i)];total+=energy;bool wanted=false;
        for(int h=1;h*bin<size/2;++h)if(std::abs(i-h*bin)<=1){wanted=true;break;}
        if(!wanted)unwanted+=energy;
    }
    return {unwanted/std::max(total,1.e-30),2*data[size_t(bin)]/size,data[0]/size};
}
Measurement measure(int wave,float scan,bool quality,int bin){
    return measureFunction([&](double phase){return SpaceInfinityProcessor::oscillatorFrameSample(phase,wave,scan,double(bin)/size,quality);},bin);
}
double coefficient(const std::array<float,512>& frame,int harmonic){
    double re=0,im=0;for(int i=0;i<512;++i){const double p=2*infinity::pi*harmonic*i/512;re+=frame[size_t(i)]*std::cos(p);im+=frame[size_t(i)]*std::sin(p);}return 2*std::hypot(re,im)/512;
}
void set(SpaceInfinityProcessor& p,const juce::String& id,float value){auto* a=p.state.getParameter(id);need(a!=nullptr,"test parameter missing");a->setValueNotifyingHost(a->convertTo0to1(value));}
std::array<double,2> renderedTones(SpaceInfinityProcessor& p){
    p.prepareToPlay(48000,128);double re[2]{},im[2]{};int count=0;
    for(int block=0;block<160;++block){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,juce::uint8(110)),0);p.processBlock(audio,midi);
        for(int n=0;n<128;++n){const float x=audio.getSample(0,n);need(std::isfinite(x)&&std::abs(x)<1,"custom table audio invalid");if(block<40)continue;
            for(int band=0;band<2;++band){const double phase=2*infinity::pi*(band==0?440:1320)*(block*128+n)/48000;re[band]+=x*std::cos(phase);im[band]+=x*std::sin(phase);}++count;}}
    return {2*std::hypot(re[0],im[0])/count,2*std::hypot(re[1],im[1])/count};
}
void customTests(SpaceInfinityProcessor& p){
    infinity::Wavetable table;table.count=2;
    for(int n=0;n<512;++n){table.frames[0][size_t(n)]=2.f*n/512-1;table.frames[1][size_t(n)]=n<173?1.f:-.4f;}
    auto cache=infinity::CustomTableQuality::build(table);
    int aliasCases=0;double worst=0;
    for(float scan:{0.f,.5f,1.f}){
        for(int bin:{37,137,337}){
            const auto raw=measureFunction([&](double phase){return table.sample(phase,scan);},bin);
            const auto clean=measureFunction([&](double phase){return cache->sample(phase,scan,double(bin)/size);},bin);
            if(raw.alias>1.e-5){const double ratio=clean.alias/raw.alias;worst=std::max(worst,ratio);need(ratio<.1,"custom cache fails to reduce aliases");++aliasCases;}
        }
        for(int n=-100;n<1000;++n){const double phase=n*.01371;need(table.sample(phase,scan)==cache->sample(phase,scan,1./4096),"custom cache changes raw low-register frame");}
    }
    need(aliasCases==9,"custom alias coverage");
    const auto held=cache->sample(.18f,.3f,.01);table.frames[0].fill(0);
    need(cache->sample(.18f,.3f,.01)==held,"published custom cache is mutable");
    for(double inc:{-.8,-.5,.5,.8})need(cache->sample(.2f,0,inc)==0,"custom Nyquist guard");
    need(cache->sample(std::numeric_limits<double>::infinity(),0,.01)==0,"custom invalid phase guard");
    table.count=64;for(int f=0;f<64;++f)for(int n=0;n<512;++n)table.frames[size_t(f)][size_t(n)]=float(std::sin(2*infinity::pi*(1+f%5)*n/512));
    cache=infinity::CustomTableQuality::build(table);
    need(std::isfinite(cache->sample(-1.2,1,.001)),"maximum custom bank endpoint");

    const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityTableProbe",{},false);folder.createDirectory();
    struct Cleanup{juce::File folder;~Cleanup(){folder.deleteRecursively();}} cleanup{folder};
    for(int frameSize:{512,1024,2048}){
        juce::AudioBuffer<float> audio(1,frameSize);
        for(int n=0;n<frameSize;++n){const double angle=2*infinity::pi*n/frameSize;audio.setSample(0,n,float(.6*std::sin(7*angle)+.2*std::sin((frameSize==512?101:400)*angle)));}
        const auto file=folder.getChildFile("Frame"+juce::String(frameSize)+".wav");auto stream=file.createOutputStream();juce::WavAudioFormat wav;
        auto writer=std::unique_ptr<juce::AudioFormatWriter>(wav.createWriterFor(stream.get(),48000,1,24,{},0));need(writer!=nullptr,"custom WAV writer");stream.release();need(writer->writeFromAudioSampleBuffer(audio,0,frameSize),"custom WAV write");writer.reset();
        need(p.importWavetable(file,frameSize).wasOk(),"custom WAV import");const auto frame=p.tableFrame(0);const double fundamental=coefficient(frame,7);
        need(fundamental>.7,"wavetable import loses retained fundamental");
        if(frameSize==512)need(std::abs(coefficient(frame,101)/fundamental-1./3)<1.e-5,"512-point import spectrum changed");
        else need(coefficient(frame,112)/fundamental<1.e-5,"wavetable import folds a removed harmonic into 112");
    }
    for(bool rejected:{false,true}){
        constexpr int frameSize=2048;juce::AudioBuffer<float> audio(1,frameSize);
        for(int n=0;n<frameSize;++n)audio.setSample(0,n,float((rejected?.5:1.e-5)*std::sin(2*infinity::pi*(rejected?400:7)*n/frameSize)));
        const auto file=folder.getChildFile(rejected?"Rejected.wav":"Quiet.wav");auto stream=file.createOutputStream();juce::WavAudioFormat wav;
        auto writer=std::unique_ptr<juce::AudioFormatWriter>(wav.createWriterFor(stream.get(),48000,1,24,{},0));need(writer!=nullptr,"import-floor writer");stream.release();need(writer->writeFromAudioSampleBuffer(audio,0,frameSize),"import-floor write");writer.reset();
        need(p.importWavetable(file,frameSize).wasOk(),"import-floor input");const auto frame=p.tableFrame(0);float peak=0;for(float x:frame)peak=std::max(peak,std::abs(x));
        if(rejected)need(peak==0,"rejected high harmonics amplified FFT residue into audio");
        else need(coefficient(frame,7)>.98,"relative import floor destroys a quiet valid frame");
    }
    // The former decimation path never visited odd source samples at 1024 points.
    // A malformed float between those positions must reject without publishing.
    {
        const auto before=p.tableFrame(0);const auto bad=folder.getChildFile("InvalidFloat.wav");
        auto stream=bad.createOutputStream();need(stream!=nullptr,"invalid fixture stream");
        stream->write("RIFF",4);stream->writeInt(36+1024*4);stream->write("WAVEfmt ",8);
        stream->writeInt(16);stream->writeShort(3);stream->writeShort(1);stream->writeInt(48000);stream->writeInt(48000*4);stream->writeShort(4);stream->writeShort(32);stream->write("data",4);stream->writeInt(1024*4);
        for(int n=0;n<1024;++n)stream->writeFloat(n==1?std::numeric_limits<float>::quiet_NaN():float(std::sin(2*infinity::pi*n/1024)));
        stream.reset();need(p.importWavetable(bad,1024).failed(),"non-finite source sample was missed");need(p.tableFrame(0)==before&&p.tableFrameCount()==1,"failed import changed the active bank");
    }
    p.loadPreset(0);
    for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","analogueUpgrade","osc2Enabled","noiseLevel","subLevel","drive","filterInputDrive","motionDepth","lfodepth","analogueCharacter","soundLife","ampVelocity","osc1Rand","osc1Width","filterEnvAmount","presetTrim","presetReferenceGain","osc1Warp","oscMelt","routeA","osc1Gain","osc1Octave","osc1Semitone","osc1Tune"})set(p,id,0);
    for(int lfo=0;lfo<3;++lfo)set(p,p.lfoParameterId(lfo,"Enabled"),0);
    set(p,"engineMode",1);set(p,"gain",.3f);set(p,"wave",30);set(p,"source",0);set(p,"cleanVCO",1);set(p,"manualUnison",1);set(p,"osc1Unison",1);set(p,"osc1PhaseReset",1);set(p,"attack",.002f);set(p,"release",.01f);set(p,"ampSustain",1);set(p,"mix",0);set(p,"wavetableScan",0);
    std::array<float,512> sine{},third{};for(int n=0;n<512;++n){sine[size_t(n)]=float(std::sin(2*infinity::pi*n/512));third[size_t(n)]=float(std::sin(6*infinity::pi*n/512));}
    p.editTableFrame(0,sine);auto tones=renderedTones(p);need(tones[0]>.02&&tones[1]<.001,"frame edit not reflected by custom cache");
    p.addTableFrame(0);p.editTableFrame(1,third);set(p,"wavetableScan",1);tones=renderedTones(p);need(tones[1]>.02&&tones[0]<.001,"added frame cache wrong");
    juce::MemoryBlock state;p.getStateInformation(state);auto restored=std::make_unique<SpaceInfinityProcessor>();restored->setStateInformation(state.getData(),int(state.getSize()));tones=renderedTones(*restored);need(tones[1]>.02&&tones[0]<.001,"custom cache missing after state restore");
    p.removeTableFrame(0);set(p,"wavetableScan",0);tones=renderedTones(p);need(tones[1]>.02&&tones[0]<.001&&p.tableFrameCount()==1,"removed frame cache wrong");
    std::cout<<"Custom table alias comparisons "<<aliasCases<<"; worst cleaned/raw ratio "<<worst<<"; imports 512/1024/2048, immutable cache, 64-frame endpoints, edit/add/remove/restore audio passed\n";
}
struct ScanAudio{std::vector<float> audio;int latency=0;};
ScanAudio scanRender(SpaceInfinityProcessor& p,int oscillator,bool smooth,bool change){
    set(p,"declickEnabled",smooth?1:0);set(p,"wave",2);set(p,"osc2Wave",3);
    set(p,"osc1Enabled",oscillator==0?1:0);set(p,"osc2Enabled",oscillator==1?1:0);set(p,"mix",float(oscillator));
    for(auto id:{"osc2Gain","osc2Rand","osc2Octave","osc2Semitone","osc2Tune","osc2Width","osc2Warp","wavetableScan","osc2WTPos"})set(p,id,0);
    set(p,"osc2Unison",1);set(p,"osc2PhaseReset",1);set(p,"independentWTPos",1);set(p,"routeB",0);
    p.prepareToPlay(48000,128);ScanAudio result;result.latency=p.getLatencySamples();
    for(int block=0;block<192;++block){if(block==50&&change)set(p,oscillator==0?"wavetableScan":"osc2WTPos",1);
        juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,juce::uint8(110)),0);p.processBlock(audio,midi);
        for(int n=0;n<128;++n){const float x=audio.getSample(0,n);need(std::isfinite(x),"WT position automation is non-finite");result.audio.push_back(x);}}
    return result;
}
double difference(const ScanAudio& a,const ScanAudio& b,int begin,int count){double sum=0;for(int n=begin;n<begin+count;++n){const double d=a.audio[size_t(n)]-b.audio[size_t(n)];sum+=d*d;}return std::sqrt(sum/count);}
void scanTests(SpaceInfinityProcessor& p){
    for(int oscillator=0;oscillator<2;++oscillator){
        const auto reference=scanRender(p,oscillator,true,false),hard=scanRender(p,oscillator,false,true),smooth=scanRender(p,oscillator,true,true);
        const int start=50*128+smooth.latency;need(start+96<int(smooth.audio.size()),"automation analysis window");
        const double abrupt=difference(hard,reference,start,96),slewed=difference(smooth,reference,start,96),settled=difference(smooth,hard,160*128,1024);
        need(abrupt>1.e-5,"WT automation probe has no audible change");need(slewed<abrupt*.65,"WT position step is not softened");need(settled<1.e-5,"WT position slew does not reach the same final sound");
        std::cout<<"Osc "<<oscillator+1<<" WT position onset RMS "<<abrupt<<" -> "<<slewed<<"; settled difference "<<settled<<'\n';
    }
}
void physicalFrames(const juce::File& output){
    juce::Array<juce::var> rows;const auto names=SpaceInfinityProcessor::oscillatorWaves();
    for(int wave=4;wave<=9;++wave){std::set<juce::String> fingerprints;
        for(int frame=0;frame<17;++frame){const float scan=frame/16.f;std::array<float,512> table{};double mean=0,energy=0,delta=0;float peak=0;
            for(int n=0;n<512;++n){const float x=SpaceInfinityProcessor::oscillatorFrameSample(double(n)/512,wave,scan,0,true),old=SpaceInfinityProcessor::oscillatorFrameSample(double(n)/512,wave,scan,0,false);table[size_t(n)]=x;mean+=x/512.;energy+=double(x)*x/512;delta+=double(x-old)*(x-old)/512;peak=std::max(peak,std::abs(x));}
            need(std::abs(mean)<1.e-5&&peak>.99f&&peak<=1.00001f&&energy>.0025,"physical frame headroom/DC/energy");need(std::sqrt(delta)>.01,"physical frame was not revised");
            const double h1=coefficient(table,1),h2=coefficient(table,2);
            if(wave==4||wave==5){const double duty=wave==4?.125+.1*scan:.72-.12*scan;need(std::abs(h2/h1-std::abs(std::cos(infinity::pi*duty)))<.004,"pulse duty spectrum is inaccurate");}
            if(wave==6)need(std::abs(h2/h1-.5*std::exp(-(.06+.22*scan)))<.0002,"rounded-saw rolloff is inaccurate");
            if(wave==7)need(h2<1.e-5,"symmetric folded sine has even harmonics");
            if(wave==8)need(std::abs(h2/h1-(.45+.55*scan))<.0002,"double-sine harmonic balance");
            if(wave==9){const double ratio=.375*scan/((1-.375*scan)*4/(3*infinity::pi));need(std::abs(h1/h2-ratio)<.002,"rectification spectrum is inaccurate");}
            const auto fingerprint=juce::SHA256(table.data(),sizeof(table)).toHexString();fingerprints.insert(fingerprint);
            auto* row=new juce::DynamicObject;row->setProperty("wave",wave);row->setProperty("name",names[wave]);row->setProperty("frame",frame);row->setProperty("scan",scan);row->setProperty("peak",peak);row->setProperty("mean",mean);row->setProperty("rms",std::sqrt(energy));row->setProperty("rms_difference_from_legacy",std::sqrt(delta));row->setProperty("sha256",fingerprint);rows.add(juce::var(row));
        }need(fingerprints.size()==17,"revised waveform positions are duplicated");
    }
    need(rows.size()==102,"physical frame revision count");if(output!=juce::File{}){output.getParentDirectory().createDirectory();need(output.replaceWithText(juce::JSON::toString(juce::var(rows))),"cannot save frame revision ledger");}
    std::cout<<"102 distinct physical waveform frames revised; duty, rolloff, folding and rectification checks passed\n";
}
double warpAlias(SpaceInfinityProcessor& p,int shape,int mode,float amount,bool quality){
    set(p,"wave",float(shape));set(p,"osc1Warp",float(mode));set(p,"osc1WarpAmount",amount);set(p,"cleanVCO",quality?1:0);set(p,"osc1Enabled",1);set(p,"osc2Enabled",0);set(p,"osc2Wave",3);set(p,"osc2Octave",1);set(p,"mix",0);set(p,"wavetableScan",0);set(p,"osc1Width",0);set(p,"declickEnabled",1);
    p.prepareToPlay(48000,128);double energy=0,dc=0;std::array<double,6> re{},im{};
    constexpr int begin=14400,length=4800;
    for(int block=0;block<150;++block){juce::AudioBuffer<float> b(2,128);juce::MidiBuffer midi;if(block==0)midi.addEvent(juce::MidiMessage::noteOn(1,105,juce::uint8(110)),0);p.processBlock(b,midi);
        for(int n=0;n<128;++n){const int i=block*128+n;if(i<begin)continue;const double x=b.getSample(0,n);need(std::isfinite(x)&&std::abs(x)<1,"warp output invalid");energy+=x*x/length;dc+=x/length;for(int h=1;h<=6;++h){const double phase=2*infinity::pi*3520*h*i/48000;re[size_t(h-1)]+=x*std::cos(phase);im[size_t(h-1)]+=x*std::sin(phase);}}}
    double wanted=dc*dc;for(int h=0;h<6;++h)wanted+=2*(re[size_t(h)]*re[size_t(h)]+im[size_t(h)]*im[size_t(h)])/(length*length);
    return std::max(0.,(energy-wanted)/std::max(1.e-30,energy));
}
void warpTests(SpaceInfinityProcessor& p){
    int improved=0,eligible=0;double sum=0;
    for(int shape:{0,1,2})for(int mode:{1,2,3})for(float amount:{.2f,.55f,.9f}){
        const double raw=warpAlias(p,shape,mode,amount,false),quality=warpAlias(p,shape,mode,amount,true);
        std::cout<<"Warp alias shape "<<shape<<" mode "<<mode<<" amount "<<amount<<": "<<raw<<" -> "<<quality<<'\n';
        if(raw>1.e-5){++eligible;sum+=std::log(std::max(1.e-12,quality/raw));if(quality<raw)++improved;}
    }
    need(eligible>=6&&improved>=eligible*3/4&&std::exp(sum/eligible)<.8,"warp quality did not improve representative foldback");
    std::cout<<"Warp checks passed: improved "<<improved<<" / "<<eligible<<" eligible; geometric ratio "<<std::exp(sum/eligible)<<'\n';
}
std::vector<float> flexibleScanAudio(SpaceInfinityProcessor& p,int blockSize,bool enabled,int mode){
    for(int source=0;source<10;++source)for(int slot=0;slot<16;++slot)p.assignFlexibleSource(source,slot,-1);set(p,"osc1Enabled",0);set(p,"osc2Enabled",1);set(p,"osc2Wave",3);set(p,"osc2Octave",0);set(p,"osc1Warp",0);set(p,"osc2Warp",0);set(p,"mix",1);set(p,"osc2WTPos",.1f);set(p,"independentWTPos",1);
    for(auto field:{"Delay","Rise","Smooth","Phase","Host"})set(p,p.lfoParameterId(0,field),0);
    set(p,p.lfoParameterId(0,"Enabled"),enabled?1:0);set(p,p.lfoParameterId(0,"Sync"),0);set(p,p.lfoParameterId(0,"Speed"),7);set(p,p.lfoParameterId(0,"Mode"),float(mode));set(p,p.lfoParameterId(0,"Mono"),0);
    p.assignFlexibleSource(3,0,p.flexibleTargetIndex("osc2WTPos"));set(p,p.flexibleDepthId(3,0),.8f);
    p.prepareToPlay(48000,blockSize);std::vector<float> result;
    for(int offset=0;offset<19200;offset+=blockSize){const int count=std::min(blockSize,19200-offset);juce::AudioBuffer<float> audio(2,count);juce::MidiBuffer midi;if(offset==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,juce::uint8(110)),0);
        if(offset<=3840&&offset+count>3840)midi.addEvent(juce::MidiMessage::noteOn(1,76,juce::uint8(100)),3840-offset);
        p.processBlock(audio,midi);for(int n=0;n<count;++n)result.push_back(audio.getSample(0,n));}
    return result;
}
void flexibleScanTests(SpaceInfinityProcessor& p){
    for(int mode:{0,1}){
        const auto a=flexibleScanAudio(p,64,true,mode),b=flexibleScanAudio(p,257,true,mode),off=flexibleScanAudio(p,64,false,mode);double maximum=0,change=0;
        for(size_t n=0;n<a.size();++n){maximum=std::max(maximum,std::abs(double(a[n])-b[n]));change+=double(a[n]-off[n])*(a[n]-off[n])/a.size();}
        need(maximum<2.e-5,"oscillator 2 flexible WT modulation depends on block size");need(std::sqrt(change)>1.e-4,"flexible WT modulation has no sound effect");
        std::cout<<"WT 2 flexible LFO mode "<<mode<<" block64/257 maximum error "<<maximum<<"; modulation RMS change "<<std::sqrt(change)<<'\n';
    }for(int source=0;source<10;++source)for(int slot=0;slot<16;++slot)p.assignFlexibleSource(source,slot,-1);
}
std::vector<float> tightEnvelopeAudio(SpaceInfinityProcessor& p,float inactiveSub){
    set(p,"osc1Enabled",1);set(p,"osc2Enabled",0);set(p,"mix",0);set(p,"wave",2);set(p,"osc1Warp",0);set(p,"subEnabled",0);set(p,"subLevel",inactiveSub);set(p,"attack",0);set(p,"release",0);set(p,"ampTimed",0);set(p,"analogueUpgrade",0);set(p,"declickEnabled",1);set(p,"ampSustain",1);set(p,"wavetableScan",0);
    p.prepareToPlay(48000,128);std::vector<float> result;
    for(int offset=0;offset<2048;offset+=128){juce::AudioBuffer<float> b(2,128);juce::MidiBuffer midi;if(offset==0)midi.addEvent(juce::MidiMessage::noteOn(1,69,juce::uint8(110)),0);if(offset<=960&&offset+128>960)midi.addEvent(juce::MidiMessage::noteOff(1,69),960-offset);p.processBlock(b,midi);for(int n=0;n<128;++n)result.push_back(b.getSample(0,n));}
    return result;
}
void tightEnvelopeTests(SpaceInfinityProcessor& p){
    const auto a=tightEnvelopeAudio(p,0),b=tightEnvelopeAudio(p,.9f);double maximum=0,tail=0;for(size_t n=0;n<a.size();++n){maximum=std::max(maximum,std::abs(double(a[n])-b[n]));if(n>=1920)tail+=double(a[n])*a[n]/128;}
    need(maximum<1.e-7,"disabled sub setting softens the attack");need(std::sqrt(tail)<1.e-5,"legacy zero-release envelope has an extended tail");
    std::cout<<"Inactive sub envelope difference "<<maximum<<"; tight legacy release tail RMS "<<std::sqrt(tail)<<'\n';
}
void cpuReference(SpaceInfinityProcessor& p,const juce::File& folder,bool compare){
    folder.createDirectory();juce::Array<juce::var> results;
    for(int scenario=0;scenario<36;++scenario){
        p.loadPreset(0);set(p,"gain",.08f);set(p,"cleanVCO",1);set(p,"manualUnison",scenario<30?1:0);set(p,"osc1PhaseReset",1);set(p,"osc2PhaseReset",1);set(p,"osc1Rand",0);set(p,"osc2Rand",0);
        set(p,"osc1Unison",float(scenario%3==0?1:scenario%3==1?7:16));set(p,"osc2Unison",float(scenario%3==0?1:scenario%3==1?7:16));set(p,"osc1UnisonMode",float(scenario%5));set(p,"osc2UnisonMode",float((scenario+2)%5));
        set(p,"osc1Stack",scenario==27?4.f:0.f);set(p,"osc2Stack",scenario==28?3.f:0.f);set(p,"osc1Blend",scenario==29?1.f:.62f);set(p,"osc2Blend",.85f);
        static const int waves[]{0,4,9,31,37,30};set(p,"wave",float(waves[scenario%6]));set(p,"osc2Wave",float(waves[(scenario+2)%6]+1));
        set(p,"wavetableScan",scenario%2?.37f:0.f);set(p,"independentWTPos",1);set(p,"osc2WTPos",scenario%2?.61f:0.f);
        if(scenario>=6&&scenario<21){set(p,"osc1Warp",float(1+(scenario-6)/3));set(p,"osc1WarpAmount",.43f);}
        if(scenario>=21&&scenario<27){set(p,"analogueLabEnabled",1);set(p,"labWarmth",.7f);set(p,"labMovement",.6f);set(p,"analogueCharacter",.6f);set(p,"analogueLabRange",float(scenario%3));}
        set(p,"osc1Width",.6f);set(p,"osc2Width",.7f);set(p,"filterEnvAmount",1.5f);set(p,"ampSustain",.8f);set(p,"release",.05f);
        p.prepareToPlay(48000,128);std::vector<float> data;data.reserve(128*2*80);
        for(int block=0;block<80;++block){if(block==30){set(p,"osc1Detune",.37f);set(p,"wavetableScan",.72f);set(p,"analogueCharacter",.35f);}
            juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(block==0)for(int note:{48,55,60,64})midi.addEvent(juce::MidiMessage::noteOn(1,note,juce::uint8(90)),0);if(block==55)for(int note:{48,55,60,64})midi.addEvent(juce::MidiMessage::noteOff(1,note),17);p.processBlock(audio,midi);for(int n=0;n<128;++n)for(int ch=0;ch<2;++ch)data.push_back(audio.getSample(ch,n));}
        const auto file=folder.getChildFile("Case-"+juce::String(scenario)+".f32");double error=0;int different=0;
        if(compare){juce::MemoryBlock reference;need(file.loadFileAsData(reference)&&reference.getSize()==data.size()*sizeof(float),"CPU reference data missing");const auto* old=static_cast<const float*>(reference.getData());for(size_t n=0;n<data.size();++n){need(std::isfinite(data[n]),"CPU render nonfinite");error=std::max(error,std::abs(double(data[n])-old[n]));if(data[n]!=old[n])++different;}need(error<=1.e-7,"CPU optimisation changes sound");}
        else need(file.replaceWithData(data.data(),data.size()*sizeof(float)),"CPU reference write failed");
        auto* row=new juce::DynamicObject;row->setProperty("case",scenario);row->setProperty("maximum_sample_error",error);row->setProperty("different_samples",different);results.add(juce::var(row));
    }
    folder.getChildFile(compare?"COMPARISON.json":"BASELINE.json").replaceWithText(juce::JSON::toString(results));std::cout<<"36 CPU audio reference cases "<<(compare?"compared":"written")<<" at 4x processing\n";
}
void callbackTiming(SpaceInfinityProcessor& p,const juce::File& output){
    juce::Array<juce::var> rows;
    for(int voices:{1,4,8})for(int unison:{1,7}){
        set(p,"source",0);set(p,"wave",6);set(p,"osc2Wave",10);set(p,"osc1Enabled",1);set(p,"osc2Enabled",1);set(p,"mix",.5f);set(p,"cleanVCO",1);set(p,"manualUnison",1);set(p,"osc1Unison",float(unison));set(p,"osc2Unison",float(unison));set(p,"ampSustain",1);set(p,"gain",.1f);
        p.prepareToPlay(48000,128);juce::AudioBuffer<float> audio(2,128);std::vector<double> times;times.reserve(384);
        for(int block=0;block<400;++block){juce::MidiBuffer midi;if(block==0)for(int v=0;v<voices;++v)midi.addEvent(juce::MidiMessage::noteOn(1,48+v*3,juce::uint8(90)),0);
            const double start=juce::Time::getMillisecondCounterHiRes();p.processBlock(audio,midi);const double elapsed=juce::Time::getMillisecondCounterHiRes()-start;
            if(block>=16)times.push_back(elapsed);
        }
        std::sort(times.begin(),times.end());auto* row=new juce::DynamicObject;
        row->setProperty("voices",voices);row->setProperty("unison_per_oscillator",unison);row->setProperty("sample_rate",48000);row->setProperty("block_size",128);row->setProperty("processing_factor",4);
        row->setProperty("median_callback_ms",times[times.size()/2]);row->setProperty("p99_callback_ms",times[size_t(times.size()*.99)]);row->setProperty("maximum_callback_ms",times.back());row->setProperty("block_budget_ms",128000./48000.);rows.add(juce::var(row));
    }
    output.replaceWithText(juce::JSON::toString(rows));
    std::cout<<"Six callback timing cases recorded; platform diagnostics, not a real-time certification\n";
}
}
int main(int argc,char** argv){try{juce::ScopedJuceInitialiser_GUI gui;
    // Constructor must prepare shared tables before a host starts its callback.
    const auto start=juce::Time::getMillisecondCounterHiRes();auto synth=std::make_unique<SpaceInfinityProcessor>();
    const double startup=juce::Time::getMillisecondCounterHiRes()-start;
    if(argc>2&&juce::String(argv[1])=="--timing"){callbackTiming(*synth,juce::File(argv[2]));return 0;}
    if(argc>2&&juce::String(argv[1])=="--cpu-reference"){cpuReference(*synth,juce::File(argv[2]),argc>3);return 0;}
    int scenarios=0,aliasCases=0;double worstRatio=0,maxLowShift=0;
    for(int wave=0;wave<52;++wave){if(wave==30)continue;
        for(float scan:{0.f,.375f,1.f}){
            // Base saw/pulse/sine keep their existing analytic/BLEP paths.
            if(wave<3&&scan==0)continue;
            const bool physical=wave>=4&&wave<=9;
            const auto raw=physical?measureFunction([&](double phase){return SpaceInfinityProcessor::oscillatorFrameSample(phase,wave,scan,0,true);},fundamental):measure(wave,scan,false,fundamental),clean=measure(wave,scan,true,fundamental);
            if(wave<37&&raw.alias>1.e-5){const double ratio=clean.alias/raw.alias;worstRatio=std::max(worstRatio,ratio);need(ratio<.65,"Clean VCO fails to reduce non-harmonic foldback");++aliasCases;}
            const auto lowRaw=physical?measureFunction([&](double phase){return SpaceInfinityProcessor::oscillatorFrameSample(phase,wave,scan,0,true);},1):measure(wave,scan,false,1),lowClean=measure(wave,scan,true,1);
            if(lowRaw.fundamentalAmplitude>1.e-5){const double shift=20*std::log10(lowClean.fundamentalAmplitude/lowRaw.fundamentalAmplitude);maxLowShift=std::max(maxLowShift,std::abs(shift));need(std::abs(shift)<.01,"Clean VCO weakens bass fundamental");}
            need(std::abs(clean.dc)<1.e-5,"Clean VCO introduces DC");
            for(double rate:{-.5,.5,.8})need(SpaceInfinityProcessor::oscillatorFrameSample(.31,wave,scan,rate,true)==0,"beyond-Nyquist oscillator is not muted");
            ++scenarios;
        }
    }
    need(aliasCases>=20,"insufficient alias comparison coverage");
    customTests(*synth);
    scanTests(*synth);
    physicalFrames(argc>1?juce::File(argv[1]):juce::File{});
    warpTests(*synth);
    flexibleScanTests(*synth);
    tightEnvelopeTests(*synth);
    std::cout<<"Waveform/scan scenarios "<<scenarios<<"; alias comparisons "<<aliasCases
             <<"; worst cleaned/raw alias-energy ratio "<<worstRatio
             <<"; max low-fundamental shift dB "<<maxLowShift
             <<"; cold processor construction ms "<<startup<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

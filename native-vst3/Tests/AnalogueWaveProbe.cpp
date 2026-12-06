#include "../Source/PluginProcessor.h"
#include "../Source/CustomTableQuality.h"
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
}
int main(){try{juce::ScopedJuceInitialiser_GUI gui;
    // Constructor must prepare shared tables before a host starts its callback.
    const auto start=juce::Time::getMillisecondCounterHiRes();auto synth=std::make_unique<SpaceInfinityProcessor>();
    const double startup=juce::Time::getMillisecondCounterHiRes()-start;
    int scenarios=0,aliasCases=0;double worstRatio=0,maxLowShift=0;
    for(int wave=0;wave<52;++wave){if(wave==30)continue;
        for(float scan:{0.f,.375f,1.f}){
            // Base saw/pulse/sine keep their existing analytic/BLEP paths.
            if(wave<3&&scan==0)continue;
            const auto raw=measure(wave,scan,false,fundamental),clean=measure(wave,scan,true,fundamental);
            if(wave<37&&raw.alias>1.e-5){const double ratio=clean.alias/raw.alias;worstRatio=std::max(worstRatio,ratio);need(ratio<.65,"Clean VCO fails to reduce non-harmonic foldback");++aliasCases;}
            const auto lowRaw=measure(wave,scan,false,1),lowClean=measure(wave,scan,true,1);
            if(lowRaw.fundamentalAmplitude>1.e-5){const double shift=20*std::log10(lowClean.fundamentalAmplitude/lowRaw.fundamentalAmplitude);maxLowShift=std::max(maxLowShift,std::abs(shift));need(std::abs(shift)<.01,"Clean VCO weakens bass fundamental");}
            need(std::abs(clean.dc)<1.e-5,"Clean VCO introduces DC");
            for(double rate:{-.5,.5,.8})need(SpaceInfinityProcessor::oscillatorFrameSample(.31,wave,scan,rate,true)==0,"beyond-Nyquist oscillator is not muted");
            ++scenarios;
        }
    }
    need(aliasCases>=20,"insufficient alias comparison coverage");
    customTests(*synth);
    scanTests(*synth);
    std::cout<<"Waveform/scan scenarios "<<scenarios<<"; alias comparisons "<<aliasCases
             <<"; worst cleaned/raw alias-energy ratio "<<worstRatio
             <<"; max low-fundamental shift dB "<<maxLowShift
             <<"; cold processor construction ms "<<startup<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

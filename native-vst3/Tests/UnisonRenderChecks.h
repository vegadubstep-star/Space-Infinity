#pragma once
#include "../Source/PluginProcessor.h"
#include <chrono>
#include <future>
#include <stdexcept>
#include <thread>
namespace unisonchecks {
inline void checkSustainedSaves(SpaceInfinityProcessor& processor,const juce::File& directory) {
    if(directory.createDirectory().failed())throw std::runtime_error("Cannot prepare sustained-note test.");
    const auto file=directory.getChildFile("Long sample.wav");
    {
        auto stream=file.createOutputStream();
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer(
            stream?format.createWriterFor(stream.get(),48000,1,24,{},0):nullptr);
        if(!writer)throw std::runtime_error("Cannot create sustained-note WAV.");
        stream.release();
        const std::array<float,4096> silence{};
        const float* channels[]{silence.data()};
        for(int block=0;block<256;++block)
            if(!writer->writeFromFloatArrays(channels,1,int(silence.size())))
                throw std::runtime_error("Cannot write sustained-note WAV.");
    }
    if(processor.importSample(file,false).failed())throw std::runtime_error("Cannot import sustained-note WAV.");
    const auto set=[&](const char* id,float value){
        auto* parameter=processor.state.getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    set("source",0);set("wave",30);set("osc2Wave",31);set("osc1Unison",16);set("osc2Unison",16);
    set("osc1Detune",.42f);set("osc2Detune",.34f);set("routeA",0);set("routeB",0);
    set("levelMatch",0);set("wavetableScan",0);set("osc2WTPos",0);
    constexpr int frames=49152;
    const auto render=[&](bool varyingSize,bool concurrentSave){
        processor.prepareToPlay(48000,512);
        std::atomic<bool> started{false};
        std::future<int> saves;
        if(concurrentSave){
            saves=std::async(std::launch::async,[&]{
                started.store(true,std::memory_order_release);
                int good=0;
                for(int pass=0;pass<5;++pass){
                    juce::MemoryBlock saved;
                    processor.getStateInformation(saved);
                    if(saved.getSize()>4000000)++good;
                }
                return good;
            });
            while(!started.load(std::memory_order_acquire))std::this_thread::yield();
        }
        std::vector<float> output;
        output.reserve(frames*2);
        const int sizes[]{64,257,128,511};
        for(int position=0,block=0;position<frames;++block){
            const int size=std::min(frames-position,varyingSize?sizes[block%4]:128);
            juce::AudioBuffer<float> audio(2,size);
            juce::MidiBuffer midi;
            if(position==0)for(int note:{48,55,60,64})midi.addEvent(juce::MidiMessage::noteOn(1,note,.7f),0);
            processor.processBlock(audio,midi);
            for(int i=0;i<size;++i)for(int channel=0;channel<2;++channel)
                output.push_back(audio.getSample(channel,i));
            position+=size;
        }
        if(concurrentSave&&saves.get()!=5)throw std::runtime_error("Embedded sample was lost when saving.");
        return output;
    };
    const auto reference=render(false,false);
    for(const auto& output:{render(true,false),render(false,true)}){
        float delta=0;
        for(size_t i=0;i<reference.size();++i){
            if(!std::isfinite(output[i]))throw std::runtime_error("Non-finite sustained note.");
            delta=std::max(delta,std::abs(output[i]-reference[i]));
        }
        if(delta>2.e-5f)throw std::runtime_error("A buffer change or project save altered a held note.");
    }
    std::cout<<"Sustained custom wavetable chord stayed continuous across buffer sizes and five project saves.\n";
}
inline void checkLiveUnison(SpaceInfinityProcessor& processor) {
    const auto set=[&](const char* id,float value){
        auto* parameter=processor.state.getParameter(id);
        if(!parameter)throw std::runtime_error(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    constexpr int blockSize=128,blocks=128;
    for(int wave:{0,30}) {
        std::array<std::vector<float>,2> outputs;
        std::vector<double> callbackTimes;
        for(int fast=0;fast<2;++fast){
            set("wave",float(wave));set("osc2Wave",float(wave+1));
            set("wavetableScan",wave==0?0.f:.37f);set("osc2WTPos",wave==0?0.f:.21f);
            set("osc1Unison",7);set("osc2Unison",7);set("osc1Detune",.2f);set("osc2Detune",.2f);
            set("osc1Width",.65f);set("osc2Width",.65f);
            processor.useSharedUnisonReadsForTesting(fast!=0);
            processor.prepareToPlay(48000,blockSize);
            juce::AudioBuffer<float> audio(2,blockSize);
            juce::MidiBuffer midi;
            auto& output=outputs[size_t(fast)];
            output.reserve(blocks*blockSize*2);
            for(int block=0;block<blocks;++block){
                midi.clear();
                if(block==0)for(int note:{48,51,55,58,60,63,67,70})
                    midi.addEvent(juce::MidiMessage::noteOn(1,note,.7f),0);
                if(block==12||block==28||block==72||block==104){
                    const float count=block==12?8.f:block==28?16.f:block==72?12.f:7.f;
                    set("osc1Unison",count);set("osc2Unison",count);
                }
                if(block>=16){
                    const float amount=float((block-16)%40)/39;
                    set("osc1Detune",amount);set("osc2Detune",1-amount);
                }
                const auto start=std::chrono::steady_clock::now();
                processor.processBlock(audio,midi);
                if(fast&&block>=28&&block<72)
                    callbackTimes.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
                for(int frame=0;frame<blockSize;++frame)for(int ch=0;ch<2;++ch){
                    const float sample=audio.getSample(ch,frame);
                    if(!std::isfinite(sample)||std::abs(sample)>1.f)
                        throw std::runtime_error("invalid sample during live unison changes");
                    output.push_back(sample);
                }
            }
        }
        float peak=0,delta=0;
        for(size_t i=0;i<outputs[0].size();++i){
            peak=std::max(peak,std::abs(outputs[1][i]));
            delta=std::max(delta,std::abs(outputs[0][i]-outputs[1][i]));
        }
        if(peak<.001f||delta>8.e-6f)
            throw std::runtime_error("live unison changes broke fast-path audio parity");
        std::sort(callbackTimes.begin(),callbackTimes.end());
        std::cout<<"Live unison "<<(wave==0?"saw":"custom table")
                 <<": 8 held notes, 7 to 16 taps per oscillator, detune swept, max delta "<<delta
                 <<", 16-tap p95 "<<callbackTimes[(callbackTimes.size()*95-1)/100]<<" ms\n";
    }
}
inline void checkPreparedLfo(){
    for(int points:{2,5,33})for(int direction:{0,1,2})
    for(float smooth:{0.f,12.f,90.f})for(double sr:{44100.,48000.,192000.}){
        studio::EditableCurve curve;
        curve.count=points;
        for(int i=0;i<points;++i){
            curve.x[size_t(i)]=float(i)/float(points-1);
            curve.y[size_t(i)]=float((i*7)%11)/10.f;
            curve.bend[size_t(i)]=float(i%5-2)/2.f;
        }
        studio::LfoTiming timing{.17f,.003f,.025f,smooth,direction};
        studio::PreparedLfo prepared;prepared.prepare(curve,timing,sr);
        float oldMemory=0,newMemory=0;
        for(int i=0;i<8192;++i){
            const double phase=std::fmod(double(i)*.00173,direction==2?2.:1.);
            const auto old=timing.output(curve,phase,i/sr,sr,oldMemory);
            const auto next=prepared.output(curve,timing,phase,i/sr,newMemory);
            if(!std::isfinite(next)||std::abs(old-next)>2.e-6f)
                throw std::runtime_error("Prepared LFO changed the original audio-rate modulation");
        }
    }
    std::cout<<"Prepared LFO parity: curve lengths, direction, bend, rise, delay, smoothing and sample rates\n";
}
inline int run(){try{
 checkPreparedLfo();
 const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Unison-CPU",{});
 struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
 auto p=std::make_unique<SpaceInfinityProcessor>(folder);p->loadPreset(0);
 const auto set=[&](const char* id,float value){auto* q=p->state.getParameter(id);if(!q)throw std::runtime_error(id);q->setValueNotifyingHost(q->convertTo0to1(value));};
 for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","analogueLabEnabled","soundLife","noiseLevel","subEnabled"})set(id,0);
 set("engineMode",1);set("cleanVCO",1);set("manualUnison",1);set("modernUnison",1);set("osc1Rand",0);set("osc2Rand",0);set("osc1PhaseReset",1);set("osc2PhaseReset",1);set("osc2Enabled",1);set("mix",.42f);set("gain",.05f);set("ampTimed",1);set("ampSustain",1);set("attack",.001f);set("cutoff",12000);set("filterEnvAmount",0);set("filterVelocity",0);set("ampVelocity",0);
 for(int wave:{0,6,30,37})for(int count:{1,4,8,16}){
  set("wave",float(wave));set("osc2Wave",float(wave+1));set("wavetableScan",.42f);set("osc2WTPos",.23f);set("independentWTPos",1);set("osc1Unison",float(count));set("osc2Unison",float(count));set("osc1Warp",0);set("osc2Warp",0);juce::MemoryBlock state;p->getStateInformation(state);
  std::array<std::vector<float>,2> outputs;std::array<double,2> seconds{};
  for(int cached=0;cached<2;++cached){p->setStateInformation(state.getData(),int(state.getSize()));p->useSharedUnisonReadsForTesting(cached!=0);p->prepareToPlay(48000,128);outputs[size_t(cached)].reserve(32768);
   for(int block=0;block<128;++block){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(!block)for(int note:{48,55,60,64})midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);auto before=std::chrono::steady_clock::now();p->processBlock(audio,midi);seconds[size_t(cached)]+=std::chrono::duration<double>(std::chrono::steady_clock::now()-before).count();for(int ch=0;ch<2;++ch)for(int n=0;n<128;++n)outputs[size_t(cached)].push_back(audio.getSample(ch,n));}}
  float error=0;double difference=0,energy=0;for(size_t i=0;i<outputs[0].size();++i){error=std::max(error,std::abs(outputs[0][i]-outputs[1][i]));difference+=std::pow(double(outputs[0][i])-outputs[1][i],2);energy+=std::pow(double(outputs[0][i]),2);}
  if(error>4e-6f||difference/std::max(1e-20,energy)>1e-8)throw std::runtime_error("shared unison bandwidth changes audible output");
  std::cout<<"wave="<<wave<<" voices="<<count<<" original_seconds="<<seconds[0]<<" cached_seconds="<<seconds[1]<<" max_sample_delta="<<error<<std::endl;
 }
 checkLiveUnison(*p);
 checkSustainedSaves(*p,folder);
 std::cout<<"Unison cache: 1/4/8/16 voices, two oscillators and four-note chords retain 4x quality; scanned/basic/physical/custom tables verified\n";return 0;
 }catch(const std::exception& e){std::cerr<<"Unison cache: "<<e.what()<<'\n';return 141;}}
}

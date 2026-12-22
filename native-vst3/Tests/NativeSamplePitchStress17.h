// Native paired diagnostic; no default sound-engine changes.
// Attach as a separate smoke command on the next source candidate. Do not
// change the 54 existing stress renders or their input fixtures.
#pragma once
#include "../Source/PluginProcessor.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <numeric>
#include <stdexcept>
#include <vector>
namespace samplePitch17 {
inline int run(const juce::File& output){
 try {
    auto tmp=juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getNonexistentChildFile("Infinity-sample-pitch-17",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{tmp};
    if(tmp.createDirectory().failed()||output.createDirectory().failed())throw std::runtime_error("fixture folder");
    constexpr int sourceRate=48000;
    constexpr double pi=3.14159265358979323846;
    std::array<juce::File,3> files;
    const auto writeFixture=[&](int kind){
        const int length=sourceRate*(kind==0?1:2)/10; // .1 or .2 s
        auto file=tmp.getChildFile("source-"+juce::String(kind)+".wav");
        juce::AudioBuffer<float> x(2,length);
        for(int i=0;i<length;++i){
            const double t=double(i)/sourceRate,p=double(i)/length;
            float l,r;
            if(kind==0){ // true periodic smooth 110Hz/130Hz integral cycles;
                l=float(.36*std::sin(2*pi*11*p));r=float(.32*std::sin(2*pi*13*p+.4));
            }else if(kind==1){ // unaligned stereo slow pitched source
                l=float(.18*std::sin(2*pi*73*t)+.33*(2*p-1));
                r=float(.15*std::sin(2*pi*109*t+.3)-.25*(2*p-1));
            }else{ // chirped source with real, bounded sharp transient
                const double transient=std::exp(-t*90)*std::sin(2*pi*840*t);
                l=float(.22*std::sin(2*pi*(173*t+870*t*t))+.13*std::cos(2*pi*53*t)+.13*(2*p-1)+.12*transient);
                r=float(.19*std::sin(2*pi*(237*t+410*t*t)+.5)+.14*std::cos(2*pi*91*t)-.12*(2*p-1)-.10*transient);
            }
            x.setSample(0,i,l);x.setSample(1,i,r);
        }
        auto stream=file.createOutputStream();juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),sourceRate,2,24,{},0));if(writer)stream.release();}
        if(!writer||!writer->writeFromAudioSampleBuffer(x,0,length))throw std::runtime_error("write fixture");
        writer.reset();
        files[size_t(kind)]=file;
        if(!file.copyFileTo(output.getChildFile(file.getFileName())))throw std::runtime_error("archive fixture");
    };
    for(int k=0;k<3;++k)writeFixture(k);
    std::ofstream csv(output.getChildFile("native-sample-pitch.csv").getFullPathName().toStdString());
    if(!csv)throw std::runtime_error("native sample report");
    csv<<std::setprecision(12)<<"case,mode,trial,rate,block,fixture,octave,reverse,scenario,notes,callbacks,mean_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms,deadline_ms,misses,peak,rms,correlation,max_step,max_accel,peak_active,peak_released,final_active,new_calls,new_bytes,delete_calls,wide_seam_frames\n";
    struct Case{int rate,block,kind,octave,scenario,notes;bool reverse;};
    std::vector<Case> cases;
    for(int rate:{44100,48000,96000})for(int kind:{0,1,2})for(int octave:{0,1,2,3})for(bool reverse:{false,true})
        cases.push_back({rate,rate==44100?64:rate==96000?256:128,kind,octave,0,1,reverse});
    for(int kind:{1,2})for(bool reverse:{false,true})for(int scenario:{1,2,3,4})
        cases.push_back({48000,128,kind,3,scenario,scenario==3?8:scenario==4?4:1,reverse});
    const int chord[]{60,63,67,71,48,52,55,58};
    for(size_t index=0;index<cases.size();++index){
        const auto c=cases[index];
        // Baseline and research candidate for every fixture. Repeat the
        // full ABBA order for the worst pitch/trim/direction/synth layer cases.
        const bool repeat=c.rate==48000&&c.octave==3&&c.kind!=0&&
            (c.scenario==0||c.scenario==2||c.scenario==4);
        const int modeOrder[]{0,1,1,0};
        for(int trial=0;trial<(repeat?4:2);++trial){
        const int mode=modeOrder[trial];
        auto p=std::make_unique<SpaceInfinityProcessor>(tmp,false);
        const auto set=[&](const juce::String& id,float value){auto* par=p->state.getParameter(id);
            if(!par)throw std::runtime_error("missing sample stress parameter "+id.toStdString());
            par->setValueNotifyingHost(par->convertTo0to1(value));};
        const auto result=p->importSample(files[size_t(c.kind)],true);
        if(result.failed())throw std::runtime_error("sample import: "+result.getErrorMessage().toStdString());
        p->suiteFx().reset();p->useAdaptiveReleaseBudgetForTesting(false);
        for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","eqEnabled","convolverEnabled","distEnabled","gateEnabled","pumpEnabled","noiseLevel","subEnabled","sampleCloudMix","sampleSmear","sampleDarken","sampleLoopFade","sampleSemitone","pitchEnvAmount","filterEnvAmount","drive","soundLife","lfodepth"})set(id,0);
        for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
        set("sampleStereo",1);set("sampleFidelity",1);set("sampleRoot",60);set("sampleOctave",float(c.octave));
        set("sampleLoop",c.scenario==1?0.f:1.f);set("sampleReverse",c.reverse?1.f:0.f);
        set("sampleStart",c.kind==0?0.f:.05f);set("sampleEnd",c.kind==0?1.f:.95f);
        set("declickEnabled",1);set("gain",.65f);set("sampleGain",c.notes>1?-24.f:-12.f);
        set("release",c.notes>1?.75f:.06f);set("attack",.002f);set("ampSustain",1.f);
        if(c.scenario==4){set("sampleOscEnabled",1);set("osc2Enabled",1);set("osc2Wave",1);
            set("manualUnison",1);set("modernUnison",1);set("ensembleUnison",1);set("osc2Stack",0);
            set("osc2Unison",16);set("osc2Detune",.75f);set("osc2Width",.9f);set("mix",.5f);
            if(p->state.getRawParameterValue("osc2Unison")->load()!=16.f)
                throw std::runtime_error("sample layer did not select 16 oscillator taps");
        }
        p->useEconomyOversamplingForTesting(false);p->prepareToPlay(c.rate,c.block);p->useCandidate17SampleSeamForTesting(mode!=0);
        juce::AudioBuffer<float> audio(2,c.block);juce::MidiBuffer midi;midi.ensureSize(8192);
        const int frames=c.rate*3,blocks=(frames+c.block-1)/c.block;
        const auto name="native-sample-"+juce::String(int(index))+"-m"+juce::String(mode)+"-t"+juce::String(trial);
        auto file=output.getChildFile(name+".wav");
        auto stream=file.createOutputStream();juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),c.rate,2,24,{},0));if(writer)stream.release();}
        if(!writer)throw std::runtime_error("record native render");
        std::ofstream trace(output.getChildFile(name+"-events.csv").getFullPathName().toStdString());
        trace<<"case,rate,block,fixture,octave,reverse,scenario,frame,event,active,released,callback_ms\n";
        const auto frameEvent=[&](int i,int frame){return i*c.block<=frame&&frame<(i+1)*c.block;};
        std::vector<double> times;times.reserve(blocks);rtalloc::Counts allocations;
        int misses=0,peakActive=0,peakReleased=0;std::array<int,2> counts{};
        double lsum=0,rsum=0,cross=0;float peak=0,step=0,accel=0,lastL=0,lastR=0,dL=0,dR=0;
        const auto log=[&](int frame,const char* event){trace<<index<<','<<c.rate<<','<<c.block<<','<<c.kind<<','<<c.octave<<','<<c.reverse<<','<<c.scenario<<','<<frame<<','<<event<<','<<counts[0]<<','<<counts[1]<<",\n";};
        const double deadline=1000.*c.block/c.rate;
        for(int i=0;i<blocks;++i){
            midi.clear();
            if(i==0){for(int j=0;j<c.notes;++j)midi.addEvent(juce::MidiMessage::noteOn(1,c.scenario==3?36+j:chord[j],.7f),0);log(0,"note-on");}
            if(c.scenario==2||c.scenario==4){
                if(i==c.rate/(4*c.block)){set("sampleStart",.42f);log(i*c.block,"trim");}
                if(i==c.rate/(2*c.block)){set("sampleReverse",c.reverse?0.f:1.f);log(i*c.block,"reverse");}
                if(i==3*c.rate/(4*c.block)){set("sampleStart",.05f);set("sampleEnd",.75f);log(i*c.block,"trim");}
                if(i==c.rate/c.block){set("sampleOctave",1);log(i*c.block,"octave-down");}
                if(i==5*c.rate/(4*c.block)){set("sampleOctave",3);log(i*c.block,"octave-up");}
            }
            if(c.scenario==3){for(int g=1;g<=3;++g){
                const int at=g*c.rate/8;
                if(frameEvent(i,at)){for(int j=0;j<8;++j)midi.addEvent(juce::MidiMessage::noteOn(1,36+8*g+j,.7f),at-i*c.block);log(at,"steal-pressure");}
            }}
            if(frameEvent(i,c.rate*3/2)){
                for(int j=0;j<c.notes;++j)midi.addEvent(juce::MidiMessage::noteOff(1,c.scenario==3?36+j:chord[j]),c.rate*3/2-i*c.block);
                if(c.scenario==3)for(int g=1;g<=3;++g)for(int j=0;j<8;++j)midi.addEvent(juce::MidiMessage::noteOff(1,36+8*g+j),c.rate*3/2-i*c.block);
                log(c.rate*3/2,"note-off");
            }
            const auto start=std::chrono::steady_clock::now();{rtalloc::Scope s(allocations);p->processBlock(audio,midi);}
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            times.push_back(ms);misses+=ms>deadline;counts=p->activeVoiceCountsForTesting();
            peakActive=std::max(peakActive,counts[0]);peakReleased=std::max(peakReleased,counts[1]);
            trace<<index<<','<<c.rate<<','<<c.block<<','<<c.kind<<','<<c.octave<<','<<c.reverse<<','<<c.scenario<<','<<i*c.block<<",callback,"<<counts[0]<<','<<counts[1]<<','<<ms<<'\n';
            for(int j=0;j<c.block;++j){const float l=audio.getSample(0,j),r=audio.getSample(1,j);
                if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("nonfinite native sample output");
                peak=std::max({peak,std::abs(l),std::abs(r)});
                const float a=l-lastL,b=r-lastR;step=std::max({step,std::abs(a),std::abs(b)});
                accel=std::max({accel,std::abs(a-dL),std::abs(b-dR)});
                lsum+=double(l)*l;rsum+=double(r)*r;cross+=double(l)*r;lastL=l;lastR=r;dL=a;dR=b;
            }
            if(!writer->writeFromAudioSampleBuffer(audio,0,c.block))throw std::runtime_error("native sample write");
        }
        if(peak<=1.e-6f||peak>1.02f)throw std::runtime_error("silent or unsafe native sample output");
        if(c.scenario==3&&peakActive!=24)throw std::runtime_error("steal pressure fixture did not hit 24 active note cap");
        std::sort(times.begin(),times.end());const auto pct=[&](double q){return times[size_t(std::ceil(q*times.size()))-1];};
        csv<<index<<','<<mode<<','<<trial<<','<<c.rate<<','<<c.block<<','<<c.kind<<','<<c.octave<<','<<c.reverse<<','<<c.scenario<<','<<c.notes<<','<<blocks<<','<<std::accumulate(times.begin(),times.end(),0.)/times.size();
        for(double q:{.50,.95,.99,.999,1.})csv<<','<<pct(q);
        csv<<','<<deadline<<','<<misses<<','<<peak<<','<<std::sqrt((lsum+rsum)/(2.*blocks*c.block))<<','<<cross/std::sqrt(std::max(1.e-30,lsum*rsum))<<','<<step<<','<<accel<<','<<peakActive<<','<<peakReleased<<','<<counts[0]<<','<<allocations.allocations<<','<<allocations.bytes<<','<<allocations.deallocations<<','<<p->candidate17WideSeamFramesForTesting()<<'\n';
        csv.flush();writer.reset();
        if(allocations.allocations||allocations.deallocations||allocations.bytes)
            throw std::runtime_error("sample callback allocated or deallocated");
        if(!mode&&p->candidate17WideSeamFramesForTesting()!=0)
            throw std::runtime_error("baseline research enabled unexpectedly");
        p->releaseResources();
      }
    }
    return 0; // diagnostic collection only; objective timing/audio gate separate
 }catch(const std::exception& e){std::cerr<<"C17 native sample pitch: "<<e.what()<<'\n';return 1;}
}
}

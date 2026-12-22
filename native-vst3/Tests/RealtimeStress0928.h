#pragma once
#include "../Source/PluginProcessor.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <fstream>
namespace realtime0928 {
inline int run(const juce::File& out){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-RT-0928",{});
    struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();out.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
    auto set=[&](const juce::String& id,float value){
        auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id.toStdString());
        par->setValueNotifyingHost(par->convertTo0to1(value));
    };
    const auto fixture=folder.getChildFile("sample-fixture.wav");
    {juce::AudioBuffer<float> data(2,27119);for(int i=0;i<data.getNumSamples();++i){data.setSample(0,i,.15f*std::sin(.045f*i)+.05f);data.setSample(1,i,.13f*std::sin(.041f*i)-.03f);}
     auto stream=fixture.createOutputStream();juce::WavAudioFormat fmt;std::unique_ptr<juce::AudioFormatWriter> w;
     if(stream){w.reset(fmt.createWriterFor(stream.get(),48000,2,24,{},0));if(w)stream.release();}
     if(!w||!w->writeFromAudioSampleBuffer(data,0,data.getNumSamples()))throw std::runtime_error("sample fixture");
    }
    auto setup=[&](int voices,int wave,float detune){
        p->loadPreset(0);p->suiteFx().reset();
        for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife"})set(id,0);
        for(auto id:{"osc1Enabled","osc2Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
        set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
        set("wave",float(wave));set("osc2Wave",float(wave==0?0:wave==37?3:1));
        set("osc1Unison",float(voices));set("osc2Unison",float(voices));
        set("osc1Detune",detune);set("osc2Detune",detune);set("osc1Width",.9f);set("osc2Width",.9f);
        set("osc1Pan",-.12f);set("osc2Pan",.12f);set("mix",.5f);set("gain",.15f);
        set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);set("filterEnvAmount",0);set("ampVelocity",0);
        for(int lfo=0;lfo<3;++lfo)set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),0);
    };
    std::ofstream csv(out.getChildFile("callbacks.csv").getFullPathName().toStdString());
    csv<<"rate,block,voices,notes,scenario,wave,detune,mean_ms,p95_ms,p99_ms,p999_ms,max_ms,deadline_ms,misses,callbacks,rms,peak,correlation,max_step,peak_active,peak_released,final_active,final_released\n";
    const int chord[]{48,51,55,58,60,63,67,70,36,43,72,74,75,79,82,84};
    auto measure=[&](int rate,int block,int voices,int notes,int scenario,int wave,float detune,bool audioFile){
        setup(voices,wave<0?0:wave,detune);
        p->useAdaptiveReleaseBudgetForTesting(scenario!=13);
        if(wave<0){if(p->importSample(fixture,true).failed())throw std::runtime_error("sample import");set("sampleLoop",wave==-1?1.f:0.f);set("sampleLoopFade",0);set("sampleReverse",scenario==2?1.f:0.f);set("declickEnabled",1);}
        // Supplementary tests explicitly choose one independent stress axis.
        if(wave>=0){
            if(scenario==3){set("osc1Warp",1);set("osc1WarpAmount",.4f);}
            if(scenario==4){set("osc1Warp",wave==1?3.f:2.f);set("osc1WarpAmount",.55f);}
            if(scenario==5){set("reverbEnabled",1);set("reverb",.35f);set("chorusEnabled",1);set("chorus",.3f);}
            if(scenario==6){set("attack",.16f);set("release",1.f);set("padEnvelopeRange",1);}
            if(scenario==7){set("osc2Enabled",0);set("mix",0);}
            if(scenario==8){set("osc1Enabled",0);set("mix",1);}
            if(scenario==9){set("osc1Enabled",0);set("osc2Enabled",0);set("subEnabled",1);set("subLevel",.6f);}
            if(scenario==10){set("osc1Enabled",0);set("osc2Enabled",0);set("noiseLevel",.25f);}
            if(scenario==11){set("routeA",0);set("routeB",0);}
            if(scenario==12){set("signatureVoicing",0);set("analogueCharacter",0);set("engineMode",1);}
        }
        // 4x processing quality; baseline and candidate use identical patch/MIDI.
        p->prepareToPlay(rate,block);
        juce::AudioBuffer<float> audio(2,block);
        juce::MidiBuffer midi;midi.ensureSize(4096);
        int frames=scenario==6?rate*12:audioFile?rate*3:std::max(rate/4,block*48);
        int blocks=(frames+block-1)/block;
        std::vector<double> times;times.reserve(size_t(blocks));
        double sumL=0,sumR=0,cross=0;float peak=0,maxStep=0,prevL=0,prevR=0;
        int misses=0,shift=0,peakActive=0,peakReleased=0;std::array<int,2> counts{};const double deadline=1000.*block/rate;
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(audioFile){auto file=out.getChildFile("render-"+juce::String(wave)+"-"+juce::String(notes)+"-"+juce::String(scenario)+".wav");auto stream=file.createOutputStream();juce::WavAudioFormat fmt;if(stream){writer.reset(fmt.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}if(!writer)throw std::runtime_error("WAV writer");}
        for(int i=0;i<blocks;++i){
            midi.clear();
            if(i==0)for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n],.8f),0);
            if((scenario==1||scenario==6||scenario==13)&&i>0&&(i==blocks/4||i==blocks/2||i==blocks*3/4)){
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOff(1,chord[n]+shift),0);
                shift=(shift+2)%6;
                for(int n=0;n<notes;++n)midi.addEvent(juce::MidiMessage::noteOn(1,chord[n]+shift,.8f),block/2);
            }
            if(scenario==2&&i%4==0){set("osc1Detune",float(i%32)/31.f);set("osc2Detune",1.f-float(i%32)/31.f);}
            const auto begin=std::chrono::steady_clock::now();p->processBlock(audio,midi);
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            times.push_back(ms);if(ms>deadline)++misses;
            counts=p->activeVoiceCountsForTesting();peakActive=std::max(peakActive,counts[0]);peakReleased=std::max(peakReleased,counts[1]);
            for(int n=0;n<block;++n){const float l=audio.getSample(0,n),r=audio.getSample(1,n);
                if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("nonfinite audio");
                peak=std::max({peak,std::abs(l),std::abs(r)});maxStep=std::max({maxStep,std::abs(l-prevL),std::abs(r-prevR)});
                prevL=l;prevR=r;sumL+=double(l)*l;sumR+=double(r)*r;cross+=double(l)*r;
            }
            if(writer&&!writer->writeFromAudioSampleBuffer(audio,0,block))throw std::runtime_error("WAV write");
        }
        if(peak<1.e-6f)throw std::runtime_error("silent test");
        std::sort(times.begin(),times.end());auto percentile=[&](double x){return times[size_t(std::ceil(x*times.size()))-1];};
        csv<<rate<<','<<block<<','<<voices<<','<<notes<<','<<scenario<<','<<wave<<','<<detune<<','<<std::accumulate(times.begin(),times.end(),0.)/times.size()<<','<<percentile(.95)<<','<<percentile(.99)<<','<<percentile(.999)<<','<<times.back()<<','<<deadline<<','<<misses<<','<<times.size()<<','<<std::sqrt((sumL+sumR)/(2.*blocks*block))<<','<<peak<<','<<cross/std::sqrt(std::max(1.e-30,sumL*sumR))<<','<<maxStep<<','<<peakActive<<','<<peakReleased<<','<<counts[0]<<','<<counts[1]<<'\n';csv.flush();
    };
    // Quick candidate-to-candidate diagnostic; complete matrix remains the
    // required release acceptance test, without this environment setting.
    if(std::getenv("INFINITY_RT_TARGETED")){
        for(int rate:{48000,96000})for(int block:{64,128,256}){
            for(int wave:{0,37})for(int count:{1,16})for(int notes:{1,8})
                measure(rate,block,count,notes,0,wave,.75f,false);
            for(int wave:{0,37})for(int scenario:{1,2,13})
                measure(rate,block,16,8,scenario,wave,.75f,false);
        }
        for(int wave:{0,1,37})for(int scenario:{0,1,2,3,4,5,11,12})
            measure(48000,256,16,8,scenario,wave,.75f,false);
        for(int scenario:{7,8,9,10})measure(48000,128,16,8,scenario,0,.75f,false);
        for(int wave:{0,37})measure(48000,256,16,8,6,wave,.75f,false);
        for(int wave:{0,37})for(int scenario:{0,1,2})
            measure(48000,256,16,8,scenario,wave,.75f,true);
        for(int wave:{-1,-2})for(int scenario:{0,2})
            measure(48000,256,1,1,scenario,wave,0.f,true);
        return 0;
    }
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512}){
        for(int count:{1,2,4,7,8,12,16})for(int notes:{1,4,8})for(float detune:{0.f,.75f})
            measure(rate,block,count,notes,0,0,detune,false);
        for(int wave:{0,1,37})for(int scenario:{1,2})measure(rate,block,16,8,scenario,wave,.75f,false);
    }
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512})for(int wave:{-1,-2})for(int scenario:{0,2})measure(rate,block,1,4,scenario,wave,0.f,false);
    // Selected further scenarios cover 16 MIDI notes, maximum detune, FM,
    // warp and enabled FX without multiplying the entire matrix's build cost.
    for(int rate:{44100,48000,96000})for(int block:{64,128,256,512}){
        for(int notes:{4,8,16})measure(rate,block,16,notes,0,0,1.f,false);
        for(int wave:{0,1,37})for(int scenario:{3,4,5})measure(rate,block,16,8,scenario,wave,1.f,false);
    }
    for(int rate:{44100,48000,96000})for(int block:{128,256})measure(rate,block,16,8,6,0,.75f,false);
    for(int rate:{44100,48000,96000})for(int block:{128,256})for(int wave:{0,37})measure(rate,block,16,8,13,wave,.75f,false);
    for(int voices:{1,4,8,16})for(int scenario:{7,8,9,10,11,12})measure(48000,256,voices,8,scenario,0,.75f,false);
    for(int wave:{-1,-2})for(int scenario:{0,2})measure(48000,256,1,1,scenario,wave,0.f,true);
    for(int wave:{0,37})for(int notes:{1,4,8})for(int scenario:{0,1,2})measure(48000,256,16,notes,scenario,wave,.75f,true);
    // Isolated dry single-note captures: coherent one-second analysis window
    // after the attack; output at actual host sample rates. Only native audio
    // output is captured; no external EQ or normalization.
    auto toneDir=out.getChildFile("tone");toneDir.createDirectory();
    for(int rate:{44100,48000,96000})for(int note:{45,57,69,81})for(int shape:{0,1,3})for(int mode:{0,1,2}){
        setup(1,shape,0.f);p->useAdaptiveReleaseBudgetForTesting(true);
        for(auto id:{"osc2Enabled","subEnabled","noiseLevel","sampleOscEnabled","routeA","routeB","osc1Width","osc2Width",
            "masterOctave","osc1Octave","osc1Semitone","osc1Tune","osc1DriftCents","osc2DriftCents",
            "analogueLabEnabled","bodyDensity","lowWeight","drive","filterInputDrive","presetTrim","presetReferenceGain",
            "filterEnvAmount","filterVelocity","ampVelocity","oscMelt","vibratoEnabled","motionDepth","soundLife","mix","osc1Pan","osc2Pan"})set(id,0);
        set("engineMode",mode==2?0.f:1.f);set("cleanVCO",mode==1?0.f:1.f);
        set("signatureVoicing",mode==2?.65f:0.f);set("analogueCharacter",mode==2?.35f:0.f);
        set("outputSafety",1);set("osc1Gain",0);set("gain",.1f);set("attack",.002f);set("ampSustain",1);
        constexpr int block=256;p->prepareToPlay(rate,block);
        juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(2048);
        auto file=toneDir.getChildFile("tone-"+juce::String(rate)+"-"+juce::String(note)+"-"+juce::String(shape)+"-"+juce::String(mode)+".wav");
        auto stream=file.createOutputStream();juce::WavAudioFormat fmt;std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}
        if(!writer)throw std::runtime_error("tone WAV writer");
        const int frames=rate*5/4;
        for(int start=0;start<frames;start+=block){
            midi.clear();if(start==0)midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);
            p->processBlock(audio,midi);
            const int count=std::min(block,frames-start);
            for(int n=0;n<count;++n)for(int c=0;c<2;++c)if(!std::isfinite(audio.getSample(c,n)))throw std::runtime_error("tone waveform nonfinite");
            if(!writer->writeFromAudioSampleBuffer(audio,0,count))throw std::runtime_error("tone WAV write");
        }
    }
    return 0;
 }catch(const std::exception& e){std::cerr<<"0928 stress: "<<e.what()<<'\n';return 1;}
}
}


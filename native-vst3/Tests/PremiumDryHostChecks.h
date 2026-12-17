#pragma once
#include "../Source/PluginProcessor.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

// Host-level regression: exercise the real processor rather than a mock
// oscillator. Keep timing informational: CI runners are not DAW deadlines.
namespace premiumdrychecks {
inline int run(){
    try{
        const auto need=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
        const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Premium-Dry",{});
        struct Cleanup{juce::File dir;~Cleanup(){dir.deleteRecursively();}} cleanup{dir};
        auto p=std::make_unique<SpaceInfinityProcessor>(dir,false);
        const auto set=[&](const char* id,float value){auto* a=p->state.getParameter(id);need(a!=nullptr,id);a->setValueNotifyingHost(a->convertTo0to1(value));};
        const auto setup=[&](int taps,int mode){
            p->loadPreset(0);p->suiteFx().reset();
            for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","eqEnabled","distEnabled","gateEnabled","pumpEnabled","tranceArpEnabled","patternMode","analogueLabEnabled","noiseLevel","subEnabled","lowWeight","soundLife","lfodepth","motionDepth","drive","filterInputDrive","filterEnvAmount","levelMatch","presetTrim","presetReferenceGain"})set(id,0);
            set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);set("cleanVCO",1);
            set("osc1Enabled",1);set("osc2Enabled",1);set("manualUnison",1);set("modernUnison",1);set("ensembleUnison",1);
            set("osc1PhaseReset",1);set("osc2PhaseReset",1);set("osc1Rand",0);set("osc2Rand",0);
            set("wave",0);set("osc2Wave",0);set("osc1Unison",float(taps));set("osc2Unison",float(taps));set("osc1Width",.7f);set("osc2Width",.7f);
            set("osc1Detune",.26f);set("osc2Detune",.25f);set("mix",.42f);set("osc1Warp",0);set("osc2Warp",0);set("wavetableScan",0);
            set("ampTimed",1);set("ampSustain",1);set("attack",.005f);set("release",.06f);
            set("gain",.14f);set("filterMode",float(mode));set("characterFilterMode",0);set("cutoff",6500);set("res",.3f);
            set("stereoFilterUpgrade",1);set("outputSafety",1);
            need(!p->suiteProcessing(),"A rack effect is still present in the dry test");
        };
        struct Result {double rms=0,peak=0,tail=0,cpu=0;};
        const auto render=[&](double rate,int block,const std::vector<int>& notes){
            p->prepareToPlay(rate,block);
            juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
            const int off=int(.22*rate/block),length=int(.54*rate/block);
            double energy=0,tail=0,elapsed=0;int count=0,tailCount=0;Result result;
            for(int i=0;i<length;++i){
                midi.clear();if(i==0)for(int note:notes)midi.addEvent(juce::MidiMessage::noteOn(1,note,.8f),0);
                if(i==off)for(int note:notes)midi.addEvent(juce::MidiMessage::noteOff(1,note),0);
                auto start=std::chrono::steady_clock::now();p->processBlock(audio,midi);
                elapsed+=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                for(int n=0;n<block;++n)for(int ch=0;ch<2;++ch){
                    const double x=audio.getSample(ch,n);need(std::isfinite(x),"Nonfinite dry synth audio");
                    result.peak=std::max(result.peak,std::abs(x));
                    if(i>off/3&&i<off){energy+=x*x;++count;}
                    if(i>length-5){tail+=x*x;++tailCount;}
                }
            }
            result.rms=std::sqrt(energy/std::max(1,count));result.tail=std::sqrt(tail/std::max(1,tailCount));result.cpu=elapsed/(length*block/rate);
            need(result.rms>1.e-6,"Dry note silent");need(result.peak<=1.0001,"Output safety clipping");
            need(result.tail<std::max(1.e-4,result.rms*.04),"Dry release failed to settle");
            return result;
        };
        for(double rate:{44100.,48000.,96000.}){
            const int block=rate==44100?128:256;
            for(int note:{36,60,84}){
                setup(7,1);const auto r=render(rate,block,{note});
                std::cout<<"Dry note "<<note<<" @ "<<rate<<": RMS "<<r.rms<<" peak "<<r.peak<<" tail "<<r.tail<<" CPU ratio "<<r.cpu<<"\n";
            }
            setup(16,5);const auto r=render(rate,block,{48,51,55,58,60,63,67,70});
            std::cout<<"Dry 16x2 / 8-note ZDF chord @ "<<rate<<": RMS "<<r.rms<<" peak "<<r.peak<<" CPU ratio "<<r.cpu<<"\n";
        }
        setup(7,1);
        need(p->dropModulation("INFINITY:MACRO:0","cutoff"),"Dry macro drop failed");
        const auto depth=p->modulationDepthFor("INFINITY:MACRO:0","cutoff");need(depth.isNotEmpty(),"Missing modulation depth");
        if(auto* a=p->state.getParameter(depth))a->setValueNotifyingHost(a->convertTo0to1(-.21f));
        juce::MemoryBlock saved;p->getStateInformation(saved);p->loadPreset(0);p->setStateInformation(saved.getData(),int(saved.getSize()));
        need(!p->modulationDepthFor("INFINITY:MACRO:0","cutoff").isEmpty(),"Dry project modulation not restored");
        need(std::abs(p->state.getRawParameterValue(depth)->load()+.21f)<1.e-4,"Modulation amount not restored");
        need(std::abs(p->state.getRawParameterValue("signatureVoicing")->load()-.65f)<1.e-4,"Dry voicing not restored");
        std::cout<<"PASS Premium Dry Host\n";return 0;
    }catch(const std::exception& e){std::cerr<<"Premium Dry Host: "<<e.what()<<'\n';return 145;}
}
}

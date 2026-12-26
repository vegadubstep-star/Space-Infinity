#pragma once
#include "CurrentFactoryFixture.h"
#include "RtAllocationProbe.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <cstdlib>
namespace figbugintegrated {
inline int run(){
    try {
        auto runtime=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-FigBug-core-test", {});
        struct Cleanup{juce::File f;~Cleanup(){f.deleteRecursively();}} cleanup{runtime};
        runtime.createDirectory();
        {auto installer=std::make_unique<SpaceInfinityProcessor>(runtime,false);currentfactoryfixture::install(*installer);}
        // Same existing two-oscillator processor, loaded factory pad envelopes,
        // analogue filters and Melt. Explicit basic-core overrides only.
        const char* requested=std::getenv("FIGBUG_RATE");
        std::vector<int> rates{1,2,4};if(requested){const int rate=std::atoi(requested);if(rate!=1&&rate!=2&&rate!=4)throw std::runtime_error("invalid default rate");rates={rate};}
        std::vector<int> buffers{128,256,512};
        if(requested){const char* b=std::getenv("FIGBUG_BLOCK");if(!b)throw std::runtime_error("missing chosen buffer");const int n=std::atoi(b);if(n!=128&&n!=256&&n!=512)throw std::runtime_error("invalid chosen buffer");buffers={n};}
        std::vector<int> targets{24,16};if(requested){const char* t=std::getenv("FIGBUG_TARGET_NOTES");if(!t)throw std::runtime_error("missing chosen workload");const int n=std::atoi(t);if(n!=24&&n!=16&&n!=12&&n!=8)throw std::runtime_error("invalid chosen workload");targets={n};}
        for(int targetNotes:targets){
        for(int rateMultiplier:rates){
            for(int block:buffers){
            for(const char* name:{"First Light","Open Water","Analog Stratus","Silk Foundry"}){
                const bool wet=juce::String(name)=="Silk Foundry";
                auto p=std::make_unique<SpaceInfinityProcessor>(runtime,false);
                int index=-1;const auto& entries=p->presetBank().entries();
                for(size_t i=0;i<entries.size();++i)if(entries[i].name==name){index=int(i);break;}
                if(index<0||p->loadBankPreset(index).failed())throw std::runtime_error("factory pad load");
                auto set=[&](const char* id,float value){auto* par=p->state.getParameter(id);if(!par)throw std::runtime_error(id);par->setValueNotifyingHost(par->convertTo0to1(value));};
                for(auto id:{"osc1Enabled","osc2Enabled","manualUnison","modernUnison","cleanVCO"})set(id,1);
                for(auto id:{"osc1Warp","osc2Warp","osc1WTSpread","osc2WTSpread","osc1Stack","osc2Stack","osc1UnisonMode","osc2UnisonMode","source","voiceMode","tranceArpEnabled"})set(id,0);
                set("wave",0);set("osc2Wave",juce::String(name)=="Open Water"?3:juce::String(name)=="Analog Stratus"?4:0);
                for(auto id:{"osc1Unison","osc2Unison"})set(id,8);
                for(auto id:{"osc1Width","osc2Width","osc1Detune","osc2Detune"})set(id,1);
                set("osc1Range",48);set("osc2Range",48);
                // No external FX while isolating oscillator + existing analogue
                // voice processing. Do not change filter or Melt settings.
                if(!wet){p->suiteFx().reset();
                for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","convolverEnabled","distEnabled","eqEnabled","gateEnabled","pumpEnabled","patternMode"})set(id,0);}
                constexpr int rate=48000;
                const int blocks=153600/block;
                const int change1=30720/block,change2=61440/block,releaseAt=122880/block,automationInterval=512/block;
                if(!requested){
                    p->useRateArchitectureForTesting(rateMultiplier);
                    p->useNativeEdgeQualityForTesting(false);
                    p->useCompactNativeMipForTesting(false);
                    p->useAdaptiveReleaseBudgetForTesting(false);
                    p->useFigBugBasicForTesting(true);
                }
                p->prepareToPlay(rate,block);
                if(p->rateArchitectureForTesting()!=rateMultiplier)throw std::runtime_error("candidate must run selected default rate");
                juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
                std::vector<double> times;times.reserve(blocks);
                rtalloc::Counts alloc;
                int chord[]{48,51,55,58,60,63,67,70};const int chordSize=targetNotes==8?4:targetNotes==12?6:8;int shift=0,active=0,full=0,miss=0,fullMiss=0;double energy=0;float peak=0,step=0,prevL=0,prevR=0;
                const double deadline=1000.*block/rate;
                for(int k=0;k<blocks;++k){
                    midi.clear();
                    if(k==change1||(targetNotes==24&&k==change2)||k==releaseAt)for(int i=0;i<chordSize;++i)midi.addEvent(juce::MidiMessage::noteOff(1,chord[i]+shift),0);
                    if(k==0||k==change1||(targetNotes==24&&k==change2)){
                        if(k)shift+=2;
                        for(int i=0;i<chordSize;++i)midi.addEvent(juce::MidiMessage::noteOn(1,chord[i]+shift,.8f),k?64:0);
                    }
                    if(k%automationInterval==0){const float x=.65f+.35f*std::sin(float(k*block)/128.f*.034f);set("osc1Detune",x);set("osc2Detune",1.3f-x);}
                    audio.clear();const auto start=std::chrono::steady_clock::now();
                    {rtalloc::Scope scope(alloc);p->processBlock(audio,midi);}
                    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
                    times.push_back(ms);miss+=ms>deadline;
                    int notes=p->figBugActiveNotesForTesting();active=std::max(active,notes);
                    if(notes==targetNotes){++full;fullMiss+=ms>deadline;}
                    for(int j=0;j<block;++j){
                        float l=audio.getSample(0,j),r=audio.getSample(1,j);
                        if(!std::isfinite(l)||!std::isfinite(r))throw std::runtime_error("non-finite integrated audio");
                        peak=std::max({peak,std::abs(l),std::abs(r)});
                        step=std::max({step,std::abs(l-prevL),std::abs(r-prevR)});prevL=l;prevR=r;energy+=l*l+r*r;
                    }
                }
                auto coverage=p->figBugTapSamplesForTesting();
                const auto both=p->figBugTapSamplesByOscillatorForTesting();
                std::sort(times.begin(),times.end());
                std::cout<<"FIGBUG_INTEGRATED "<<name<<" rate="<<rateMultiplier<<"x target="<<targetNotes<<" block="<<block<<" active="<<active<<" full="<<full<<" full_misses="<<fullMiss<<" source_taps="<<coverage<<" p50="<<times[times.size()/2-1]<<" p99="<<times[size_t(double(times.size())*.99)-1]<<" max="<<times.back()<<" budget="<<deadline<<" misses="<<miss<<"/"<<blocks<<" alloc="<<alloc.allocations<<" frees="<<alloc.deallocations<<" peak="<<peak<<" rms="<<std::sqrt(energy/(2.*blocks*block))<<" max_step="<<step<<std::endl;
                std::cout<<"FIGBUG_OSC_COVERAGE "<<name<<" rate="<<rateMultiplier<<"x target="<<targetNotes<<" block="<<block<<" oscA="<<both[0]<<" oscB="<<both[1]<<std::endl;
                if(!coverage||!both[0]||!both[1]||!full||active!=targetNotes||peak<1.e-6||alloc.allocations||alloc.deallocations)throw std::runtime_error("coverage, overlap, realtime allocation or audible output");
                if(requested&&(miss||fullMiss||step>0.8f))throw std::runtime_error("candidate deadline or excessive sample discontinuity");
            }
            }
        }
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<"FIGBUG_INTEGRATED_FAIL "<<e.what()<<std::endl;return 1;}
}
}

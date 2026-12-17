#pragma once
#include "../Source/PluginProcessor.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace cpuchecks {
inline int run(bool economy=false){
    try{
        const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("Infinity-CPU-Benchmark",{});
        struct Cleanup{juce::File file;~Cleanup(){file.deleteRecursively();}} cleanup{folder};
        auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
        p->useEconomyOversamplingForTesting(economy);
        auto set=[&](const juce::String& id,float value){
            auto* parameter=p->state.getParameter(id);
            if(!parameter)throw std::runtime_error(id.toStdString());
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        };
        constexpr int rate=48000,warmup=64,measured=256;
        const int chord[]{48,51,55,58,60,63,67,70};
        const char* cases[]{"idle","lead_7x2","chord_16x2","poly_lfo_chord","modern_fx_chord","release_overlap","modern_fx_idle","lush_pad","reverb_release_tail","sine_pulse_chord","dry_lead_original","dry_lead_signature","dry_chord_original","dry_chord_signature","dry_pad_original","dry_pad_signature"};
        std::cout<<"scenario,oversampling,rate,block,mean_ms,p95_ms,p99_ms,max_ms,mean_realtime_pct,deadline_misses,peak\n";
        for(int blockSize:{64,128,256,512})for(int scenario=0;scenario<int(sizeof(cases)/sizeof(cases[0]));++scenario){
            p->loadPreset(0);
            p->suiteFx().reset();
            for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","analogueLabEnabled","soundLife","noiseLevel","subEnabled"})
                set(id,0);
            set("source",0);set("voiceMode",0);set("engineMode",1);set("cleanVCO",1);
            set("manualUnison",1);set("modernUnison",1);set("osc1Rand",0);set("osc2Rand",0);
            set("osc1PhaseReset",1);set("osc2PhaseReset",1);set("osc1Enabled",1);set("osc2Enabled",1);
            set("wave",0);set("osc2Wave",0);set("wavetableScan",0);set("osc2WTPos",0);
            set("osc1Warp",0);set("osc2Warp",0);set("mix",.42f);set("gain",.04f);
            set("osc1Width",.75f);set("osc2Width",.75f);set("osc1Detune",.3f);set("osc2Detune",.3f);
            set("osc1Pan",-.25f);set("osc2Pan",.25f);
            set("ampTimed",1);set("ampSustain",1);set("attack",.001f);set("release",.8f);
            set("cutoff",12000);set("filterEnvAmount",0);set("filterVelocity",0);set("ampVelocity",0);
            set("osc1Unison",scenario<=1?7.f:16.f);set("osc2Unison",scenario<=1?7.f:16.f);
            for(int lfo=0;lfo<3;++lfo){
                set(SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),scenario==3?1.f:0.f);
                set(SpaceInfinityProcessor::lfoParameterId(lfo,"Mode"),1);
                set(SpaceInfinityProcessor::lfoParameterId(lfo,"Mono"),0);
                set(SpaceInfinityProcessor::lfoParameterId(lfo,"Smooth"),20);
            }
            if((scenario==4||scenario==6||scenario==7||scenario==8)&&!p->suiteFx().loadFactory(scenario==8?14:scenario==7?9:0))
                throw std::runtime_error("Cannot load the modern rack factory chain");
            if(scenario==7){set("attack",.16f);set("release",1.0f);}
            if(scenario==8){set("release",.08f);}
            if(scenario==9){set("wave",2);set("osc2Wave",1);}
            // Compare the same dry patches at the same parameter values.
            if(scenario>=10){
                set("engineMode",0);set("signatureVoicing",scenario%2?.65f:0.f);
                if(scenario<12){set("osc1Unison",7);set("osc2Unison",7);}
                if(scenario>=14){set("attack",.16f);set("release",1.0f);}
            }
            const bool playing=scenario!=0&&scenario!=6;
            p->prepareToPlay(rate,blockSize);
            juce::AudioBuffer<float> audio(2,blockSize);
            juce::MidiBuffer midi;midi.ensureSize(4096);
            std::vector<double> times;times.reserve(measured);
            float peak=0;int misses=0;
            const double deadline=1000.*blockSize/rate;
            for(int i=0;i<warmup+measured;++i){
                midi.clear();
                if(i==0&&playing){
                    if(scenario==1||scenario==10||scenario==11)midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),0);
                    else for(int note:chord)midi.addEvent(juce::MidiMessage::noteOn(1,note,.7f),0);
                }
                if(scenario==8&&i==warmup/2)for(int note:chord)midi.addEvent(juce::MidiMessage::noteOff(1,note),0);
                if(scenario==5&&i>0&&i%24==0){
                    for(int note:chord)midi.addEvent(juce::MidiMessage::noteOff(1,note),0);
                    for(int note:chord)midi.addEvent(juce::MidiMessage::noteOn(1,note,.7f),blockSize/2);
                }
                const auto start=std::chrono::steady_clock::now();
                p->processBlock(audio,midi);
                const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
                if(i>=warmup){times.push_back(ms);if(ms>deadline)++misses;}
                for(int ch=0;ch<2;++ch)for(int n=0;n<blockSize;++n){
                    const float value=audio.getSample(ch,n);
                    if(!std::isfinite(value))throw std::runtime_error("Non-finite engine output");
                    peak=std::max(peak,std::abs(value));
                }
            }
            if(playing&&peak<1.e-5f)throw std::runtime_error("Active benchmark produced silence");
            std::sort(times.begin(),times.end());
            const double mean=std::accumulate(times.begin(),times.end(),0.0)/times.size();
            const auto percentile=[&](int p){return times[(times.size()*size_t(p)-1)/100];};
            std::cout<<cases[scenario]<<','<<(economy?2:4)<<','<<rate<<','<<blockSize<<','<<mean<<','
                <<percentile(95)<<','<<percentile(99)<<','<<times.back()<<','<<100.*mean/deadline<<','<<misses<<','<<peak<<'\n';
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<"CPU benchmark: "<<e.what()<<'\n';return 142;}
}
}

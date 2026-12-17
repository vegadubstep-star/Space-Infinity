#pragma once
#include "../Source/PluginProcessor.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace signaturechecks {
inline int run(){
    try{
        const auto need=[](bool condition,const char* message){if(!condition)throw std::runtime_error(message);};
        const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Signature",{});
        struct Cleanup{juce::File file;~Cleanup(){file.deleteRecursively();}} cleanup{folder};
        auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
        const auto set=[&](const char* id,float value){auto* q=p->state.getParameter(id);need(q!=nullptr,id);q->setValueNotifyingHost(q->convertTo0to1(value));};
        const auto value=[&]{return p->state.getRawParameterValue("signatureVoicing")->load();};
        p->loadPreset(0);need(std::abs(value()-.65f)<1.e-4,"Init Signature setting missing");
        set("signatureVoicing",.8f);juce::MemoryBlock saved;p->getStateInformation(saved);
        set("signatureVoicing",0);p->setStateInformation(saved.getData(),int(saved.getSize()));
        need(std::abs(value()-.8f)<1.e-4,"Signature not recalled");
        auto xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));
        need(xml!=nullptr,"Cannot decode project");auto* field=xml->getChildByAttribute("id","signatureVoicing");
        need(field!=nullptr,"Signature parameter absent in saved project");xml->removeChildElement(field,true);
        juce::MemoryBlock legacy;juce::AudioProcessor::copyXmlToBinary(*xml,legacy);
        set("signatureVoicing",1);p->setStateInformation(legacy.getData(),int(legacy.getSize()));
        need(value()==0,"Legacy project inherited Signature instead of original tone");
        const auto render=[&](bool digital,float signature){
            p->loadPreset(0);p->suiteFx().reset();
            for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","analogueLabEnabled","noiseLevel","soundLife","subEnabled","analogueCharacter","lowWeight","lfodepth","vibratoEnabled","drive","filterInputDrive","levelMatch"})
                set(id,0);
            set("source",0);set("engineMode",digital?1.f:0.f);set("signatureVoicing",signature);
            set("voiceMode",0);set("cleanVCO",1);set("manualUnison",1);set("modernUnison",1);
            set("osc1PhaseReset",1);set("osc2PhaseReset",1);set("osc1Rand",0);set("osc2Rand",0);
            set("wave",0);set("osc2Wave",0);set("osc1Unison",7);set("osc2Unison",7);set("osc1Width",.7f);set("osc2Width",.7f);
            set("osc1Enabled",1);set("osc2Enabled",1);set("attack",.005f);set("release",.08f);set("ampSustain",1);
            set("gain",.14f);set("cutoff",4000);set("res",.35f);set("filterEnvAmount",0);
            constexpr int block=128,blocks=160;
            p->prepareToPlay(48000,block);juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;
            std::vector<float> result;result.reserve(2*block*blocks);
            for(int i=0;i<blocks;++i){
                midi.clear();
                if(i==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),0);
                if(i==90)midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
                p->processBlock(audio,midi);
                for(int n=0;n<block;++n)for(int ch=0;ch<2;++ch){
                    const float x=audio.getSample(ch,n);need(std::isfinite(x),"Non-finite Signature host audio");result.push_back(x);
                }
            }
            return result;
        };
        const auto original=render(false,0),signature=render(false,.65f);
        double dry=0,wet=0;
        for(size_t i=0;i<original.size();++i){dry+=double(original[i])*original[i];wet+=double(signature[i])*signature[i];}
        need(dry>1.e-10&&wet>1.e-10,"Silent Signature host comparison");
        const double match=std::sqrt(dry/wet);need(std::abs(20*std::log10(match))<3,"Signature host level mismatch");
        double residual=0;for(size_t i=0;i<original.size();++i){const double d=original[i]-match*signature[i];residual+=d*d;}
        need(residual/dry>1.e-9,"Signature path did not affect real synth");
        const auto d1=render(true,0),d2=render(true,.65f);
        double digitalDifference=0;for(size_t i=0;i<d1.size();++i)digitalDifference=std::max(digitalDifference,double(std::abs(d1[i]-d2[i])));
        need(digitalDifference<1.e-6,"Digital mode is not independent of Signature");
        std::cout<<"Signature saved/legacy recall; dry host RMS delta "<<-20*std::log10(match)
                 <<" dB, level-matched residual "<<10*std::log10(residual/dry)<<" dB; digital delta "<<digitalDifference<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"Signature host: "<<e.what()<<"\n";return 144;}
}
}

#include "../Source/PluginEditor.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}

void set(SpaceInfinityProcessor& p,const char* id,float value){
    auto* parameter=p.state.getParameter(id);
    require(parameter!=nullptr,id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

struct RenderStats {
    double minimum=1,maximum=0,side=0,mid=0;
    float peak=0;
};

RenderStats render(SpaceInfinityProcessor& p,int note,int voices,bool ensemble,bool automate=false){
    constexpr int rate=48000,block=128,window=1920;
    set(p,"ensembleUnison",ensemble?1.f:0.f);
    set(p,"osc1Unison",float(voices));
    set(p,"osc1Detune",.42f);
    p.prepareToPlay(rate,block);
    juce::AudioBuffer<float> b(2,block);
    RenderStats result;
    double sum=0;
    int measured=0;
    for(int frame=0;frame<2*rate;frame+=block){
        if(automate&&frame%4096==0){
            set(p,"osc1Detune",float((frame/4096)%13)/12.f);
            set(p,"osc1Unison",float(7+(frame/4096)%10));
        }
        juce::MidiBuffer midi;
        if(frame==0)midi.addEvent(juce::MidiMessage::noteOn(1,note,1.f),0);
        p.processBlock(b,midi);
        for(int i=0;i<block;++i){
            const float l=b.getSample(0,i),r=b.getSample(1,i);
            require(std::isfinite(l)&&std::isfinite(r),"Non-finite unison render");
            result.peak=std::max(result.peak,std::max(std::abs(l),std::abs(r)));
            if(frame+i<rate/5)continue;
            const double mid=.5*(l+r),side=.5*(l-r);
            result.mid+=mid*mid;
            result.side+=side*side;
            sum+=mid*mid;
            if(++measured==window){
                const double rms=std::sqrt(sum/window);
                result.minimum=std::min(result.minimum,rms);
                result.maximum=std::max(result.maximum,rms);
                sum=0;
                measured=0;
            }
        }
    }
    return result;
}
}

int runEnsembleUnisonSmoke(){
    try{
        const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("InfinityEnsemble",{});
        const juce::ScopeGuard cleanup{[&]{folder.deleteRecursively();}};
        auto owner=std::make_unique<SpaceInfinityProcessor>(folder,false);
        auto& p=*owner;
        p.loadPreset(0);
        require(p.state.getRawParameterValue("ensembleUnison")->load()==1.f,"Init must select Ensemble");
        for(auto id:{"osc2Enabled","subLevel","lowWeight","noiseLevel","routeA","analogueCharacter","osc1Warp","osc1Rand","ampVelocity"})
            set(p,id,0);
        for(auto id:{"manualUnison","modernUnison","osc1PhaseReset","ampTimed","osc1Enabled","ampSustain"})set(p,id,1);
        set(p,"engineMode",1);set(p,"wave",2);set(p,"osc1Range",50);
        set(p,"osc1Blend",.75f);set(p,"osc1Width",.9f);set(p,"osc1Phase",.03f);
        set(p,"attack",.025f);set(p,"gain",.19f);set(p,"presetTrim",0);
        set(p,"padEnvelopeRange",1);
        require(p.envelopeTimeScale(true)==12.f&&p.envelopeTimeScale(false)==12.f,"Both pad envelopes must support 12 seconds");
        set(p,"padEnvelopeRange",0);
        for(int notes:{45,57,69})for(int count:{2,7,8,16}){
            const auto old=render(p,notes,count,false);
            const auto now=render(p,notes,count,true);
            std::cout<<"note "<<notes<<" voices "<<count<<" old mono floor "<<old.minimum/old.maximum
                     <<" ensemble "<<now.minimum/now.maximum<<" stereo "<<now.side/(now.side+now.mid)<<" peak "<<now.peak<<std::endl;
            require(now.maximum>.001&&now.minimum>now.maximum*.19,"Ensemble mono body disappears while holding a note");
            require(now.side/(now.side+now.mid)>.0005&&now.peak<.99f,"Ensemble lost stereo width or clipped");
        }
        const auto moving=render(p,57,7,true,true);
        require(moving.peak<.99f&&moving.maximum>.001,"Automated Ensemble render clipped or went silent");
        juce::MemoryBlock saved;
        p.getStateInformation(saved);
        auto old=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));
        require(old!=nullptr,"Cannot encode legacy unison fixture");
        old->removeChildElement(old->getChildByAttribute("id","ensembleUnison"),true);
        juce::MemoryBlock legacy;
        juce::AudioProcessor::copyXmlToBinary(*old,legacy);
        p.setStateInformation(legacy.getData(),int(legacy.getSize()));
        require(p.state.getRawParameterValue("ensembleUnison")->load()==0.f,"Old sessions should recall their original unison");
        p.setStateInformation(saved.getData(),int(saved.getSize()));
        require(p.state.getRawParameterValue("ensembleUnison")->load()==1.f,"Ensemble did not round-trip");
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"Ensemble unison: "<<e.what()<<"\n";
        return 1;
    }
}

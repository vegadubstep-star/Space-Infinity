#include "../Source/PluginEditor.h"
#include "SectionPreviews.h"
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
struct Render {
    std::vector<float> samples;
    float peak=0,maxStep=0;
};
Render render(SpaceInfinityProcessor& p,int rate,int key,float weight,bool automate=false){
    set(p,"lowWeight",weight);
    constexpr int block=128;
    const int on=0,off=rate*4/5,end=rate*7/5;
    p.prepareToPlay(rate,block);
    juce::AudioBuffer<float> audio(2,block);
    Render result;
    result.samples.reserve(size_t(end));
    float previous=0;
    for(int offset=0;offset<end;offset+=block){
        const int size=std::min(block,end-offset);
        audio.setSize(2,size,false,false,true);
        juce::MidiBuffer midi;
        if(offset==on)midi.addEvent(juce::MidiMessage::noteOn(1,key,.75f),0);
        if(off>=offset&&off<offset+size)midi.addEvent(juce::MidiMessage::noteOff(1,key),off-offset);
        if(automate&&offset<=rate/3&&offset+size>rate/3)set(p,"lowWeight",1.f);
        if(automate&&offset<=rate*2/3&&offset+size>rate*2/3)set(p,"lowWeight",0.f);
        p.processBlock(audio,midi);
        for(int n=0;n<size;++n){
            const float l=audio.getSample(0,n),r=audio.getSample(1,n);
            require(std::isfinite(l)&&std::isfinite(r),"Non-finite Low Weight render");
            result.peak=std::max({result.peak,std::abs(l),std::abs(r)});
            result.maxStep=std::max(result.maxStep,std::abs(l-previous));
            previous=l;
            result.samples.push_back((l+r)*.5f);
        }
    }
    return result;
}
double tone(const Render& render,int rate,double frequency,double start=.34,double stop=.74){
    const int first=int(start*rate),last=int(stop*rate),count=last-first;
    double real=0,imaginary=0;
    for(int i=first;i<last;++i){
        const double phase=juce::MathConstants<double>::twoPi*frequency*i/rate;
        const double weight=.5-.5*std::cos(juce::MathConstants<double>::twoPi*(i-first)/count);
        const double value=render.samples[size_t(i)]*weight;
        real+=value*std::cos(phase);
        imaginary+=value*std::sin(phase);
    }
    return 4*std::hypot(real,imaginary)/count;
}
}

int runLowWeightSmoke(){
    try{
        const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("InfinityWeight","");
        const juce::ScopeGuard cleanup{[&]{folder.deleteRecursively();}};
        auto processor=std::make_unique<SpaceInfinityProcessor>(folder,false);
        auto& p=*processor;
        p.loadPreset(0);
        for(auto id:{"subLevel","noiseLevel","osc2Enabled","drive","filterInputDrive","routeA","reverbEnabled",
                     "delayEnabled","convolverEnabled","chorusEnabled","compEnabled","distEnabled","ampVelocity",
                     "analogueUpgrade","soundLife","analogueCharacter","levelMatch","presetTrim","presetReferenceGain"})
            set(p,id,0);
        set(p,"wave",2.f);
        set(p,"engineMode",1.f);
        set(p,"osc1Enabled",1.f);
        set(p,"osc1PhaseReset",1.f);
        set(p,"mix",0.f);
        set(p,"osc1Unison",1.f);
        set(p,"attack",.012f);
        set(p,"release",.45f);
        set(p,"ampSustain",1.f);
        set(p,"gain",.65f);
        for(int rate:{44100,48000,96000}){
            const auto base=render(p,rate,48,0);
            const auto weighted=render(p,rate,48,1);
            const double hz=juce::MidiMessage::getMidiNoteInHertz(48)/2;
            require(tone(base,rate,hz)<.001,"A disabled Weight must leave the octave layer silent");
            require(tone(weighted,rate,hz)>.01,"The pitch-tracked layer is too weak");
            require(tone(weighted,rate,hz,.88,1.0)>.002,"The octave layer should follow the release");
            require(weighted.peak<.95f,"Low Weight caused clipping on the test tone");
            const auto low=render(p,rate,33,0),lowWeighted=render(p,rate,33,1);
            const double lowRatio=tone(lowWeighted,rate,55)/tone(low,rate,55);
            require(lowRatio>1.40&&lowRatio<2.05,"Unexpected centred bass shelf response");
            const auto high=render(p,rate,81,0),highWeighted=render(p,rate,81,1);
            const double highRatio=tone(highWeighted,rate,880)/tone(high,rate,880);
            require(highRatio>.98&&highRatio<1.025,"The shelf changed the top end");
            const auto automated=render(p,rate,48,0,true);
            require(automated.maxStep<.018f,"Low Weight automation produced a sudden level step");
            std::cout<<rate<<" Hz: bass shelf "<<20*std::log10(lowRatio)<<" dB, octave layer "
                     <<tone(weighted,rate,hz)<<", automation step "<<automated.maxStep<<'\n';
        }
        set(p,"osc1Enabled",0.f);
        require(render(p,48000,48,1.f).peak<.0001f,"Low Weight produced notes with the synth sources disabled");
        // Sub-only tail must stay musical, rather than mute independently
        // as soon as the MIDI note ends. Also stress a boosted mixed patch.
        set(p,"subEnabled",1.f);set(p,"subLevel",1.f);set(p,"subWave",0.f);set(p,"subOctave",-1.f);set(p,"routeSub",0.f);
        for(int rate:{44100,48000,96000}){
            const auto solo=render(p,rate,48,0);
            const double hz=juce::MidiMessage::getMidiNoteInHertz(48)/2;
            require(tone(solo,rate,hz)>.018,"Sub-only oscillator lacks fundamental");
            require(tone(solo,rate,hz,.84,.98)>.003,"Sub dropped out before amp release");
            require(solo.maxStep<.045f,"Sub-only attack or release discontinuity");
            set(p,"osc1Enabled",1.f);const auto mixed=render(p,rate,48,0);set(p,"osc1Enabled",0.f);
            require(mixed.peak<.95f,"Boosted mixed sub clipped");
        }
        set(p,"subLevel",0.f);
        juce::MemoryBlock state;
        p.getStateInformation(state);
        auto xml=juce::AudioProcessor::getXmlFromBinary(state.getData(),int(state.getSize()));
        require(bool(xml),"Cannot create the legacy preset fixture");
        xml->removeChildElement(xml->getChildByAttribute("id","lowWeight"),true);
        juce::AudioProcessor::copyXmlToBinary(*xml,state);
        p.setStateInformation(state.getData(),int(state.getSize()));
        require(p.state.getRawParameterValue("lowWeight")->load()==0.f,"An old patch inherited Low Weight");
        SubPanel panel(p);
        auto* value=dynamic_cast<juce::Label*>(sectionpreviews::named(panel,"Sub octave value"));
        auto* octave=dynamic_cast<juce::Slider*>(sectionpreviews::named(panel,"Sub octave"));
        require(value&&octave,"Sub octave stepper or readout missing");
        for(const auto size:{juce::Point<int>{124,82},juce::Point<int>{178,82},juce::Point<int>{310,130}}){
            panel.setSize(size.x,size.y);
            auto* slider=sectionpreviews::named(panel,"Low Weight");
            require(slider&&panel.getLocalBounds().contains(slider->getBounds())&&!slider->getBounds().isEmpty(),
                    "Low Weight control is outside the Sub panel");
            require(panel.getLocalBounds().contains(value->getBounds())&&value->getWidth()>=18
                    &&!value->getBounds().intersects(octave->getBounds()),"Sub octave readout overlaps its stepper");
            for(int step:{-3,-2,-1,0,1,0,-1}){
                octave->setValue(step,juce::sendNotificationSync);
                require(value->isVisible()&&value->getText()==juce::String(step)
                        &&int(p.state.getRawParameterValue("subOctave")->load())==step,
                        "Sub octave readout disappeared or stopped following the stepper");
            }
            set(p,"subOctave",-2);
            require(value->getText()=="-2","Sub octave readout did not follow the recalled parameter");
        }
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"Low Weight: "<<e.what()<<'\n';
        return 1;
    }
}

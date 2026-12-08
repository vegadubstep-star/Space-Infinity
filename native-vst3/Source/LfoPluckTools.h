#pragma once
#include "PluginProcessor.h"
#include "PrecisionSlider.h"
#include "TimingReadout.h"

namespace lfopluck {
inline void put(SpaceInfinityProcessor& p,const juce::String& id,float value){if(auto* a=p.state.getParameter(id)){a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();}}
inline void shape(SpaceInfinityProcessor& p,int lfo,float attack,float decay,bool preserveCurve=false){
    const auto previous=p.lfoCurve(lfo);const bool keep=preserveCurve&&(previous.count==3||previous.count==4)&&previous.y[0]==0&&previous.y[1]==1&&previous.y[2]==0;
    const float range=keep?p.state.getRawParameterValue("lfoBendRange"+juce::String(lfo))->load():1;
    put(p,"lfoBendRange"+juce::String(lfo),range);
    attack=juce::jlimit(.0005f,.5f,attack);decay=juce::jlimit(.005f,4.f,decay);const float cycle=juce::jmax(.05f,attack+decay);
    const auto set=[&](const char* field,float value){put(p,p.lfoParameterId(lfo,field),value);};
    set("Enabled",1);set("Sync",0);set("Speed",1/cycle);set("Mode",2);set("CurveEnabled",1);
    if(!keep)for(auto field:{"Phase","Delay","Rise","Smooth","Direction","Mono","Triplet","Dotted","Host"})set(field,0);
    set("Loopback",-1);const int count=attack+decay<cycle?4:3;set("CurveCount",float(count));
    const float x[]{0,attack/cycle,(attack+decay)/cycle,1},y[]{0,1,0,0};
    for(int i=0;i<count;++i){put(p,p.lfoParameterId(lfo,"X")+juce::String(i),x[i]);put(p,p.lfoParameterId(lfo,"Y")+juce::String(i),y[i]);put(p,p.lfoParameterId(lfo,"Bend")+juce::String(i),keep&&i<previous.count?previous.bend[size_t(i)]/range:i==1?-.35f:0);}
}
inline bool times(SpaceInfinityProcessor& p,int lfo,float& attack,float& decay){
    const auto get=[&](const char* field){return p.state.getRawParameterValue(p.lfoParameterId(lfo,field))->load();};
    if(get("Mode")!=2||get("Sync")>.5f)return false;const auto c=p.lfoCurve(lfo);
    if((c.count!=3&&c.count!=4)||c.y[0]!=0||c.y[1]!=1||c.y[2]!=0||(c.count==4&&c.y[3]!=0))return false;
    const float cycle=1/get("Speed");attack=c.x[1]*cycle;decay=(c.x[2]-c.x[1])*cycle;return true;
}
inline juce::String assign(SpaceInfinityProcessor& p,int lfo,const juce::String& target,float attack,float decay){
    if(target!="noiseLevel"&&target!="subLevel")return {};
    const float previous=p.state.getRawParameterValue(target)->load();
    const auto source="INFINITY:LFO:"+juce::String(lfo);if(!p.dropModulation(source,target))return {};
    shape(p,lfo,attack,decay);put(p,target,0);if(target=="subLevel")put(p,"subEnabled",1);
    const auto depth=p.modulationDepthFor(source,target);put(p,depth,previous>0?previous:target=="subLevel"?.30f:.18f);
    for(int slot=0;slot<16;++slot)if(p.flexibleSourceTarget(lfo+3,slot)==p.flexibleTargetIndex(target))put(p,p.modulationPolarityId(lfo+3,slot),0);
    return depth;
}
}

class LfoPluckShaper final : public juce::Component {
    SpaceInfinityProcessor& p;int lfo=0;bool refreshing=false;
    PrecisionSlider attack,decay,amount;juce::Label attackLabel,decayLabel,amountLabel;
    juce::TextButton pluck{"PLUCK SHAPE"},noise{"NOISE PLUCK"},sub{"SUB PLUCK"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountBinding;juce::String destination;
    void bindAmount(){amountBinding.reset();const auto depth=destination.isEmpty()?juce::String{}:p.modulationDepthFor("INFINITY:LFO:"+juce::String(lfo),destination);amount.setEnabled(depth.isNotEmpty());if(depth.isNotEmpty()){amountBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,depth,amount);amount.setModulationAmountPrecision(destination);}amountLabel.setText(destination=="subLevel"?"SUB AMOUNT":destination=="noiseLevel"?"NOISE AMOUNT":"AMOUNT",juce::dontSendNotification);}
    void makeShape(bool preserve=false){lfopluck::shape(p,lfo,float(attack.getValue()),float(decay.getValue()),preserve);if(changed)changed();}
    void assign(const juce::String& target){if(lfopluck::assign(p,lfo,target,float(attack.getValue()),float(decay.getValue())).isNotEmpty()){destination=target;bindAmount();if(changed)changed();}}
public:
    std::function<void()> changed;
    explicit LfoPluckShaper(SpaceInfinityProcessor& processor):p(processor){
        setName("Simple LFO pluck shaper");
        auto setup=[&](PrecisionSlider& slider,juce::Label& label,const char* name,const char* id){slider.setName(name);slider.setControlProfile(id,name);slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,15);label.setText(name,juce::dontSendNotification);label.setJustificationType(juce::Justification::centred);addAndMakeVisible(slider);addAndMakeVisible(label);};
        setup(attack,attackLabel,"PLUCK ATTACK","attack");setup(decay,decayLabel,"PLUCK DECAY","ampDecay");setup(amount,amountLabel,"AMOUNT","modDepth");
        attack.setRange(.0005,.5);decay.setRange(.005,4);amount.setRange(-1,1);attack.setValue(.002);decay.setValue(.18);
        for(auto* slider:{&attack,&decay}){slider->textFromValueFunction=[](double seconds){return seconds<1?juce::String(seconds*1000,1)+" ms":juce::String(seconds,3)+" s";};slider->valueFromTextFunction=timingui::secondsFromText;slider->setTooltip("Turning this redraws a simple per-note pluck. Drag the graph for a custom shape. Shift-drag for fine adjustment.");slider->onValueChange=[this]{if(!refreshing)makeShape(true);};}
        amount.textFromValueFunction=[](double value){return juce::String(value*100,1)+"%";};amount.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};
        for(auto* button:{&pluck,&noise,&sub})addAndMakeVisible(*button);pluck.setName("Use simple LFO pluck");noise.setName("Apply LFO pluck to noise");sub.setName("Apply LFO pluck to sub");
        pluck.onClick=[this]{makeShape();};noise.onClick=[this]{assign("noiseLevel");};sub.onClick=[this]{assign("subLevel");};
        noise.setTooltip("Create a per-note noise pluck: set base Noise level to zero and route this envelope to it. Amount sets its peak level.");sub.setTooltip("Enable the sub and shape its level per note. Amount sets its peak level.");
        bindAmount();
    }
    void use(){makeShape();}
    void select(int index){lfo=juce::jlimit(0,2,index);destination.clear();for(auto target:{"noiseLevel","subLevel"})if(!p.modulationDepthFor("INFINITY:LFO:"+juce::String(lfo),target).isEmpty()){destination=target;break;}bindAmount();refresh();}
    void refresh(){float a=0,d=0;if(lfopluck::times(p,lfo,a,d)){refreshing=true;if(!attack.isMouseButtonDown())attack.setValue(a,juce::dontSendNotification);if(!decay.isMouseButtonDown())decay.setValue(d,juce::dontSendNotification);refreshing=false;}}
    void resized()override{auto r=getLocalBounds().reduced(3);for(auto pair:{std::pair<PrecisionSlider*,juce::Label*>{&attack,&attackLabel},{&decay,&decayLabel}}){auto cell=r.removeFromLeft(108);pair.second->setBounds(cell.removeFromTop(16));pair.first->setBounds(cell);}auto right=r.removeFromRight(112);amountLabel.setBounds(right.removeFromTop(16));amount.setBounds(right);const int width=r.getWidth()/3;for(auto* button:{&pluck,&noise,&sub})button->setBounds(r.removeFromLeft(width).withSizeKeepingCentre(width-6,30));}
};

#pragma once
#include "PluginProcessor.h"
#include "VisualStyle.h"
#include "PrecisionSlider.h"

class ModulationInspector final:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;juce::String destination,signature;
    juce::Label title,readout,message;juce::Viewport view;juce::Component content;
    juce::ComboBox sources;juce::TextButton add{"ADD SOURCE"};
    struct Row:juce::Component {
        juce::Label name;PrecisionSlider amount;juce::TextButton bypass{"ON"},remove{"REMOVE"},polarity{"UNI"};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> binding;std::function<void()> refreshState;
        Row(SpaceInfinityProcessor& p,const juce::String& label,const juce::String& depth,const juce::String& polar,const juce::String& destination,std::function<void()> erase){
            setSize(610,60);name.setText(label,juce::dontSendNotification);name.setFont(instrument::body(12));name.setBounds(8,1,400,20);addAndMakeVisible(name);
            amount.setSliderStyle(juce::Slider::LinearHorizontal);amount.setTextBoxStyle(juce::Slider::TextBoxRight,false,72,24);amount.setBounds(8,25,365,28);amount.setName(label+" amount");amount.setControlProfile(depth,label+" modulation depth");amount.setModulationAmountPrecision(destination);binding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,depth,amount);amount.textFromValueFunction=[](double v){return (v>0?"+":"")+juce::String(v*100,2)+"%";};amount.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};amount.setMouseDragSensitivity(400);amount.setDoubleClickReturnValue(true,0);amount.updateText();addAndMakeVisible(amount);
            bypass.setBounds(380,25,55,27);polarity.setBounds(440,25,63,27);remove.setBounds(510,25,90,27);for(auto* b:{&bypass,&polarity,&remove})addAndMakeVisible(*b);
            const auto refresh=[this,&p,depth,polar]{const bool on=p.state.getRawParameterValue(depth)->load()!=0;bypass.setButtonText(on?"ON":"OFF");bypass.setToggleState(on,juce::dontSendNotification);if(polar.isNotEmpty()){const int mode=int(p.state.getRawParameterValue(polar)->load());polarity.setButtonText(polar.startsWith("modPolarity")?(mode==0?"AUTO":mode==2?"BIPOLAR":"UNI"):(mode?"BIPOLAR":"UNI"));}};refreshState=refresh;refresh();
            bypass.onClick=[this,&p,depth,refresh]{const auto key="bypassed_"+depth;auto* parameter=p.state.getParameter(depth);float next=0;const float current=p.state.getRawParameterValue(depth)->load();if(current!=0)p.state.state.setProperty(key,current,nullptr);else next=float(p.state.state.getProperty(key,.25f));parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(next));parameter->endChangeGesture();refresh();};
            polarity.setEnabled(polar.isNotEmpty());polarity.onClick=[&p,polar,refresh]{if(auto* a=p.state.getParameter(polar)){const bool legacy=polar.startsWith("modPolarity");const float now=a->convertFrom0to1(a->getValue()),next=legacy?(now==2?1.f:2.f):(now>.5f?0.f:1.f);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(next));a->endChangeGesture();refresh();}};remove.onClick=std::move(erase);
        }
    };
    std::vector<std::unique_ptr<Row>> rows;
    juce::String sourceName(int source)const{return source==9?juce::String("AMP ENV"):source==10?p.state.state.getProperty("macroLabel3","Macro 4").toString():source<3?p.state.state.getProperty("macroLabel"+juce::String(source),"Macro "+juce::String(source+4)).toString():source<6?"LFO "+juce::String(source-2):p.macroNames()[source-6];}
    void refresh(){
        auto* parameter=p.state.getParameter(destination);if(!parameter)return;const float base=parameter->convertFrom0to1(parameter->getValue()),current=p.effectiveParameter(destination.toRawUTF8());const auto display=[&](float value){
            const auto response=controlresponse::profile(destination,parameter->getName(120),parameter->convertFrom0to1(0),parameter->convertFrom0to1(1),parameter->isDiscrete());
            if(response.curve==controlresponse::Curve::time){const float scale=(destination=="attack"||destination=="release")&&p.state.getRawParameterValue("ampLong")->load()>.5f?3.f:1.f;return controlresponse::timeText(value*scale/(response.milliseconds?1000:1));}
            if(response.curve==controlresponse::Curve::amplitude)return controlresponse::amplitudeText(value);
            if(response.curve==controlresponse::Curve::frequency)return value>=1000?juce::String(value/1000,2)+" kHz":juce::String(value,value<10?3:1)+" Hz";
            return parameter->getText(parameter->convertTo0to1(value),32)+(parameter->getLabel().isNotEmpty()?" "+parameter->getLabel():juce::String{});
        };readout.setText("Base: "+display(base)+"    Current: "+display(current),juce::dontSendNotification);
        const int target=p.flexibleTargetIndex(destination),old=p.legacyTargetIndex(destination);juce::String next;
        bool voiceLocal=false;for(int source=4;source<8;++source)for(int slot=0;slot<3;++slot)voiceLocal|=old>0&&int(p.state.getRawParameterValue(p.modulationRouteId(source,slot,false))->load())==old;
        if(voiceLocal)readout.setText("Base: "+display(base)+"    Modulation follows each note",juce::dontSendNotification);
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)if(target>=0&&p.flexibleSourceTarget(source,slot)==target)next+=juce::String(source)+":"+juce::String(slot)+";";
        for(int source=0;source<8;++source)for(int slot=0;slot<3;++slot)if(old>0&&int(p.state.getRawParameterValue(p.modulationRouteId(source,slot,false))->load())==old)next+="L"+juce::String(source)+":"+juce::String(slot)+";";
        for(auto& row:rows)if(row->refreshState)row->refreshState();if(next==signature)return;signature=next;rows.clear();
        const auto row=[this](juce::String name,juce::String depth,juce::String polarity,std::function<void()> erase){auto r=std::make_unique<Row>(p,name,depth,polarity,p.state.getParameter(destination)->getName(120),std::move(erase));content.addAndMakeVisible(*r);r->setTopLeftPosition(0,int(rows.size())*62);rows.push_back(std::move(r));};
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot)if(target>=0&&p.flexibleSourceTarget(source,slot)==target)row(sourceName(source),p.flexibleDepthId(source,slot),p.modulationPolarityId(source,slot),[this,source,slot]{p.assignFlexibleSource(source,slot,-1);});
        for(int source=0;source<8;++source)for(int slot=0;slot<3;++slot)if(old>0&&int(p.state.getRawParameterValue(p.modulationRouteId(source,slot,false))->load())==old)row(source<4?p.macroNames()[source]:source==7?juce::String("AMP ENV"):"LFO "+juce::String(source-3),p.modulationRouteId(source,slot,true),p.modulationPolarityId(source,slot,true),[this,source,slot]{auto* a=p.state.getParameter(p.modulationRouteId(source,slot,false));a->beginChangeGesture();a->setValueNotifyingHost(0);a->endChangeGesture();});
        content.setSize(610,juce::jmax(40,int(rows.size())*62));message.setText(rows.empty()?"No modulation assigned. Choose a source below or drag an LFO/macro onto the control.":"Amounts are signed. OFF retains the previous amount; REMOVE clears the assignment.",juce::dontSendNotification);
    }
    void timerCallback()override{refresh();}
public:
    ModulationInspector(SpaceInfinityProcessor& processor,juce::String id):p(processor),destination(std::move(id)),signature("initial"){
        setName("Modulation inspector");setSize(640,360);auto caption=p.state.getParameter(destination)->getName(100);if(destination.startsWith("SS_S")){caption=caption.fromFirstOccurrenceOf("_",false,false).fromFirstOccurrenceOf("_",false,false);caption="FX "+juce::String(destination.substring(4).getIntValue())+" / "+caption;}title.setText(caption,juce::dontSendNotification);title.setFont(instrument::heading(16));title.setBounds(12,5,610,26);readout.setBounds(12,32,610,25);for(auto* label:{&title,&readout,&message})addAndMakeVisible(*label);message.setFont(instrument::body(11));message.setBounds(12,282,612,32);
        addAndMakeVisible(view);view.setViewedComponent(&content,false);view.setBounds(12,62,616,216);sources.setBounds(12,320,440,28);add.setBounds(462,320,165,28);addAndMakeVisible(sources);addAndMakeVisible(add);for(int i=0;i<11;++i)sources.addItem(sourceName(i),i+1);sources.setSelectedId(4);
        add.onClick=[this]{const int s=sources.getSelectedId()-1;const auto desc=s==9?juce::String("INFINITY:ENV:0"):s==10?juce::String("INFINITY:MACRO:3"):s<3?"INFINITY:MACRO:"+juce::String(s):s<6?"INFINITY:LFO:"+juce::String(s-3):"INFINITY:PERFORMANCE:"+juce::String(s-6);if(!p.dropModulation(desc,destination))message.setText("That source has no free assignments. Remove an unused destination first.",juce::dontSendNotification);refresh();};refresh();startTimerHz(12);
    }
    ~ModulationInspector()override{stopTimer();view.setViewedComponent(nullptr,false);}
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff22272b));}
};

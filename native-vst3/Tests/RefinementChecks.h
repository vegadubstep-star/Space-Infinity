#pragma once
#include "ControlResponseChecks.h"
#include <limits>
#include "../Source/PresetPanel.h"
namespace refinementchecks {
inline void run(){
    using controlchecks::require;using controlchecks::event;
    std::cout<<"Refinement fixture processor size "<<sizeof(SpaceInfinityProcessor)<<" bytes; allocated on heap\n";
    PrecisionSlider frequency;frequency.setRange(80,16000);frequency.setControlProfile("cutoff","Filter cutoff");frequency.setValue(1000);
    for(const auto& input:juce::StringArray{"nonsense","12frogs","NaN","1e309","1.2.3 Hz","2,5,0 Hz","250 ms"})require(frequency.getValueFromText(input)==1000,"invalid frequency input changes sound");
    for(const auto& input:juce::StringArray{"2.5 kHz","2,5k","2.5e3 Hz","2.5 KHZ"})require(std::abs(frequency.getValueFromText(input)-2500)<.0001,"musical frequency entry failed");
    require(frequency.getTextFromValue(1250)=="1.250 kHz","frequency display unit is ambiguous");
    PrecisionSlider time;time.setRange(0,8);time.setControlProfile("filterAttack");time.setValue(.025);
    require(time.getValueFromText("wrong")==.025&&time.getValueFromText("100 Hz")==.025,"invalid time entry changes envelope");
    require(std::abs(time.getValueFromText("25,5 milliseconds")-.0255)<1.e-8,"decimal comma milliseconds failed");
    require(std::abs(time.getValueFromText("25 us")-.000025)<1.e-9&&std::abs(time.getValueFromText(controltext::utf8("25 \xc2\xb5s"))-.000025)<1.e-9,"microsecond entry failed");
    require(time.getValueFromText("0.5 minutes")==8,"minute input does not clamp safely");time.setValue(.00005);
    require(time.getTextFromValue(time.getValue()).contains(controltext::utf8("\xc2\xb5s"))&&std::abs(time.getValueFromText("25")-.000025)<1.e-9,"microsecond readout and unitless entry disagree");
    require(controlresponse::timeText(.9999)=="1.000 s","time unit boundary rounds into 1000 ms");time.setValue(.9999);require(time.getValueFromText("0.5")==.5,"bare entry does not follow promoted seconds display");
    PrecisionSlider legacy;legacy.setRange(0,1);legacy.setControlProfile("release");legacy.getProperties().set("mainAmpTime",true);legacy.getProperties().set("timeDisplayScale",3.0);legacy.setValue(.8);juce::SystemClipboard::copyTextToClipboard("wrong");legacy.keyPressed(juce::KeyPress('V',juce::ModifierKeys::commandModifier,0));require(legacy.getValue()==.8,"invalid paste truncates recalled legacy timing");
    PrecisionSlider rate;rate.setRange(.01,20);rate.setControlProfile("lfo1Speed");rate.setValue(2);
    require(rate.getValueFromText("250 ms")==4&&rate.getValueFromText("0 ms")==2,"LFO period entry changed or accepts zero period");
    for(const auto& id:juce::StringArray{"chorusRate","flangerRate","phaserRate"}){PrecisionSlider effectRate;effectRate.setRange(.01,10);effectRate.setControlProfile(id);require(effectRate.getValueFromText("250 ms")==4,"existing FX period entry was lost");}
    PrecisionSlider effectOutput;effectOutput.setRange(-24,24);effectOutput.setControlProfile("fxOutput1");effectOutput.textFromValueFunction=[](double v){return v<=-24?juce::String("MUTE"):juce::String(v,1)+" dB";};require(effectOutput.getValueFromText("mute")==-24,"FX output mute entry was lost");effectOutput.setValue(-24);require(effectOutput.getValueFromText("-6 dB")==-6,"FX output cannot leave mute by exact entry");
    PrecisionSlider volume;volume.setRange(0,1.2);volume.setControlProfile("gain");volume.setValue(.5);
    require(volume.getValueFromText("mute")==0&&volume.getValueFromText(controltext::utf8("\xe2\x88\x92inf dB"))==0,"mute text unsupported");
    require(volume.getValueFromText("10000 dB")<=1.2&&std::isfinite(volume.getValueFromText("10000 dB")),"gain overflow is not bounded");
    require(volume.getValueFromText("abc")==.5&&volume.getValueFromText("+inf")==.5,"malformed gain input changes sound");
    require(std::abs(volume.getValueFromText(controltext::utf8("\xe2\x88\x92" "6,0206 dB"))-.5)<.00001,"Unicode minus / comma gain entry failed");
    require(volume.getTextFromValue(.999999)=="0.00 dB","gain displays negative zero");
    juce::SystemClipboard::copyTextToClipboard("mute");volume.keyPressed(juce::KeyPress('V',juce::ModifierKeys::commandModifier,0));require(volume.getValue()==0,"clipboard cannot paste mute");
    PrecisionSlider pan;pan.setRange(-1,1);pan.setControlProfile("osc1Pan");
    require(pan.getValueFromText("centre")==0&&pan.getValueFromText("center")==0&&pan.getValueFromText("25% L")==-.25&&pan.getValueFromText("25 R")==.25,"pan position entry is ambiguous");
    require(pan.getTextFromValue(-.25)=="25.0% L"&&pan.getTextFromValue(0)=="C","pan labels disagree with position");
    PrecisionSlider root;root.setRange(0,127,1);root.setControlProfile("sampleRoot");root.setValue(60);root.textFromValueFunction=[](double v){return juce::String(int(v))+" "+juce::MidiMessage::getMidiNoteName(int(v),true,true,4);};
    require(root.getValueFromText("48 C3")==48&&root.getValueFromText(root.getTextFromValue(60))==60&&root.getValueFromText("48 C4")==60,"valid MIDI note annotations fail strict exact entry");
    PrecisionSlider cached;cached.setRange(1,20);cached.setControlProfile("compRatio");require(cached.responseProfile().curve==controlresponse::Curve::ratio,"ratio profile absent");cached.setRange(0,20);require(cached.responseProfile().curve==controlresponse::Curve::linear,"cached range does not invalidate");cached.setRange(0,20,1);require(cached.responseProfile().curve==controlresponse::Curve::stepped,"cached interval does not invalidate");
    require(std::isfinite(controlresponse::toPosition({},std::numeric_limits<double>::quiet_NaN(),0,1)),"nonfinite display position escapes guard");
    struct GestureListener:juce::Slider::Listener {int starts=0,ends=0;void sliderValueChanged(juce::Slider*)override{}void sliderDragStarted(juce::Slider*)override{++starts;}void sliderDragEnded(juce::Slider*)override{++ends;}} listener;
    frequency.setBounds(0,0,100,100);frequency.setSliderStyle(juce::Slider::RotaryVerticalDrag);frequency.addListener(&listener);
    const auto at=juce::Point<float>{50,50},end=juce::Point<float>{50,15};juce::MouseWheelDetails wheel;wheel.deltaY=.1f;
    frequency.mouseDown(event(frequency,at,at));frequency.mouseDrag(event(frequency,end,at));const auto held=frequency.getValue();frequency.mouseWheelMove(event(frequency,end,at),wheel);require(frequency.getValue()==held&&listener.starts==1,"wheel nests host gestures while dragging");
    frequency.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));std::cout<<"Escape value "<<frequency.getValue()<<" gestures "<<listener.starts<<"/"<<listener.ends<<std::endl;require(std::abs(frequency.getValue()-1000)<.00001&&listener.ends==1,"Escape does not cancel the parameter gesture");frequency.mouseUp(event(frequency,end,at));require(listener.ends==1,"physical release ends cancelled gesture twice");
    frequency.mouseDown(event(frequency,at,at));frequency.setEnabled(false);require(listener.starts==listener.ends,"disable leaves a host gesture open");const double disabledBefore=frequency.getValue();frequency.setDoubleClickReturnValue(true,3000);frequency.mouseDoubleClick(event(frequency,at,at));require(frequency.getValue()==disabledBefore,"disabled reset changes sound");frequency.setEnabled(true);
    frequency.mouseDown(event(frequency,at,at));frequency.setValue(2000);const double automated=frequency.valueToProportionOfLength(2000);frequency.mouseDrag(event(frequency,end,at));require(std::abs(frequency.valueToProportionOfLength(frequency.getValue())-automated-35./450)<.00001,"manual turn overwrites an intervening host edit");frequency.mouseUp(event(frequency,end,at));
    const auto before=frequency.valueToProportionOfLength(frequency.getValue());wheel.isReversed=true;frequency.mouseWheelMove(event(frequency,at,at),wheel);require(std::abs(frequency.valueToProportionOfLength(frequency.getValue())-before+.01*350/450)<.00001,"natural scrolling direction is wrong");wheel.isReversed=false;wheel.deltaY=std::numeric_limits<float>::quiet_NaN();const auto safe=frequency.getValue();frequency.mouseWheelMove(event(frequency,at,at),wheel);require(frequency.getValue()==safe,"nonfinite wheel changes value");frequency.removeListener(&listener);
    PrecisionSlider discrete;discrete.setRange(0,127,1);discrete.setControlProfile("testVoices");discrete.setValue(50);discrete.keyPressed(juce::KeyPress(juce::KeyPress::upKey));require(discrete.getValue()==51,"discrete arrow skips values");discrete.keyPressed(juce::KeyPress(juce::KeyPress::pageUpKey));require(discrete.getValue()==61,"discrete page increment is not ten steps");
    wheel.deltaY=.1f;const auto discreteStart=discrete.getValue();discrete.mouseWheelMove(event(discrete,at,at,true),wheel);require(discrete.getValue()==discreteStart,"fine discrete wheel skips a full step");
    for(int i=0;i<9;++i)discrete.mouseWheelMove(event(discrete,at,at,true),wheel);require(discrete.getValue()==discreteStart+1,"fine discrete wheel does not accumulate");
    discrete.setControlProfile("testVoices");wheel.deltaY=.04f;discrete.mouseWheelMove(event(discrete,at,at),wheel);wheel.deltaY=-.1f;discrete.mouseWheelMove(event(discrete,at,at),wheel);require(discrete.getValue()==discreteStart,"wheel reversal retains opposite carry");
    for(const auto& test:std::array<std::pair<juce::String,bool>,6>{{{"name:\"Dark Pad\"",true},{"type:bass",false},{"tag:airy -bright",true},{"creator:orbital",true},{"bright | dark",true},{"unknown:value",false}}})require(presetsearch::Query(test.first).matchesEntry("Dark Pad","Pads","Orbital","airy,warm")==test.second,"compiled search semantics changed");
    const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Fifty-Checks","");
    // Match host allocation and avoid exhausting Windows' default 1 MiB stack.
    {auto instance=std::make_unique<SpaceInfinityProcessor>(folder,true);auto& p=*instance;p.loadPreset(0);
        {ModSlider mod;mod.initialiseModulation(p,"drive");mod.setSliderStyle(juce::Slider::RotaryVerticalDrag);mod.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);mod.setBounds(0,0,100,100);juce::AudioProcessorValueTreeState::SliderAttachment binding(p.state,"drive",mod);
            require(p.dropModulation("INFINITY:LFO:0","drive"),"cancel fixture has no modulation route");const auto depth=p.modulationDepthFor("INFINITY:LFO:0","drive");auto* parameter=p.state.getParameter(depth);parameter->setValueNotifyingHost(parameter->convertTo0to1(.2f));mod.getProperties().set("selectedModSource","INFINITY:LFO:0");
            const auto plot=mod.getLookAndFeel().getSliderLayout(mod).sliderBounds.toFloat();const auto point=plot.getCentre()+juce::Point<float>(instrument::knobRadius(mod,plot.getWidth(),plot.getHeight())*1.13f,0),to=point.translated(0,-35);const auto base=p.state.getRawParameterValue("drive")->load();
            mod.mouseDown(event(mod,point,point));mod.mouseDrag(event(mod,to,point));require(std::abs(parameter->convertFrom0to1(parameter->getValue())-.27f)<.0001,"modulation cancel fixture never moved");mod.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));mod.mouseUp(event(mod,to,point));
            require(std::abs(parameter->convertFrom0to1(parameter->getValue())-.2f)<.0001&&p.state.getRawParameterValue("drive")->load()==base,"Escape fails to cancel amount without changing base");
            mod.setEnabled(false);mod.mouseDown(event(mod,point,point));mod.mouseDrag(event(mod,to,point));mod.mouseUp(event(mod,to,point));require(std::abs(parameter->convertFrom0to1(parameter->getValue())-.2f)<.0001,"disabled modulation target changes amount");
        }
        PresetPanel browser(p,[]{});auto* search=dynamic_cast<juce::TextEditor*>(controlchecks::named(browser,"Preset search"));auto* category=dynamic_cast<juce::ComboBox*>(controlchecks::named(browser,"Preset category"));auto* clear=dynamic_cast<juce::Button*>(controlchecks::named(browser,"Clear preset filters"));require(search&&category&&clear,"browser controls missing");
        category->setSelectedItemIndex(1,juce::sendNotificationSync);const auto selectedCategory=category->getSelectedId();search->setText("no-sound-with-this-name",false);search->onTextChange();search->onEscapeKey();search->onTextChange();require(search->getText().isEmpty()&&category->getSelectedId()==selectedCategory,"Escape destroys preset category filter");
        browser.setViewOptions(0,2);clear->onClick();auto* list=dynamic_cast<juce::ListBox*>(controlchecks::named(browser,"Preset bank"));require(list&&list->getListBoxModel()->getTooltipForRow(0).startsWith(p.presetBank().entries()[0].name),"clear does not restore saved bank order");
        search->setText("no-sound-with-this-name",false);search->onTextChange();require(controlchecks::named(browser,"Preset empty results")->isVisible(),"empty search has no explanation");require(!browser.keyPressed(juce::KeyPress(juce::KeyPress::F2Key)),"F2 edits a nonexistent result");
    }folder.deleteRecursively();
    std::cout<<"Fifty refinements: strict units, finite guards, gesture cancellation/balance, automation rebasing, wheel direction/carry, keyboard precision, search semantics and browser context passed\n";
}
}

#pragma once
#include "ControlResponse.h"
#include "ModulationPrecision.h"

// UI-only precision: physical host values and automation ranges stay intact.
class PrecisionSlider:public juce::Slider {
    bool relative=false,cancelled=false;
    double position=0,wheelCarry=0,lastApplied=0,gestureInitial=0;
    juce::Time lastWheel;
    juce::Point<float> lastScreen;
    std::optional<juce::MouseEvent> startEvent;
    juce::String controlId,controlLabel;
    mutable bool cached=false;
    mutable double cachedMin=0,cachedMax=0,cachedInterval=0;
    mutable controlresponse::Profile cachedProfile;
    double interactionMaximum()const {
        const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0));
        return bool(getProperties()["mainAmpTime"])?juce::jmin(getMaximum(),1.0/juce::jmax(1.0,scale)):getMaximum();
    }
    void finishGesture(){if(relative&&startEvent){const auto event=*startEvent;event.source.enableUnboundedMouseMovement(false);mouseUp(event);}}
public:
    PrecisionSlider(){setWantsKeyboardFocus(true);setMouseClickGrabsKeyboardFocus(false);setScrollWheelEnabled(true);setSliderSnapsToMousePosition(false);setRotaryParameters(juce::MathConstants<float>::pi*1.25f,juce::MathConstants<float>::pi*2.75f,true);}
    void setControlProfile(const juce::String& id,const juce::String& label={}) {
        controlId=id;controlLabel=label;cached=false;wheelCarry=0;setTitle(label);setDescription("Enter: exact value. Arrows: adjust. Shift: fine adjustment. Ctrl/Cmd-C/V: copy/paste. Delete: reset. Escape: cancel drag.");
        getProperties().set("controlProfileId",id);getProperties().set("controlProfileLabel",label);
    }
    void setModulationAmountPrecision(const juce::String& destination){getProperties().set("modulationAmountTarget",destination);}
    controlresponse::Profile responseProfile()const {
        if(!cached||cachedMin!=getMinimum()||cachedMax!=getMaximum()||cachedInterval!=getInterval()){
            cachedMin=getMinimum();cachedMax=getMaximum();cachedInterval=getInterval();
            cachedProfile=controlresponse::profile(controlId,controlLabel,cachedMin,cachedMax,cachedInterval>=1);cached=true;
        }
        auto result=cachedProfile;if(getProperties().contains("modulationAmountTarget")){result.curve=controlresponse::Curve::bipolar;result.pixels=modulationui::pixels(getProperties()["modulationAmountTarget"].toString());}return result;
    }
    void setSliderStyle(SliderStyle style){juce::Slider::setSliderStyle(style==RotaryHorizontalVerticalDrag?RotaryVerticalDrag:style);}
    double valueToProportionOfLength(double value)override {if(controlId.isEmpty()||controlId=="pitchBend")return juce::Slider::valueToProportionOfLength(value);return controlresponse::toPosition(responseProfile(),value,getMinimum(),interactionMaximum());}
    double proportionOfLengthToValue(double t)override {if(controlId.isEmpty()||controlId=="pitchBend")return juce::Slider::proportionOfLengthToValue(t);return controlresponse::fromPosition(responseProfile(),t,getMinimum(),interactionMaximum());}
    juce::String getTextFromValue(double value)override {
        if(controlId=="compRatio"||controlId=="compBelow"||controlId.endsWith("Ratio"))return juce::String(value,2)+":1";
        const auto p=responseProfile();
        if(!controlId.isEmpty()&&p.curve==controlresponse::Curve::time){if(bool(getProperties()["derivedTimeReadout"])&&textFromValueFunction)return textFromValueFunction(value);const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0));return controlresponse::timeText(value*scale/(p.milliseconds?1000:1));}
        if(p.curve==controlresponse::Curve::amplitude)return controlresponse::amplitudeText(value);
        if(p.curve==controlresponse::Curve::frequency)return controltext::frequencyText(value);
        if(p.pan&&getMinimum()<0&&getMaximum()>0){if(std::abs(value)<.000001)return "C";return juce::String(std::abs(value)/(value<0?-getMinimum():getMaximum())*100,1)+"% "+(value<0?"L":"R");}
        return juce::Slider::getTextFromValue(value);
    }
    double getValueFromText(const juce::String& text)override {
        if(controlId.isEmpty())return juce::Slider::getValueFromText(text);
        const auto p=responseProfile();const auto clean=controltext::normalise(text);
        if(controlId=="compRatio"||controlId=="compBelow"||controlId.endsWith("Ratio")){
            const int colon=clean.indexOfChar(':');
            if(colon>=0){const auto a=controltext::parse(clean.substring(0,colon)),b=controltext::parse(clean.substring(colon+1));if(!a||!b||a->unit.isNotEmpty()||b->unit.isNotEmpty()||a->value<=0||b->value<=0)return getValue();return clampEditedValue(a->value/b->value);}
            const auto n=controltext::parse(clean);return n&&n->unit.isEmpty()?clampEditedValue(n->value):getValue();
        }
        if(p.pan&&getMinimum()<0&&getMaximum()>0){
            if(clean.equalsIgnoreCase("C")||clean.equalsIgnoreCase("centre")||clean.equalsIgnoreCase("center"))return 0;
            auto pan=clean.toLowerCase();const bool left=pan.endsWithChar('l'),right=pan.endsWithChar('r');
            const auto percent=controltext::parse(pan);if(percent&&percent->unit=="%")return clampEditedValue(percent->value/100*(percent->value<0?-getMinimum():getMaximum()));
            if(left||right){pan=pan.dropLastCharacters(1).trim();const auto n=controltext::parse(pan);if(!n||(n->unit.isNotEmpty()&&n->unit!="%"))return getValue();return clampEditedValue(std::abs(n->value)/100*(left?getMinimum():getMaximum()));}
        }
        if(p.curve==controlresponse::Curve::time){
            const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0)),unit=p.milliseconds?1000:1;
            const auto value=controltext::seconds(clean,getValue()*scale/unit);return value?clampEditedValue(*value*unit/scale):getValue();
        }
        if(p.curve==controlresponse::Curve::frequency){
            if(controlId=="lforate"||controlId=="chorusRate"||controlId=="flangerRate"||controlId=="phaserRate"||(controlId.startsWith("lfo")&&controlId.endsWith("Speed"))){const auto n=controltext::parse(clean);if(n&&n->unit.isNotEmpty()&&n->unit!="hz"&&n->unit!="khz"&&n->unit!="k"){const auto period=controltext::seconds(clean,1);return period&&*period>0?clampEditedValue(1/ *period):getValue();}}
            const auto value=controltext::frequency(clean);return value?clampEditedValue(*value):getValue();
        }
        if(p.curve==controlresponse::Curve::amplitude){
            if(controltext::mute(clean))return 0;
            const auto n=controltext::parse(clean);if(!n)return getValue();
            if(n->unit=="%")return clampEditedValue(n->value/100);
            if(n->unit.isNotEmpty()&&n->unit!="db")return getValue();
            const double ceiling=20*std::log10(juce::jmax(1.e-30,getMaximum()));return clampEditedValue(std::pow(10.0,juce::jmin(n->value,ceiling)/20));
        }
        if(controlId.startsWith("fxOutput")){
            if(controltext::mute(clean))return getMinimum();const auto db=controltext::parse(clean);if(!db||(db->unit.isNotEmpty()&&db->unit!="db"))return getValue();return clampEditedValue(db->value);
        }
        if(controlId=="sampleRoot"){
            const auto words=juce::StringArray::fromTokens(clean," \t","");if(words.size()==2){const auto note=controltext::parse(words[0]);if(note&&note->unit.isEmpty()&&note->value>=0&&note->value<=127&&note->value==std::floor(note->value)){
                const int midi=int(note->value);if(words[1].equalsIgnoreCase(juce::MidiMessage::getMidiNoteName(midi,true,true,4))||words[1].equalsIgnoreCase(juce::MidiMessage::getMidiNoteName(midi,false,true,4)))return clampEditedValue(note->value);
            }}
        }
        const auto n=controltext::parse(clean);if(!n)return getValue();
        if(n->unit.isNotEmpty()){const auto shown=controltext::parse(juce::Slider::getTextFromValue(getValue()));if(!shown||n->unit!=shown->unit)return getValue();}
        return clampEditedValue(juce::Slider::getValueFromText(clean));
    }
    double clampEditedValue(double value)const {return std::isfinite(value)?juce::jlimit(getMinimum(),interactionMaximum(),value):getValue();}
    void commitEditedValue(double value){if(!isEnabled()||value==getValue())return;if(relative){setValue(clampEditedValue(value),juce::sendNotificationSync);return;}juce::Slider::ScopedDragNotification gesture(*this);setValue(clampEditedValue(value),juce::sendNotificationSync);}
    void mouseDoubleClick(const juce::MouseEvent& e)override {if(isEnabled()&&!e.mods.isPopupMenu()&&isDoubleClickReturnEnabled())commitEditedValue(getDoubleClickReturnValue());}
    void mouseDown(const juce::MouseEvent& e)override {
        if(!isEnabled())return;cancelled=false;wheelCarry=0;relative=!e.mods.isPopupMenu()&&(isRotary()||getSliderStyle()==LinearHorizontal||getSliderStyle()==LinearVertical);
        juce::Slider::setMouseDragSensitivity(responseProfile().pixels);juce::Slider::mouseDown(e);
        lastScreen=e.eventComponent->localPointToGlobal(e.position);lastApplied=gestureInitial=getValue();position=valueToProportionOfLength(getValue());
        if(relative){startEvent.emplace(e);e.source.enableUnboundedMouseMovement(true,false);}
    }
    void mouseDrag(const juce::MouseEvent& e)override {
        if(cancelled||!isEnabled())return;if(!relative){juce::Slider::mouseDrag(e);return;}
        if(getValue()!=lastApplied)position=valueToProportionOfLength(getValue()); // rebase a host edit during a gesture
        const auto current=e.eventComponent->localPointToGlobal(e.position);const bool horizontal=!isRotary()&&getSliderStyle()==LinearHorizontal;
        const double delta=horizontal?current.x-lastScreen.x:lastScreen.y-current.y;lastScreen=current;
        const auto p=responseProfile();position=juce::jlimit(0.0,1.0,position+delta*(getProperties().contains("modulationAmountTarget")?modulationui::lowAmountScale(getProperties()["modulationAmountTarget"].toString(),float(getValue())):1.f)/(p.pixels*(e.mods.isShiftDown()?10:1)));
        double value=proportionOfLengthToValue(position);
        if(p.pan&&!e.mods.isShiftDown()&&std::abs(value-(getMinimum()+getMaximum())*.5)<.0075*(getMaximum()-getMinimum()))value=(getMinimum()+getMaximum())*.5;
        setValue(value,juce::sendNotificationSync);lastApplied=getValue();
    }
    void modifierKeysChanged(const juce::ModifierKeys& modifiers)override {if(!relative)juce::Slider::modifierKeysChanged(modifiers);}
    void mouseUp(const juce::MouseEvent& e)override {relative=false;cancelled=false;startEvent.reset();juce::Slider::mouseUp(e);}
    void enablementChanged()override {if(!isEnabled()){finishGesture();cancelled=true;}else cancelled=false;juce::Slider::enablementChanged();}
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override {
        if(!isEnabled()||relative||cancelled||wheel.deltaY==0||!std::isfinite(wheel.deltaY))return;
        const auto p=responseProfile();const double direction=wheel.isReversed?-1:1;
        const double delta=juce::jlimit(-1.0,1.0,double(wheel.deltaY))*direction;
        const double step=(e.mods.isShiftDown()?.01:.1)*delta*controlresponse::precisionStepScale(p);
        double value=proportionOfLengthToValue(juce::jlimit(0.0,1.0,valueToProportionOfLength(getValue())+step));
        if(getInterval()>=1){
            if(e.eventTime-lastWheel>juce::RelativeTime::milliseconds(500)||wheelCarry*delta<0)wheelCarry=0;
            lastWheel=e.eventTime;wheelCarry+=delta*(e.mods.isShiftDown()?1:10);const int steps=int(wheelCarry);wheelCarry-=steps;if(steps==0)return;
            value=getValue()+steps*getInterval();
        }
        if(p.pan&&!e.mods.isShiftDown()&&std::abs(value-(getMinimum()+getMaximum())*.5)<.0075*(getMaximum()-getMinimum()))value=(getMinimum()+getMaximum())*.5;
        commitEditedValue(value);
    }
    bool keyPressed(const juce::KeyPress& key)override {
        if(!isEnabled())return false;const int code=key.getKeyCode();
        if(code==juce::KeyPress::escapeKey&&relative){const double initial=gestureInitial;setValue(initial,juce::sendNotificationSync);finishGesture();cancelled=true;return true;}
        if(relative)return false;
        if(key.getModifiers().isCommandDown()){
            if(code=='C'||code=='c'){juce::SystemClipboard::copyTextToClipboard(getTextFromValue(getValue()));return true;}
            if(code=='V'||code=='v'){commitEditedValue(getValueFromText(juce::SystemClipboard::getTextFromClipboard()));return true;}
        }
        if(code==juce::KeyPress::returnKey){showTextBox();return true;}
        if((code==juce::KeyPress::backspaceKey||code==juce::KeyPress::deleteKey)&&isDoubleClickReturnEnabled()){commitEditedValue(getDoubleClickReturnValue());return true;}
        const bool negative=code==juce::KeyPress::leftKey||code==juce::KeyPress::downKey||code==juce::KeyPress::pageDownKey;
        const bool arrow=negative||code==juce::KeyPress::rightKey||code==juce::KeyPress::upKey||code==juce::KeyPress::pageUpKey;
        if(arrow||code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey){
            double value;const bool page=code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey;
            if(code==juce::KeyPress::homeKey)value=proportionOfLengthToValue(0);else if(code==juce::KeyPress::endKey)value=proportionOfLengthToValue(1);
            else if(getInterval()>=1)value=getValue()+(negative?-1:1)*getInterval()*(page?10:1);
            else{const double step=(page?.1:.01)*(key.getModifiers().isShiftDown()?.1:1)*controlresponse::precisionStepScale(responseProfile());value=proportionOfLengthToValue(juce::jlimit(0.,1.,valueToProportionOfLength(getValue())+(negative?-step:step)));}
            commitEditedValue(value);return true;
        }
        return juce::Slider::keyPressed(key);
    }
    void paint(juce::Graphics& g)override {
        juce::Slider::paint(g);if(isEnabled()&&hasKeyboardFocus(false)){
            g.setColour(juce::Colour(0xff76ceff).withAlpha(.8f));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f),3,1);
        }
    }
};

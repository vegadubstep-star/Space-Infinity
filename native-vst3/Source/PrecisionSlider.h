#pragma once
#include "ControlResponse.h"

// Screen-coordinate relative motion keeps a turn consistent when the UI is scaled.
class PrecisionSlider:public juce::Slider {
    bool relative=false;double position=0,wheelCarry=0;juce::Time lastWheel;juce::Point<float> lastScreen;
    juce::String profileId()const{return getProperties()["controlProfileId"].toString();}
    double interactionMaximum()const {
        const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0));
        return bool(getProperties()["mainAmpTime"])?juce::jmin(getMaximum(),1.0/juce::jmax(1.0,scale)):getMaximum();
    }
public:
    PrecisionSlider(){setScrollWheelEnabled(true);setSliderSnapsToMousePosition(false);setRotaryParameters(juce::MathConstants<float>::pi*1.25f,juce::MathConstants<float>::pi*2.75f,true);}
    void setControlProfile(const juce::String& id,const juce::String& label={}) {getProperties().set("controlProfileId",id);getProperties().set("controlProfileLabel",label);}
    controlresponse::Profile responseProfile()const{return controlresponse::profile(profileId(),getProperties()["controlProfileLabel"].toString(),getMinimum(),getMaximum(),getInterval()>=1);}
    void setSliderStyle(SliderStyle style){juce::Slider::setSliderStyle(style==RotaryHorizontalVerticalDrag?RotaryVerticalDrag:style);}
    double valueToProportionOfLength(double value)override {if(profileId().isEmpty()||profileId()=="pitchBend")return juce::Slider::valueToProportionOfLength(value);return controlresponse::toPosition(responseProfile(),value,getMinimum(),interactionMaximum());}
    double proportionOfLengthToValue(double t)override {if(profileId().isEmpty()||profileId()=="pitchBend")return juce::Slider::proportionOfLengthToValue(t);return controlresponse::fromPosition(responseProfile(),t,getMinimum(),interactionMaximum());}
    juce::String getTextFromValue(double value)override {
        const auto p=responseProfile();
        if(!profileId().isEmpty()&&p.curve==controlresponse::Curve::time){const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0));return controlresponse::timeText(value*scale/(p.milliseconds?1000:1));}
        if(p.curve==controlresponse::Curve::amplitude)return controlresponse::amplitudeText(value);
        return juce::Slider::getTextFromValue(value);
    }
    double getValueFromText(const juce::String& text)override {
        const auto p=responseProfile();
        if(!profileId().isEmpty()&&p.curve==controlresponse::Curve::time){const double scale=double(getProperties().getWithDefault("timeDisplayScale",1.0)),unit=p.milliseconds?1000:1;
            return juce::jlimit(getMinimum(),interactionMaximum(),controlresponse::secondsFromText(text,getValue()*scale/unit)*unit/scale);}
        if(p.curve==controlresponse::Curve::amplitude)return controlresponse::amplitudeFromText(text);
        return juce::Slider::getValueFromText(text);
    }
    double clampEditedValue(double value)const {return juce::jlimit(getMinimum(),interactionMaximum(),value);}
    void mouseDoubleClick(const juce::MouseEvent& e)override {
        if(!e.mods.isPopupMenu()&&isDoubleClickReturnEnabled()){juce::Slider::ScopedDragNotification gesture(*this);setValue(clampEditedValue(getDoubleClickReturnValue()),juce::sendNotificationSync);}
    }
    void mouseDown(const juce::MouseEvent& e)override {
        if(!isEnabled())return;relative=!e.mods.isPopupMenu()&&(isRotary()||getSliderStyle()==LinearHorizontal||getSliderStyle()==LinearVertical);
        juce::Slider::setMouseDragSensitivity(responseProfile().pixels);juce::Slider::mouseDown(e);lastScreen=e.eventComponent->localPointToGlobal(e.position);position=valueToProportionOfLength(getValue());if(relative)e.source.enableUnboundedMouseMovement(true,false);
    }
    void mouseDrag(const juce::MouseEvent& e)override {
        if(!relative){juce::Slider::mouseDrag(e);return;}
        const auto current=e.eventComponent->localPointToGlobal(e.position);const bool horizontal=!isRotary()&&getSliderStyle()==LinearHorizontal;
        const double delta=horizontal?current.x-lastScreen.x:lastScreen.y-current.y;lastScreen=current;
        const auto p=responseProfile();position=juce::jlimit(0.0,1.0,position+delta/(p.pixels*(e.mods.isShiftDown()?10:1)));
        double value=proportionOfLengthToValue(position);
        if(p.pan&&!e.mods.isShiftDown()&&std::abs(value-(getMinimum()+getMaximum())*.5)<.015*(getMaximum()-getMinimum())*.5)value=(getMinimum()+getMaximum())*.5;
        setValue(value,juce::sendNotificationSync);
    }
    void modifierKeysChanged(const juce::ModifierKeys& modifiers)override {if(!relative)juce::Slider::modifierKeysChanged(modifiers);}
    void mouseUp(const juce::MouseEvent& e)override {relative=false;juce::Slider::mouseUp(e);}
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)override {
        if(!isEnabled()||wheel.deltaY==0)return;
        const auto p=responseProfile();const double step=(e.mods.isShiftDown()?.01:.1)*juce::jlimit(-1.0,1.0,double(wheel.deltaY));
        double value=proportionOfLengthToValue(juce::jlimit(0.0,1.0,valueToProportionOfLength(getValue())+step));
        if(getInterval()>=1){if(e.eventTime-lastWheel>juce::RelativeTime::milliseconds(500))wheelCarry=0;lastWheel=e.eventTime;wheelCarry+=wheel.deltaY*10;const int steps=int(wheelCarry);wheelCarry-=steps;if(steps==0)return;value=getValue()+steps*getInterval();}
        if(p.pan&&!e.mods.isShiftDown()&&std::abs(value-(getMinimum()+getMaximum())*.5)<.015*(getMaximum()-getMinimum())*.5)value=(getMinimum()+getMaximum())*.5;
        juce::Slider::ScopedDragNotification gesture(*this);setValue(value,juce::sendNotificationSync);
    }
};

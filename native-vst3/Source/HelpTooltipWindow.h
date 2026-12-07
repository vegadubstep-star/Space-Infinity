#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class HelpTooltipWindow final:public juce::TooltipWindow {
public:
    HelpTooltipWindow(juce::Component* parent,int delay):juce::TooltipWindow(parent,delay),owner(parent){}
    static bool hintsEnabled(const juce::Component* component){
        for(auto* c=component;c;c=c->getParentComponent())if(c->getProperties().contains("infinityHelpHintsEnabled"))return bool(c->getProperties()["infinityHelpHintsEnabled"]);
        return true;
    }
    juce::String getTipFor(juce::Component& component)override{
        return hintsEnabled(&component)&&hintsEnabled(owner.getComponent())?juce::TooltipWindow::getTipFor(component):juce::String{};
    }
private:
    juce::Component::SafePointer<juce::Component> owner;
};

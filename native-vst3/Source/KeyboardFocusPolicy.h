#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <unordered_set>

// Mouse editing must not take musical keystrokes away from the DAW. Tab focus
// and explicit text entry remain available. Watch new popups/FX children too;
// applying this once to the initial editor misses dynamically created controls.
class KeyboardFocusPolicy final:private juce::ComponentListener {
public:
    explicit KeyboardFocusPolicy(juce::Component& editor){observe(editor);}
    ~KeyboardFocusPolicy()override{for(auto* component:observed)component->removeComponentListener(this);}
private:
    std::unordered_set<juce::Component*> observed;
    void observe(juce::Component& component){
        if(observed.insert(&component).second){
            component.addComponentListener(this);
            if(dynamic_cast<juce::TextEditor*>(&component)==nullptr)component.setMouseClickGrabsKeyboardFocus(false);
        }
        for(auto* child:component.getChildren())observe(*child);
    }
    void componentChildrenChanged(juce::Component& component)override{observe(component);}
    void componentBeingDeleted(juce::Component& component)override{observed.erase(&component);}
};

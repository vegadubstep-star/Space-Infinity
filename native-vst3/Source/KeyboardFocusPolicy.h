#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <unordered_set>

// Mouse editing must not take musical keystrokes away from the DAW. Tab focus
// and explicit text entry remain available. Watch new popups/FX children too;
// applying this once to the initial editor misses dynamically created controls.
class KeyboardFocusPolicy final:private juce::ComponentListener,
                                private juce::MouseListener,
                                private juce::KeyListener,
                                private juce::AsyncUpdater {
public:
    explicit KeyboardFocusPolicy(juce::Component& owner):editor(owner){
        editor.setWantsKeyboardFocus(true);
        editor.addMouseListener(this,true);
        observe(editor);
    }
    ~KeyboardFocusPolicy()override{
        cancelPendingUpdate();
        editor.removeMouseListener(this);
        for(auto* component:observed){
            component->removeKeyListener(this);
            component->removeComponentListener(this);
        }
    }
    void restorePlaybackFocus(){triggerAsyncUpdate();}
private:
    juce::Component& editor;
    std::unordered_set<juce::Component*> observed;
    void observe(juce::Component& component){
        if(observed.insert(&component).second){
            component.addComponentListener(this);
            if(dynamic_cast<juce::TextEditor*>(&component)==nullptr)component.setMouseClickGrabsKeyboardFocus(false);
            else if(dynamic_cast<juce::Label*>(component.getParentComponent())!=nullptr)
                component.addKeyListener(this);
        }
        for(auto* child:component.getChildren())observe(*child);
    }
    void componentChildrenChanged(juce::Component& component)override{observe(component);}
    void componentBeingDeleted(juce::Component& component)override{observed.erase(&component);}
    void mouseUp(const juce::MouseEvent& event)override{
        if(event.mods.isPopupMenu())return;
        if(dynamic_cast<juce::TextEditor*>(event.eventComponent)!=nullptr)return;
        if(auto* label=dynamic_cast<juce::Label*>(event.eventComponent))
            if(label->isBeingEdited()||label->isEditableOnSingleClick()||label->isEditableOnDoubleClick())return;
        restorePlaybackFocus();
    }
    bool keyPressed(const juce::KeyPress& key,juce::Component*)override{
        const int code=key.getKeyCode();
        if(code==juce::KeyPress::returnKey||code==juce::KeyPress::escapeKey)restorePlaybackFocus();
        return false;
    }
    void handleAsyncUpdate()override{
        auto* peer=editor.getPeer();
        if(!editor.isShowing()||!peer||!peer->isFocused())return;
        auto* destination=&editor;
        if(auto* modal=juce::Component::getCurrentlyModalComponent()){
            if(!editor.isParentOf(modal)||dynamic_cast<juce::CallOutBox*>(modal)==nullptr)return;
            destination=modal;
            destination->setWantsKeyboardFocus(true);
        }
        // Unhandled key events from the editor's peer go back to the host.
        destination->grabKeyboardFocus();
    }
};

#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <unordered_set>
#include <utility>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

// Mouse editing must not take musical keystrokes away from the DAW. Tab focus
// and explicit text entry remain available. Watch new popups/FX children too;
// applying this once to the initial editor misses dynamically created controls.
class KeyboardFocusPolicy final:private juce::ComponentListener,
                                private juce::MouseListener,
                                private juce::KeyListener,
                                private juce::AsyncUpdater {
public:
    explicit KeyboardFocusPolicy(juce::Component& owner,bool preferHostTransport)
        :editor(owner),returnToNativeHost(preferHostTransport){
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
    void restorePlaybackFocus(bool finishedEditing=false){
        releaseTextFocus|=finishedEditing;
        triggerAsyncUpdate();
    }
private:
    juce::Component& editor;
    [[maybe_unused]] const bool returnToNativeHost;
    bool releaseTextFocus=false;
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
    void componentParentHierarchyChanged(juce::Component& component)override{
        if(&component==&editor&&returnToNativeHost)restorePlaybackFocus();
    }
    void componentVisibilityChanged(juce::Component& component)override{
        if(&component==&editor&&returnToNativeHost&&editor.isShowing())restorePlaybackFocus();
    }
    void componentBeingDeleted(juce::Component& component)override{observed.erase(&component);}
    void mouseUp(const juce::MouseEvent& event)override{
        if(event.mods.isPopupMenu())return;
        if(dynamic_cast<juce::TextEditor*>(event.eventComponent)!=nullptr)return;
        if(auto* label=dynamic_cast<juce::Label*>(event.eventComponent))
            if(label->isBeingEdited()||label->isEditableOnSingleClick()||label->isEditableOnDoubleClick())return;
        restorePlaybackFocus(true);
    }
    bool keyPressed(const juce::KeyPress& key,juce::Component*)override{
        const int code=key.getKeyCode();
        if(code==juce::KeyPress::returnKey||code==juce::KeyPress::escapeKey)restorePlaybackFocus();
        return false;
    }
#if JUCE_WINDOWS
    static void returnFocusToHost(juce::ComponentPeer& peer){
        const auto view=static_cast<HWND>(peer.getNativeHandle());
        if(view==nullptr||(GetWindowLongPtrW(view,GWL_STYLE)&WS_CHILD)==0)return;
        const auto host=GetParent(view);
        const auto foreground=GetForegroundWindow();
        if(host==nullptr||foreground==nullptr||GetAncestor(host,GA_ROOT)!=foreground
            ||!IsWindowVisible(host)||!IsWindowEnabled(host))return;
        const auto focused=GetFocus();
        if(focused==nullptr||focused==view||IsChild(view,focused))
            SetFocus(host);
    }
#endif
    void handleAsyncUpdate()override{
        const bool finishedEditing=std::exchange(releaseTextFocus,false);
        auto* peer=editor.getPeer();
        if(!editor.isShowing()||!peer)return;
        const auto* focused=juce::Component::getCurrentlyFocusedComponent();
        if(!finishedEditing&&dynamic_cast<const juce::TextEditor*>(focused)!=nullptr)return;
        auto* destination=&editor;
        if(auto* modal=juce::Component::getCurrentlyModalComponent()){
            if(!editor.isParentOf(modal)||dynamic_cast<juce::CallOutBox*>(modal)==nullptr)return;
            destination=modal;
        }
#if JUCE_WINDOWS
        if(returnToNativeHost){
            returnFocusToHost(*peer);
            return;
        }
#endif
        if(!peer->isFocused())return;
        destination->setWantsKeyboardFocus(true);
        destination->grabKeyboardFocus();
    }
};

#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
// The reference executable includes the untouched uploaded suite. Infinity calls
// this same capture procedure on its real embedded editor and parameter state.
template<class Rack,class Editor>
juce::Result captureSpaceStackVisuals(Rack& rack,Editor& editor,const juce::File& out,const juce::File& states={}){
    if(out.createDirectory().failed())return juce::Result::fail("Cannot create visual output directory");
    juce::MemoryBlock blank;rack.captureState(blank,true);
    auto png=[&](juce::Component& component,const juce::String& name,float scale){auto file=out.getChildFile(name+".png");file.deleteFile();auto stream=file.createOutputStream();return stream&&juce::PNGImageFormat{}.writeImageToStream(component.createComponentSnapshot(component.getLocalBounds(),true,scale),*stream);};
    for(int type=0;type<15;++type){
        const auto stem="Effect-"+juce::String(type).paddedLeft('0',2);juce::MemoryBlock state;
        if(states!=juce::File{}){if(!states.getChildFile(stem+".stack").loadFileAsData(state))return juce::Result::fail("Missing reference state: "+stem);rack.setStateInformation(state.getData(),int(state.getSize()));}
        else {rack.restore(blank.getData(),int(blank.getSize()),false,true);rack.add(type);}
        rack.prepareToPlay(48000,128);editor.timerCallback();editor.setSize(1188,720);editor.resized();editor.timerCallback();
        juce::Thread::sleep(150);editor.timerCallback();
        if(editor.rows.size()!=1)return juce::Result::fail("Expected one live module: "+stem);
        rack.getStateInformation(state);if(!out.getChildFile(stem+".stack").replaceWithData(state.getData(),state.getSize()))return juce::Result::fail("Cannot save reference state");
        for(int percent:{100,125,150,200}){const auto suffix="-"+juce::String(percent);if(!png(*editor.rows.front(),stem+suffix,percent*.01f)||!png(editor,"Rack-"+stem+suffix,percent*.01f))return juce::Result::fail("Cannot capture "+stem);}
    }
    return juce::Result::ok();
}

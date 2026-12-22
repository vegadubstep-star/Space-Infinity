#pragma once
#include "../Source/PluginProcessor.h"
#include <future>
#include <chrono>
#include <iostream>
namespace keyboardRealtime {
inline int run(){
    using namespace std::chrono_literals;
    auto p=std::make_unique<SpaceInfinityProcessor>();
    p->prepareToPlay(48000,128);
    juce::AudioBuffer<float> buffer(2,128);juce::MidiBuffer midi;midi.ensureSize(4096);
    auto callback=[&]{p->processBlock(buffer,midi);};
    auto found=[&](bool on,int note){for(const auto m:p->generatedNotes()){const auto msg=m.getMessage();if(msg.getNoteNumber()==note&&(on?msg.isNoteOn():msg.isNoteOff()))return true;}return false;};
    // Initial prepare must not synthesize UI key events.
    callback();p->refreshKeyboardDisplay();if(!p->generatedNotes().isEmpty())return 1;
    p->keyboardState.noteOn(1,60,.8f);callback();if(!found(true,60))return 2;
    p->refreshKeyboardDisplay();callback();if(found(true,60))return 3;
    p->keyboardState.noteOff(1,60,0.f);callback();if(!found(false,60))return 4;
    midi.addEvent(juce::MidiMessage::noteOn(1,64,.8f),7);callback();
    p->refreshKeyboardDisplay();if(!p->keyboardState.isNoteOn(1,64))return 5;
    midi.clear();callback();if(!p->generatedNotes().isEmpty())return 6;
    midi.addEvent(juce::MidiMessage::noteOff(1,64),3);callback();p->refreshKeyboardDisplay();
    if(p->keyboardState.isNoteOn(1,64))return 7;
    midi.clear();
    struct BlockingListener final:juce::MidiKeyboardState::Listener {
        std::promise<void> entered;std::shared_future<void> release;
        void handleNoteOn(juce::MidiKeyboardState*,int,int,float)override{entered.set_value();release.wait();}
        void handleNoteOff(juce::MidiKeyboardState*,int,int,float)override{}
    } listener;
    std::promise<void> release;listener.release=release.get_future().share();auto entered=listener.entered.get_future();
    p->keyboardState.addListener(&listener);
    auto gui=std::async(std::launch::async,[&]{p->keyboardState.noteOn(1,67,.8f);});
    const bool enteredLock=entered.wait_for(5s)==std::future_status::ready;
    auto audio=std::async(std::launch::async,callback);
    const bool completedWithoutLock=audio.wait_for(5s)==std::future_status::ready;
    release.set_value();gui.get();audio.get();p->keyboardState.removeListener(&listener);
    // Delivery may have been within the contended callback or the next,
    // depending on listener ordering. Both are valid; losing it is not.
    bool delivered=found(true,67);callback();delivered|=found(true,67);
    p->keyboardState.noteOff(1,67,0.f);callback();
    if(!enteredLock||!completedWithoutLock||!delivered||!found(false,67))return 8;
    std::cout<<"UI MIDI, host display and keyboard-state lock contention verified\n";return 0;
}
}

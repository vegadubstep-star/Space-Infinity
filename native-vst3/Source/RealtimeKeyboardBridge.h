#pragma once
#include "RealtimeNoteQueue.h"
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>

namespace infinity {
// Keep JUCE's locked keyboard UI state entirely off the realtime callback.
// Direct UI actions are queued immediately; DAW note display is refreshed
// from atomics on the editor message thread. No UI change, no MIDI rerouting.
class RealtimeKeyboardBridge final : private juce::MidiKeyboardState::Listener {
    static_assert(std::atomic<uint16_t>::is_always_lock_free);
public:
    explicit RealtimeKeyboardBridge(juce::MidiKeyboardState& stateIn):state(stateIn) {
        for(auto& v:hostNotes)v.store(0,std::memory_order_relaxed);
        displayMidi.ensureSize(4096*10);
        state.addListener(this);
    }
    ~RealtimeKeyboardBridge() override {state.removeListener(this);}
    void resetWhenStopped() {
        queue.resetWhenStopped();
        for(auto& v:hostNotes)v.store(0,std::memory_order_relaxed);
        resetDisplay.store(true,std::memory_order_release);
    }
    // Audio thread only. UI keeps its existing relative note timing without
    // mutating the host-owned MIDI buffer. A prepared local buffer is merged.
    void addUiAndObserveHost(const juce::MidiBuffer& host,juce::MidiBuffer& destination,int samples) noexcept {
        for(const auto msg:host){
            if(msg.numBytes!=3)continue;
            const auto status=unsigned(msg.data[0]);
            const int channel=int(status&15);
            const auto mask=uint16_t(1u<<channel);
            const auto note=unsigned(msg.data[1]);
            if(note>=128)continue;
            const auto kind=status&0xf0u;
            if(kind==0x80u||kind==0x90u){
                auto old=hostNotes[note].load(std::memory_order_relaxed);
                old=uint16_t(kind==0x90u&&msg.data[2]>0?old|mask:old&uint16_t(~mask));
                hostNotes[note].store(old,std::memory_order_release);
            }else if(kind==0xb0u&&(note==120||note==123)){
                for(auto& x:hostNotes)x.store(uint16_t(x.load(std::memory_order_relaxed)&uint16_t(~mask)),std::memory_order_release);
            }
        }
        queue.drain(samples,[&](RealtimeNoteQueue<>::Event e,int position){
            const juce::uint8 bytes[]{juce::uint8((e.velocity?0x90u:0x80u)|(e.key/128)),juce::uint8(e.key%128),e.velocity};
            destination.addEvent(bytes,3,position);
        });
    }
    // Editor/message thread only. Suppress our listener for display-only
    // note updates so DAW notes cannot become duplicate UI-triggered notes.
    void refreshDisplay() {
        const auto* prior=refreshing;
        refreshing=this;
        if(resetDisplay.exchange(false,std::memory_order_acq_rel))state.reset();
        displayMidi.clear();
        for(unsigned note=0;note<128;++note){
            const auto mask=hostNotes[note].load(std::memory_order_acquire);
            for(unsigned ch=0;ch<16;++ch){
                const auto velocity=queue.desiredVelocity(ch*128+note);
                const bool down=velocity!=0||(mask&(1u<<ch))!=0;
                if(state.isNoteOn(int(ch)+1,int(note))==down)continue;
                const juce::uint8 data[]{juce::uint8((down?0x90u:0x80u)|ch),juce::uint8(note),juce::uint8(down?(velocity?velocity:100):0)};
                displayMidi.addEvent(data,3,0);
            }
        }
        // Even an empty display buffer drains JUCE's internal UI event
        // queue on the message thread; its CriticalSection never reaches audio.
        state.processNextMidiBuffer(displayMidi,0,1,false);
        refreshing=prior;
    }
private:
    void handleNoteOn(juce::MidiKeyboardState*,int ch,int note,float velocity) override {
        if(refreshing==this||ch<1||ch>16||note<0||note>=128)return;
        const auto v=uint8_t(juce::jlimit(0,127,juce::roundToInt(velocity*127.f)));
        queue.publish({uint16_t((ch-1)*128+note),v,juce::Time::getMillisecondCounter()});
    }
    void handleNoteOff(juce::MidiKeyboardState*,int ch,int note,float) override {
        if(refreshing==this||ch<1||ch>16||note<0||note>=128)return;
        queue.publish({uint16_t((ch-1)*128+note),0,juce::Time::getMillisecondCounter()});
    }
    juce::MidiKeyboardState& state;
    RealtimeNoteQueue<> queue;
    std::array<std::atomic<uint16_t>,128> hostNotes{};
    std::atomic<bool> resetDisplay{false};
    juce::MidiBuffer displayMidi;
    inline static thread_local const RealtimeKeyboardBridge* refreshing=nullptr;
};
}

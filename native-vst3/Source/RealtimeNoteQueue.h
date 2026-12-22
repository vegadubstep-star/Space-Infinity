#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace infinity {
// One UI producer, one audio consumer. Producers are serialized by the GUI
// MIDI state lock, but the audio callback never takes that lock. Ring memory
// is owned by the processor; no allocation or waits in drain().
template<unsigned Capacity=4096>
class RealtimeNoteQueue {
    static_assert(Capacity>1 && (Capacity&(Capacity-1))==0);
    static_assert(Capacity<0x80000000u);
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    static_assert(std::atomic<bool>::is_always_lock_free);
public:
    struct Event {uint16_t key=0;uint8_t velocity=0;uint32_t time=0;uint64_t sequence=0;};
    RealtimeNoteQueue() noexcept {for(auto& x:desired)x.store(0,std::memory_order_relaxed);}
    bool publish(Event e) noexcept {
        if(e.key>=2048 || e.velocity>127)return false;
        e.sequence=++producerSequence;
        desired[e.key].store((e.sequence<<8)|e.velocity,std::memory_order_release);
        const auto w=write.load(std::memory_order_relaxed);
        if(w-read.load(std::memory_order_acquire)>=Capacity){
            overflow.store(true,std::memory_order_release);
            return false;
        }
        ring[w&(Capacity-1)]=e;
        write.store(w+1,std::memory_order_release);
        return true;
    }
    uint8_t desiredVelocity(unsigned key) const noexcept {
        return key<2048?uint8_t(desired[key].load(std::memory_order_acquire)):0;
    }
    // Consume a bounded snapshot, preserving event order and relative UI
    // timing, including unsigned millisecond wrap. emit(event, sample).
    template<class Emit> unsigned drain(int samples,Emit&& emit) noexcept {
        if(samples<=0)return 0;
        auto r=read.load(std::memory_order_relaxed);
        const auto w=write.load(std::memory_order_acquire);
        // In an extraordinary producer overflow, reconcile to latest key
        // state instead of risking a permanently stuck GUI note. Subsequent
        // queued events are still processed normally, no callback wait/spin.
        if(overflow.exchange(false,std::memory_order_acq_rel)){
            // Discard only the snapshot. Producer can continue concurrently.
            read.store(w,std::memory_order_release);
            unsigned emitted=0;
            for(unsigned k=0;k<audioHeld.size();++k){
                const auto snapshot=desired[k].load(std::memory_order_acquire);
                const auto v=uint8_t(snapshot);const auto sequence=snapshot>>8;
                // A producer can publish while the snapshot is reconciled.
                // Remember that key's observed sequence so a queued duplicate
                // does not retrigger it on the next block. New edges survive.
                audioSeen[k]=sequence;
                if(audioHeld[k]==v)continue;
                // Emit note-off first for an already active key, then new on.
                // This is intentionally only the UI key state, not DAW panic.
                if(audioHeld[k]){emit(Event{uint16_t(k),0,0,sequence},0);++emitted;}
                if(v){emit(Event{uint16_t(k),v,0,sequence},0);++emitted;}
                audioHeld[k]=v;
            }
            return emitted;
        }
        if(r==w)return 0;
        unsigned emitted=0;
        const auto start=ring[r&(Capacity-1)].time;
        const uint32_t duration=ring[(w-1)&(Capacity-1)].time-start;
        const double scale=double(samples)/(double(duration)+1.0);
        for(;r!=w;++r){
            const auto e=ring[r&(Capacity-1)];
            if(e.sequence<=audioSeen[e.key])continue;
            audioSeen[e.key]=e.sequence;
            const int position=std::clamp(int(std::min(double(samples-1),std::floor(double(e.time-start)*scale+.5))),0,samples-1);
            emit(e,position);++emitted;
            audioHeld[e.key]=e.velocity;
        }
        read.store(w,std::memory_order_release);
        return emitted;
    }
    // Called when audio is stopped for re-prepare. Atomics allow a producer
    // racing re-prepare; newly published edges remain pending.
    void resetWhenStopped() noexcept {
        const auto w=write.load(std::memory_order_acquire);
        read.store(w,std::memory_order_release);
        audioHeld={};audioSeen={};
        // Reassert GUI keys still physically held after rate/block changes.
        // Do not erase producer-owned desired state or race a fresh UI edge.
        overflow.store(true,std::memory_order_release);
    }
private:
    std::array<Event,Capacity> ring{};
    alignas(64) std::atomic<unsigned> write{0};
    alignas(64) std::atomic<unsigned> read{0};
    std::atomic<bool> overflow{false};
    std::array<std::atomic<uint64_t>,2048> desired{}; // sequence + velocity
    uint64_t producerSequence=0; // UI producer only, 56 usable bits
    std::array<uint8_t,2048> audioHeld{};
    std::array<uint64_t,2048> audioSeen{};
};
}

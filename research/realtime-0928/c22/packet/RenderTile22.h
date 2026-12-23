#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <type_traits>
namespace infinity::tile22 {
// Bounded, event-free dispatch. The owner must prove that frame capture is
// independent of prior audio and that prepare does not read finish-stage
// histories (including lastL/R), mutate topology, retire, or reuse a slot.
// No speculative shadow state, no allocation, no worker synchronization.
enum class Work : uint8_t {none,sound,retire,tail};
template<class Global,class Note,int Slots=24,int Frames=8>
struct Scratch {
    static_assert(Frames>0 && Frames<=16 && Slots<=32);
    std::array<Global,Frames> global;
    std::array<std::array<Note,Frames>,Slots> note;
    std::array<std::array<Work,Slots>,Frames> work;
    // Event uses original render-frame coordinates and is applied only after
    // all previous tiles' output and note/filter state have been committed.
    template<class Event,class Boundary,class Capture,class Start,class Prepare,
             class Oscillate,class Replay>
    void process(int first,int end,Event&& event,Boundary&& boundary,Capture&& capture,
                 Start&& start,Prepare&& prepare,Oscillate&& oscillate,Replay&& replay) noexcept {
        while(first<end){
            event(first);
            const int count=std::max(1,std::min({Frames,end-first,boundary(first)-first}));
            for(int k=0;k<count;++k){capture(first+k,global[k]);work[k].fill(Work::none);}
            for(int slot=0;slot<Slots;++slot){
                auto status=start(slot);
                int active=0;
                if(status==Work::sound){
                    for(;active<count;++active){
                        if(!prepare(slot,first+active,global[active],note[slot][active])){
                            // Only logical transition here. Real retireVoice
                            // needs previous sample's completed lastL/R.
                            work[active][slot]=Work::retire;
                            status=Work::tail;break;
                        }
                        work[active][slot]=Work::sound;
                    }
                    if(active)oscillate(slot,active,global.data(),note[slot].data());
                    if(status==Work::tail)
                        for(int k=active+1;k<count;++k)work[k][slot]=Work::tail;
                }else if(status==Work::tail){
                    for(int k=0;k<count;++k)work[k][slot]=Work::tail;
                }
            }
            // Canonical per-frame filter bank, post bank and ordered sum. All
            // actual retirement/tail state and global feedback commit here.
            for(int k=0;k<count;++k)replay(first+k,global[k],work[k].data(),note,k);
            first+=count;
        }
    }
};
}
namespace infinity::tile22 {
// Variant with one hot note-local scratch tile and compact frame-major
// downstream records. Export packs the final filter/post input without
// rereading the note at replay. Externally owned filter frames are permitted.
template<class Global,class Note,int Slots=24,int Frames=8>
struct CompactScratch {
    std::array<Global,Frames> global;
    std::array<Note,Frames> note;
    std::array<std::array<Work,Slots>,Frames> work;
    template<class Event,class Boundary,class Capture,class Start,class Prepare,
             class Oscillate,class Export,class Replay>
    void process(int first,int end,Event&& event,Boundary&& boundary,Capture&& capture,
                 Start&& start,Prepare&& prepare,Oscillate&& oscillate,Export&& pack,Replay&& replay) noexcept {
        while(first<end){
            event(first);
            const int count=std::max(1,std::min({Frames,end-first,boundary(first)-first}));
            for(int k=0;k<count;++k){capture(first+k,k,global[k]);work[k].fill(Work::none);}
            for(int slot=0;slot<Slots;++slot){
                auto status=start(slot);int active=0;
                if(status==Work::sound){
                    for(;active<count;++active){
                        if(!prepare(slot,first+active,global[active],note[active])){
                            work[active][slot]=Work::retire;status=Work::tail;break;
                        }
                        work[active][slot]=Work::sound;
                    }
                    if(active){
                        oscillate(slot,active,global.data(),note.data());
                        for(int k=0;k<active;++k)pack(slot,k,global[k],note[k]);
                    }
                    if(status==Work::tail)
                        for(int k=active+1;k<count;++k)work[k][slot]=Work::tail;
                }else if(status==Work::tail)
                    for(int k=0;k<count;++k)work[k][slot]=Work::tail;
            }
            for(int k=0;k<count;++k)replay(first+k,k,global[k],work[k].data());
            first+=count;
        }
    }
};
}

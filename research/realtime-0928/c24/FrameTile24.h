#pragma once
#include "PositivePair23.h"
#include <array>
#include <cassert>
#include <cstddef>

namespace infinity::tile24 {
// Audio-thread storage is fixed at 24 note owners x eight internal samples.
// A successful positive pair owns only oscillator work until it is flushed;
// downstream mixer/filter/VCA state remains canonical until frame replay.
enum class Work : unsigned char { empty, pendingPair, ready, retire, tail };
enum class Stage : unsigned char { immediate, prepare, replay };
template<class Record,size_t Slots=24,size_t Frames=8>
struct Tile {
    static_assert(Frames==8,"the existing temporal kernel needs eight frames");
    std::array<std::array<Record,Frames>,Slots> notes;
    std::array<std::array<Work,Frames>,Slots> work;
    bool stop=false;
    void reset() noexcept {
        for(auto& row:work)row.fill(Work::empty);
        stop=false;
    }
    void mark(size_t slot,int k,Work what) noexcept {
        assert(k>=0&&k<int(Frames)&&slot<Slots);
        assert(work[slot][size_t(k)]==Work::empty);
        work[slot][size_t(k)]=what;
        if(what==Work::retire)stop=true;
    }
    // Flush only consecutive pending runs, including short prefixes.
    // Before a non-pair fallback its PRECEDING runs have to commit oscillator
    // phase, topology history and tone state; never rerender or skip a tap.
    template<class Render>
    void flush(size_t slot,int end,Render&& render) noexcept {
        assert(end>=0&&end<=int(Frames));
        for(int k=0;k<end;){
            if(work[slot][size_t(k)]!=Work::pendingPair){++k;continue;}
            const int first=k;
            while(k<end&&work[slot][size_t(k)]==Work::pendingPair)++k;
            render(slot,k-first,notes[slot].data()+first,first);
            for(int j=first;j<k;++j)work[slot][size_t(j)]=Work::ready;
        }
    }
    template<class Render>
    void flushAll(int end,Render&& render) noexcept {
        for(size_t slot=0;slot<Slots;++slot)flush(slot,end,render);
    }
};
}

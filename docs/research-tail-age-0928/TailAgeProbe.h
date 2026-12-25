#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
namespace warpstudy {
struct TailAgeProbe {
    static constexpr unsigned delay=32,slots=24;
    struct Pair {float l=0,r=0;};
    std::array<std::array<Pair,slots>,delay> ring{};
    std::array<Pair,slots> due{};
    std::array<uint64_t,4> counts{}; // nonzero old fade packets, retirement packets, emitted, stranded-at-slot
    bool enabled=false,count=false;
    unsigned pos=0;
    void prepare(bool e,bool c) noexcept {ring={};due={};pos=0;counts={};enabled=e;count=c;}
    void advance() noexcept {due=ring[pos];ring[pos]={};}
    void send(unsigned slot,float l,float r,bool retire) noexcept {
        if(slot>=slots)std::abort();
        auto& p=ring[pos][slot];p.l+=l;p.r+=r;
        if(count&&(l!=0||r!=0))++counts[retire?1:0];
    }
    Pair take(unsigned slot,bool stranded=false) noexcept {
        auto p=due[slot];due[slot]={};
        if(count&&(p.l!=0||p.r!=0)){++counts[2];if(stranded)++counts[3];}
        return p;
    }
    void finish() noexcept {pos=(pos+1)&(delay-1);}
};
}

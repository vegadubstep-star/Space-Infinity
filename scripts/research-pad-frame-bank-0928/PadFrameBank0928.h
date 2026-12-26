#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "SignatureVoicing.h"
#include "AnalogueResponse.h"
namespace padframe0928 {
constexpr size_t notes=24;
// Numeric packet; no borrowed stack references. Raw precedes signature
// pre-filter/colour; filtered is the original main filter result.
struct Packet {
    size_t slot;
    float raw,rawSide,rawSub,bypass,bypassSide,foundation;
    float voiceSignature,voiceFc,voiceOnePole,voiceRes;
    double voiceG;
    float movingDrive,movingResonance,voiceGain1,voiceGain2,voiceSubLevel,voiceNoise;
    double filterG,inv,inv2,damping;
    float filtered,filteredSide;
};
struct alignas(32) Bank {
    std::array<uint64_t,notes> owner{};
    uint32_t valid=0;
    alignas(32) float pre[2][notes],pole[2][notes];
    alignas(32) double z[2][2][notes],cascade[2][2][notes];
    template<class Voice> void acquire(size_t slot,Voice& v) noexcept {
        const auto bit=uint32_t(1)<<slot;
        if((valid&bit)&&owner[slot]==uint64_t(v.age))return;
        owner[slot]=uint64_t(v.age);valid|=bit;
        pre[0][slot]=v.signature.pre.dc[0];pre[1][slot]=v.signature.pre.dc[1];
        pole[0][slot]=v.cutoff;pole[1][slot]=v.stereoSide;
        for(int k=0;k<2;++k){z[0][k][slot]=v.filterState[k];z[1][k][slot]=v.filterSideState[k];cascade[0][k][slot]=v.filterCascade[k];cascade[1][k][slot]=v.filterSideCascade[k];}
    }
    template<class Voice> void release(size_t slot,Voice& v) noexcept {
        const auto bit=uint32_t(1)<<slot;
        if(!(valid&bit))return;
        valid&=~bit;
        if(owner[slot]!=uint64_t(v.age))return; // normal noteOn reset, old state must not replace new owner
        v.signature.pre.dc[0]=pre[0][slot];v.signature.pre.dc[1]=pre[1][slot];
        v.cutoff=pole[0][slot];v.stereoSide=pole[1][slot];
        for(int k=0;k<2;++k){v.filterState[k]=z[0][k][slot];v.filterSideState[k]=z[1][k][slot];v.filterCascade[k]=cascade[0][k][slot];v.filterSideCascade[k]=cascade[1][k][slot];}
    }
};
#if defined(__x86_64__) || defined(_M_X64)
struct Warmth {float amount=0,drive=1,bias=0,centre=0,scale=1;};
void runEight(Bank&,Packet*,size_t,int,const infinity::SignatureCoefficients&,const infinity::MusicalDrive&,const Warmth&,bool) noexcept;
#endif
}

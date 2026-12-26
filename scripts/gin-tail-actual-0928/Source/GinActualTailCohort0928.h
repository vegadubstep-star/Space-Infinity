#pragma once
#include "PadFrameBank0928.h"
#include "VoiceExtensions.h"
#include "AnalogueCircuit.h"
#include "GinActualMath0928.h"
#include <array>
#include <cstdint>
namespace infinity::gin0928::tail {
constexpr size_t notes=padframe0928::notes;
// Note generation owns all feedback histories. Canonical Voice fields are
// restored before any non-cohort use and at the render-block boundary.
struct alignas(32) Bank {
    struct alignas(32) Colour {
        float memory[2][notes],input[2][notes],output[2][notes];
        void acquire(size_t i,const AnalogueColour& v) noexcept {
            for(int ch=0;ch<2;++ch){memory[ch][i]=v.memory[ch];input[ch][i]=v.input[ch];output[ch][i]=v.output[ch];}
        }
        void release(size_t i,AnalogueColour& v)const noexcept {
            for(int ch=0;ch<2;++ch){v.memory[ch]=memory[ch][i];v.input[ch]=input[ch][i];v.output[ch]=output[ch][i];}
        }
    };
    alignas(32) float bass[2][notes];
    alignas(32) double dcIn[2][notes],dcOut[2][notes];
    Colour colour,voltage;
    uint32_t valid=0;
    std::array<uint64_t,notes> owner{};
    template<class Voice>void acquire(size_t i,const Voice& v) noexcept {
        const auto bit=uint32_t(1)<<i;
        if((valid&bit)&&owner[i]==uint64_t(v.age))return;
        owner[i]=uint64_t(v.age);valid|=bit;
        for(int ch=0;ch<2;++ch){bass[ch][i]=v.signature.filterBass[ch];dcIn[ch][i]=v.dcInput[ch];dcOut[ch][i]=v.dcOutput[ch];}
        colour.acquire(i,v.colour);voltage.acquire(i,v.voltageColour);
    }
    template<class Voice>void release(size_t i,Voice& v) noexcept {
        const auto bit=uint32_t(1)<<i;
        if(!(valid&bit))return;
        valid&=~bit;
        if(owner[i]!=uint64_t(v.age))return;
        for(int ch=0;ch<2;++ch){v.signature.filterBass[ch]=bass[ch][i];v.dcInput[ch]=dcIn[ch][i];v.dcOutput[ch]=dcOut[ch][i];}
        colour.release(i,v.colour);voltage.release(i,v.voltageColour);
    }
};
struct Controls {
    int filterMode;
    float character;
    double dcCoefficient; // actual processor and owner DC state are double
    float drive,voltageBlend;
    bool filterMatch;
    const SignatureCoefficients& signature;
    const SecondaryFilterSettings& secondary;
    const AnalogueColourSettings& colour;
    const AnalogueColourSettings& voltage;
};
struct Result {
    float left[8],right[8];
    double inputPower[8],outputPower[8];
};
#if defined(__x86_64__)||defined(_M_X64)
void meltEight(padframe0928::Packet*,size_t,float,const math::TanhTable*) noexcept;
void runEight(Bank&,const padframe0928::Packet*,size_t,const float*,SecondaryFilter* const*,
              const Controls&,const math::TanhTable*,Result&) noexcept;
#endif
}

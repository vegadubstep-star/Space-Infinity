#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace infinity {
// Gentle, minimum-phase interstage voicing. Bass below the low-mid band stays
// intact; subtract only the overlap region before adding a small air shelf.
// Applied only by the new circuit revision, never to recalled legacy states.
struct CircuitVoicing {
    std::array<double,2> bass{},mud{},air{},dcIn{},dcOut{};
    double rate=0,low=0,mid=0,high=0,dc=0;
    void prepare(double sr) noexcept {
        if(sr==rate)return;
        rate=sr;
        low=-std::expm1(-2*3.141592653589793*110/sr);
        mid=-std::expm1(-2*3.141592653589793*430/sr);
        high=-std::expm1(-2*3.141592653589793*3900/sr);
        dc=std::exp(-2*3.141592653589793*8/sr);
    }
    float process(float input,int channel,float signature=0.f,float density=0.f) noexcept {
        const auto c=size_t(channel);const double clean=input-dcIn[c]+dc*dcOut[c];dcIn[c]=input;dcOut[c]=clean;
        bass[c]+=low*(clean-bass[c]);mud[c]+=mid*(clean-mud[c]);air[c]+=high*(clean-air[c]);
        // Signature retains musical lower mids instead of the original scoop.
        // Reuse the existing states: subtle low-mid support, not a new EQ rack.
        const double middle=-.18+.46*signature+.36*density, brilliance=.085-.11*signature-.055*density;
        return float(clean+middle*(mud[c]-bass[c])+brilliance*(clean-air[c])+.025*bass[c]);
    }
};
// Power balance rather than an ever-quieter arithmetic average as voices are
// added. The modest exponent leaves ample transient headroom for coherent taps.
inline float unisonBodyGain(const float* weights,int count) noexcept {
    double sum=0,squares=0;for(int i=0;i<count;++i){sum+=weights[i];squares+=weights[i]*weights[i];}
    return squares>0?float(std::pow(sum/std::sqrt(squares),.65)):1.f;
}
}

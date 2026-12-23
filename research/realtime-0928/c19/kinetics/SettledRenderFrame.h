#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace infinity {
// Block-local snapshot of independent parameter smoothers. A settled
// smoother has current == target and no remaining interpolation samples.
// If ANY of these controls is moving, read every original internal sample.
// MIDI pitch bend, LFO phases, drift/noise, note envelopes, ramps and all
// audio state are deliberately excluded.
struct RenderScalarFrame {
    float detune=0,melt=0,airCoefficient=0,airMix=0,pinkMix=0,inputDrive=0;
    std::array<float,10> live{};
    std::array<float,2> scanned{};
    float character=0,labLevel=1,signature=0,density=0;
    std::array<float,10> detail{};
    std::array<float,5> pan{};
    float stereo=0,range=0,cutoff=0,resonance=0,coreDrive=0;
    double fineSampleRatio=1;
    // Derived controls depend solely on the scalar frame.
    float voltageBlend=0,wanderScale=0,thermalScale=0,voicePitchScale=0,
          filterSpreadScale=0,envSpreadScale=0,voiceLevelScale=0,pulseDriftScale=0;
    float commonTiming=0,circuitDrive=1,warmthDrive=1,warmthBias=0;
    void derive(bool upgraded) noexcept {
        voltageBlend=std::clamp(range,0.f,1.f);
        const auto ranged=[this](float calibrated,float studio,float vintage){
            return range<=1?calibrated+(studio-calibrated)*range:studio+(vintage-studio)*(range-1);
        };
        wanderScale=ranged(7,14,24);thermalScale=ranged(3,6,12);voicePitchScale=ranged(3,8,14);
        filterSpreadScale=ranged(.12f,.5f,1);envSpreadScale=ranged(.2f,.45f,.9f);
        voiceLevelScale=ranged(.08f,.16f,.28f);pulseDriftScale=ranged(.035f,.16f,.28f);
        commonTiming=(upgraded?character*.10f:0)+detail[3]*envSpreadScale;
        circuitDrive=1.0f+character*3.0f;warmthDrive=1.0f+character*1.8f;warmthBias=character*0.07f;
    }
};
template<class Frame>
class SettledBlockFrame {
    Frame value{};
    bool fixed=false;
public:
    template<class Reader> void begin(bool settled, Reader&& read) noexcept {
        fixed=settled;
        if(fixed)read(value);
    }
    template<class Reader> const Frame& next(Reader&& read) noexcept {
        if(!fixed)read(value);
        return value;
    }
    bool settled() const noexcept {return fixed;}
};
}

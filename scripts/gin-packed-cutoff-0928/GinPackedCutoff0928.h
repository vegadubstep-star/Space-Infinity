#pragma once
#include <array>
namespace infinity::gin0928::cutoff {
struct Inputs {
    float fc, upper, smoothing, soundLife, filterAmount, filterVelocity, velocityCentre;
    float character, spread, spreadScale, keyTrack;
    bool upgraded;
};
struct Lane {
    double lifePhase;
    float calibration, motion, filterEnvelope, velocity, keyOctaves, smooth;
};
struct Result {float octave, target, smooth;};
Result scalar(const Inputs&,const Lane&) noexcept;
void eight(const Inputs&,const Lane*,Result*) noexcept;
}

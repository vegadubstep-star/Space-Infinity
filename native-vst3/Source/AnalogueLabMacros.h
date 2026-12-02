#pragma once
#include <array>
#include <algorithm>
// Musical front-panel controls map to the existing per-voice circuit model.
// Zero adds nothing, retaining the sound of older projects and presets.
namespace analogueLab {
inline std::array<float,10> expand(std::array<float,10> legacy,float warmth,float movement,float variation) noexcept {
    const std::array<float,10> colour{.36f*movement,.16f*movement,.32f*variation,.12f*variation,.22f*variation,.5f*movement,.95f*warmth,.3f*warmth,.45f*warmth,.02f*warmth};
    for(size_t i=0;i<legacy.size();++i)legacy[i]=1-(1-std::clamp(legacy[i],0.0f,1.0f))*(1-std::clamp(colour[i],0.0f,1.0f));
    return legacy;
}
}

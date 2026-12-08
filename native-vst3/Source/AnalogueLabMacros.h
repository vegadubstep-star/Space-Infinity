#pragma once
#include <array>
#include <algorithm>
#include <cmath>
// Musical front-panel controls map to the existing per-voice circuit model.
// Zero adds nothing, retaining the sound of older projects and presets.
namespace analogueLab {
inline std::array<float,10> expand(std::array<float,10> legacy,float warmth,float movement,float variation,bool stronger=false) noexcept {
    warmth=std::clamp(warmth,0.f,1.f);movement=std::clamp(movement,0.f,1.f);variation=std::clamp(variation,0.f,1.f);
    if(stronger){warmth=1-std::pow(1-warmth,1.8f);movement=1-std::pow(1-movement,1.5f);variation=1-std::pow(1-variation,1.6f);}
    warmth*=1.7f-.7f*warmth;movement*=2.f-movement;variation*=1.8f-.8f*variation;
    const std::array<float,10> colour{.9f*movement,.45f*movement,.8f*variation,.5f*variation,.65f*variation,.95f*movement,.98f*warmth,.62f*warmth,.72f*warmth,.10f*warmth};
    for(size_t i=0;i<legacy.size();++i)legacy[i]=1-(1-std::clamp(legacy[i],0.0f,1.0f))*(1-std::clamp(colour[i],0.0f,1.0f));
    return legacy;
}
}

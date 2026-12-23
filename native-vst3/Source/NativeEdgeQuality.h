#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace infinity::nativeedge {
// Native-rate symmetric band-limited step correction. 32-sample Blackman-
// windowed sinc impulse, evaluated at 1/256-sample fractional positions.
// It removes the discontinuity rather than low-passing the full voice.
// The invariant is: raw saw minus 2*(filteredStep - unitStep), raw pulse
// plus the rising-edge correction minus the falling-edge correction.
class StepTable {
public:
    static constexpr int radius=16, resolution=256, points=radius*resolution;
    StepTable() noexcept {
        constexpr double pi=3.1415926535897932384626433832795, fc=.42;
        auto impulse=[&](double t){
            const double sinc=t==0?2*fc:std::sin(2*pi*fc*t)/(pi*t);
            const double window=.42+.5*std::cos(pi*t/radius)+.08*std::cos(2*pi*t/radius);
            return sinc*window;
        };
        std::array<double,points+1> area{};
        for(int i=points-1;i>=0;--i)
            area[size_t(i)]=area[size_t(i+1)]+.5*(impulse(double(i)/resolution)+impulse(double(i+1)/resolution))/resolution;
        const double norm=2*area[0];
        for(int i=0;i<=points;++i)tail[size_t(i)]=float(-area[size_t(i)]/norm);
        tail[0]=-.5f;tail[points]=0;
    }
    float at(double samples) const noexcept{
        if(!(samples>=0&&samples<radius))return 0;
        const double x=samples*resolution;
        const int i=int(x);const float f=float(x-i);
        return tail[size_t(i)]+f*(tail[size_t(i+1)]-tail[size_t(i)]);
    }
private:
    std::array<float,points+1> tail{};
};
inline const StepTable& table() noexcept {static const StepTable instance;return instance;}
inline void prepare() noexcept{(void)table();}
inline double wrap(double phase) noexcept{
    return phase>=0&&phase<1?phase:phase-std::floor(phase);
}
// All nearby periodic discontinuities are included (even when the correction
// spans multiple periods). The number of iterations is bounded by radius/2
// at every valid sub-Nyquist increment. Exact zero incurs no correction.
inline float correction(double wrapped,double increment) noexcept{
    const double step=std::abs(increment);
    if(!(step>0&&step<.5))return 0;
    const double extent=StepTable::radius*step;
    if(wrapped>=extent&&1-wrapped>=extent)return 0;
    const auto& t=table();
    const double inv=1/step;
    float result=0;
    for(double d=wrapped;d<extent;d+=1)result+=t.at(d*inv);
    for(double d=1-wrapped;d<extent;d+=1)result-=t.at(d*inv);
    return 2*result;
}
inline float saw(double wrapped,double increment) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    return float(2*wrapped-1)-correction(wrapped,increment);
}
inline float pulse(double wrapped,double increment,double duty=.48) noexcept{
    if(!(std::abs(increment)<.5))return 0;
    return (wrapped<duty?1.f:-1.f)+correction(wrapped,increment)-correction(wrap(wrapped-duty),increment);
}
}

#pragma once
#include <cmath>
namespace infinity {
// Nine convergents of tanh(x)/x's continued fraction, evaluated in double
// before rounding to float. The fallback retains the original libm transfer
// outside [-4,4] and for nonfinite values. No hard clipping or new saturation.
// Only used on non-feedback pre-filter warmth, and must pass native A/B audio.
inline float floatTanh(float x) noexcept {
    if(!(std::abs(x)<=4.f))return std::tanh(x);
    const double v=x,z=v*v;
    const double p=(((z+990.)*z+135135.)*z+4729725.)*z+34459425.;
    const double q=(((45.*z+13860.)*z+945945.)*z+16216200.)*z+34459425.;
    return float(v*p/q);
}
}

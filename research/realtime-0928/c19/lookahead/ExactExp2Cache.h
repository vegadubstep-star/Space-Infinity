#pragma once
#include <cmath>
#include <limits>
namespace infinity {
// Reuse a float exp2 result only for an identical exponent. No approximation,
// quantisation, control-rate updates or deferred modulation.
struct ExactExp2Cache {
    float exponent=std::numeric_limits<float>::quiet_NaN(),ratio=1.f;
    float get(float value) noexcept {
        if(value==0.f)return 1.f;
        if(value!=exponent){exponent=value;ratio=std::exp2(value);}
        return ratio;
    }
};
}

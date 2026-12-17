#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace infinity {
// An entire delay ring must have received quiet writes before suspension.
// The very conservative floor (-240 dBFS) is below useful audio; any
// significant input, stored feedback or filter state immediately wakes DSP.
struct DelayTailActivity {
    static constexpr float floor=1.e-12f;
    std::size_t capacity=0,quietWrites=0;
    void prepare(std::size_t count) noexcept {capacity=count;quietWrites=count;}
    static bool quiet(float value) noexcept {return std::abs(value)<=floor;}
    bool ringQuiet() const noexcept {return quietWrites>=capacity;}
    void written(float left,float right) noexcept {
        if(!quiet(left)||!quiet(right))quietWrites=0;
        else if(quietWrites<capacity)++quietWrites;
    }
};
}

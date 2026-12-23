#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <type_traits>
namespace infinity {
// One contiguous, aligned bank per oscillator: central phase first, followed
// by the same 127 extra phases in existing slot order. No pitch, phase or
// state migration in saved projects (these are transient voice states).
struct alignas(32) OscillatorPhaseBank {
    struct Extras {
        double* ptr;
        double* begin() const noexcept{return ptr;}
        double* end() const noexcept{return ptr+127;}
        double* data() const noexcept{return ptr;}
        double& operator[](size_t i) const noexcept{return ptr[i];}
        void fill(double value) const noexcept{std::fill(begin(),end(),value);}
    };
    std::array<double,128> lanes{};
    double& main() noexcept{return lanes[0];}
    const double& main()const noexcept{return lanes[0];}
    double* data() noexcept{return lanes.data();}
    Extras extras() noexcept{return {lanes.data()+1};}
    void fill(double p) noexcept{lanes.fill(p);}
};
static_assert(alignof(OscillatorPhaseBank)>=32);
static_assert(sizeof(OscillatorPhaseBank)==128*sizeof(double));
static_assert(std::is_trivially_copyable_v<OscillatorPhaseBank>);
}

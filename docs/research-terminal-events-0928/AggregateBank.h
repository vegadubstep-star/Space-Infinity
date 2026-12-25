#pragma once
#include "AggregateStorage.h"
namespace warpstudy {
// QA-only fixed-size state. The processor owns its own bank. No global note
// state, heap allocation, or worker. All table initialization in prepare.
// Both comparison arms deliberately delay only the source by 32 samples.
struct AggregateBank {
    static constexpr int buffer=64,slots=24;
    struct Geometry { std::array<float,16> weight{},stereo{};bool valid=false; };
    struct alignas(32) Slot {
        aggregate::Stack stack;
        std::array<float,buffer> gain{},width{},mid{},side{};
        uint64_t age=0,lastFrame=0;
        int64_t n=0;
        float previous=0;
        int mode=0;
        bool live=false;
    };
    std::array<std::array<Slot,2>,slots> states{};
    std::array<Geometry,2> geometry{};
    bool enabled=false,candidate=false,count=false;
    uint64_t frame=0;
    std::array<uint64_t,2> calls{},starts{},steals{},wraps{},splits{},backwards{},phaseChecks{},startup{},retirements{};
    void prepare(bool active,bool useCandidate,bool countRoutes);
    void configureGeometry(int oscillator,int total,const float*,const float*);
    void advance() noexcept { ++frame; }
    void retire(int slot) noexcept;
    void render(int slot,int oscillator,uint64_t age,double*ph,const double*ratios,const double*spreads,
        double rate,double detune,int mode,float amount,float level,float width,float&mid,float&side) noexcept;
    void terminal(int slot,int osc,const double*ratios,const double*spreads,double rate,double detune,int mode,float amount,
        std::array<std::array<float,2>,aggregate::delay>& out) noexcept;
    void report(int scenario) const noexcept;
};
}

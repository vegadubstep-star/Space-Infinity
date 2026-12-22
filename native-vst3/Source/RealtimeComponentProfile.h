#pragma once
// Diagnostic-only. Do not include in production plugin or timed regression.
#include <array>
#include <chrono>
#include <cstdint>
#include <ostream>
namespace infinity::rtprofile {
enum Stage : unsigned {
    Callback, Render, GlobalPrep, GlobalPost, VoiceDispatch, VoiceMod,
    FilterControl, EnvelopePitch, SampleRead, SynthPrep, OscA, OscB,
    MixerNoise, FilterDSP, VcaColour, LegacyRack, NumStages
};
inline constexpr std::array<const char*,NumStages> names{
    "callback_total","render_total","global_sample_pre","global_sample_post",
    "voice_dispatch","voice_modulation","filter_control","envelope_pitch",
    "sample_read","synth_preparation","oscillator_A","oscillator_B",
    "mixer_noise","filter_dsp","vca_colour","legacy_fx_and_output"
};
struct Counter { uint64_t nanoseconds=0,calls=0; };
struct Session {
    std::array<Counter,NumStages> counters{};
    uint64_t frame=0,selected=0;
    bool enabled=false;
};
inline thread_local Session session;
using Clock=std::chrono::steady_clock;
inline void reset() noexcept {session={};session.enabled=true;}
inline bool nextSample() noexcept {
    if(!session.enabled)return false;
    ++session.frame;
    const bool take=session.frame%127==0;
    if(take)++session.selected;
    return take;
}
struct Region {
    bool active=false;
    Stage stage;
    Clock::time_point start{};
    Region(bool selected,Stage s) noexcept : active(selected),stage(s) {
        if(active) start=Clock::now();
    }
    void mark(Stage next) noexcept {
        if(!active)return;
        const auto now=Clock::now();
        auto& c=session.counters[stage];
        c.nanoseconds+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-start).count());
        ++c.calls;stage=next;start=now;
    }
    void stop() noexcept {if(active){mark(stage);active=false;}}
    ~Region(){stop();}
};
inline void write(std::ostream& output) {
    session.enabled=false;
    output<<"stage,calls,raw_ns,internal_samples,selected_internal_samples\n";
    for(unsigned s=0;s<NumStages;++s)
        output<<names[s]<<','<<session.counters[s].calls<<','<<session.counters[s].nanoseconds<<','<<session.frame<<','<<session.selected<<'\n';
}
}

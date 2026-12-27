#pragma once
// Exact dependency closure for the original full-rate lifetime machinery.
// A duration plan is independent of oscillator ramps, cutoff and output
// controls. It never assumes the controls are stationary just because the
// block happens to be a pad. Rates, recurrences and original states unchanged.
#include "PreparedNoteKinetics.h"
#include <cstdint>
namespace infinity::gin0928::hot {
struct DurationPlan {
    static constexpr uint32_t durationTargets=(1u<<4)|(1u<<9)|(1u<<15);
    bool eligible=false;
    static DurationPlan make(uint32_t configuredTargets,bool timingMoves) noexcept {
        return { !timingMoves && (configuredTargets&durationTargets)==0 };
    }
    // Existing processor resets preparedNoteMask at MIDI/rebuild boundaries.
    // When eligible, these are the same clamp expressions and time-to-step
    // arithmetic as the original original per-age path.
    static inline PreparedNoteKinetics prepare(double sr,float timing,float attack,float release,float ampScale,
        float decayStep,float ampHold,bool declick,float filterScale,float filterA,float filterD,float filterR,float filterHold) noexcept {
        return PreparedNoteKinetics::make(sr,timing,attack,release,ampScale,decayStep,ampHold,declick,
            filterScale,filterA,filterD,filterR,filterHold);
    }
};
}

# Resident original control state, local research (27 December 2026, UK)

Actual reference 52809ea069c0cea75502e16238e0ffc1935b442e. No native
processor build, release binary, audio test, or state/preset change.
Prior packed-cutoff actual processor was slower and remains rejected.

This prototype uses actual AnalogueEnvelope, MusicalTail,
VoiceFilterCoefficients, ExactExp2Cache, PreparedNoteKinetics, AnalogueDrift
and DriftControls. Eight independent notes store their complete selected
lifetime, coefficient, pitch, phase, sub and cache state in resident
lane-major arrays for 32 ages. Fast homogeneous four-double envelope
groups preserve exact phase, cached curve and recurrence reanchors,
fallback through the original scalar methods for heterogeneous stage,
duration and rate updates, and preserve the exact release tail polynomial
and coefficient reanchor history. Bounded cutoff follows existing
GinPackedCutoff policy with lane-specific modulation, without changing
the original exact cache. Independent drift RNG advances with original
method; vector exact pure rate formula. The fixture exercises sub envelope,
hold/attack/decay/sustain/release, per-lane modulation, mixed release/sub
masks, generation reset, changing curves/durations, original coefficient
cold routes and glide. It does not implement the actual processor LFO
graph, per-lane local attack override, original source/filter audio or
FX, nor prove Windows ISA dispatch.

## Reproduce

From repository root, on an AVX2 Linux x86-64 machine with GCC:

```sh
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off -fno-fast-math \
  -I native-vst3/Source -I scripts/gin-packed-cutoff-0928 \
  scripts/gin-resident-control-0928/test.cpp \
  scripts/gin-packed-cutoff-0928/GinPackedCutoff0928.cpp \
  -o /tmp/gin-resident-test
/tmp/gin-resident-test
```

See actual test.log. 56,623,104 chronological lane-age comparisons:
3 internal rates (176400, 192000, 384000 Hz), 12 synthetic scenarios,
24 independent notes, 65536 ages each. Original helper scalar reference
using identical bounded cutoff vs resident: all tested numerical state
fields exact, including envelope recurrence, coefficient history,
musical tail, pitch/phase/rate, sub, next original PRNG results, unchanged
exact cutoff cache; tested positive and cold path counts are in log.
Unmodified libm scalar cutoff comparator max smoothed cutoff absolute
0.00048828125 Hz, relative 1.41285153777e-7; max onePole difference
1.49011611938e-8, G 8.76820195617e-9. These are helper state values, not
host PCM, psychoacoustic or aliasing results. The cutoff finite domain
was exercised but outside-domain cutoff fallback was not hit by this
fixture; envelope/tail/coefficient cold paths were hit.

Local control-subset mirrored 12 timing passes (4 each; 1,572,864 lane ages
per pass; same frame generation, import/export every 32 ages included,
differential assertions/comparison outside timing). Original scalar libm
median 143.0911195 ms; scalar bounded median 188.4077535 ms; resident
72.3846555 ms. 49.41% vs original scalar, 61.58% vs scalar bounded in this
fixture. No host callback/source/filter-mix/FX included; do NOT extrapolate
to deadline or claim engine is finished. Benchmark scenario 0 is stable
shared sustain and motion, with some sub/release changes; differential
test additionally exercises independent per-lane motion, sustain and pitch.
Timing is Linux GCC only, not MSVC or DAW, and can vary with system load.

The next step is real processor lane-major integration, not another
cutoff-only rewrite or standalone workflow. See INTEGRATION.md for actual
original field mapping, ordering, eligibility and test contract. Even a
50% prefix saving alone cannot meet the prior actual 96k/128 worst-case
budget; broader source, A/B + rest, primary, post and full callback work
is necessary. Preserve exact legacy 4x, explicit new 1–8 route,
unchanged presets/state/FX, no hidden reductions. This commit is research
and archive only: do not push it alone or launch CI for it.

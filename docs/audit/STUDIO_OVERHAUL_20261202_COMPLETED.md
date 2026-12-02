# Native review completed — 2 December 2026

The current working version uses metallic cyan casing and pitch wheel, charcoal
inner panels and silver vector knobs. The detailed bitmap grip was replaced
with a clean device-resolution rim and broad satin shading to remove its fuzzy
fringe at normal plugin sizes. Actual screenshots are in
`docs/previews/2026-12-02/cyan/`.

Analogue Lab now has Warmth, Movement and Variation, plus three starting modes.
The new macro expansion retains old project parameters and uses level
compensation. Pitch has Sweep, Time and wheel range with extra settings behind
Details. The note sequencer was removed; legacy parameter slots remain inert
for project compatibility. The audio gate remains independent of incoming MIDI
note patterns.

Gate has 12 saved shape slots, familiar timing and Cut/Res/Vol/Pan routing,
20 trance-gate patterns and 8 sidechain curves. Gate and FX rack share the
Full/Bass/Mid/High crossover strip. Other frequency bands pass through.
See `GATE_SPLITTER_20261202.md` for workflow references and feature limits.

Sampler + oscillator B is supported with independent tuning, unison, warp,
pan, gain and filter routing. The toggle now updates its parameter before
switching panels; redundant visibility updates were removed. The sample's gain
control is brought in front of the performance panel. Regression checks verify
both the independent audio layer and that the controls can actually be clicked.

## Preset and output checks

All 300 active presets were freshly loaded and rendered in the native engine:
600 default-phrase and chord/macro stress scenes. Source settings and installed
archive payload hashes match the authored plan. Median default loudness is
-18 LUFS. Actual range is approximately -23.02 to -17.85 LUFS; 37 sounds are
limited by transient headroom. Maximum measured 4x true peak is 0.933 (about
-0.61 dBFS). Dense chords/macro extremes use the existing output safety stage;
196 stress scenes engage it. This is not a promise of unlimited unclipped gain.

Eight revised acid patches received final output-trim refinement after the
cutoff-linked distortion repair; each measures -18 LUFS in the reference phrase.
One transient patch, Lunar Pizzicato, measures -22.19 LUFS with pre-safety peak
0.955 and true peak 0.928. Its earlier unity-gain authoring capture engaged the
peak protector, making the LUFS prediction nonlinear. The audit records that
prediction warning explicitly rather than raising its gain into more limiting.
All actual output, audibility, finite-value and parameter checks still apply.

All 38 source sample starts were inspected; Solar Needle was moved slightly
later to retain its body without the initial splash. Other starts were retained.
Two bass foundations and three close sound pairs were redesigned. The final
300-sound spectral/transient/contour screen has zero candidates above .9985;
that screen does not establish subjective uniqueness across every register.
Research/programming references indicate influences, not verified exact copies
of commercial recordings. No source sample audio was destructively edited.

All 29 native regression checks passed. Additional current UI, wheel, gate,
sampler-layer and installed-bank checks are recorded in the tests JSON.
At the time of this native audit, Windows packaging was held. The user has
subsequently authorized the 0.9.5 installer. Its separate Windows test log is
included in the delivery as audit/WINDOWS_095_NATIVE_TESTS.txt. These native
results alone do not establish DAW/Windows parity.

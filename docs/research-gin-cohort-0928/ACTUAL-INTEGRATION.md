# Actual processor boundary for the next engine stage
This is a scoped standalone candidate, not a new shipping VST. The next
engine integration must run through the **actual** Space Infinity processor
rather than treating standalone source parity as a production fix.

Concrete existing source inspected at the pinned production file revision
(blob 885260c...; current branch base 9db015824838ad1f32747b4e87adca34d71d2404):
`native-vst3/Source/PluginProcessor.cpp` renderBlock's prepareStack and
unisonGeometry/rate ramps; the per-note `stack` lambda; explicit A-before-B
oscillator signature treatment, topology fades, source pan, per-osc filter
bypass, A/B melt, main voltage headroom, sub and noise; existing mode-7
packet bank. Existing source reads phase-modulation sources before either
oscillator step. Thus:
- Preserve original control state, sample offsets, 4x timing, detune ramps,
  velocity/envelope/release, every active tap, all per-note phases,
  and FX/global chronology. Don't blindly substitute the synthetic LFO,
  synthetic note controls, or simplified saw/square source test for real
  production controls.
- Existing mode-7 `scripts/inject_pad_frame_bank_0928.py` extracts explicit
  packet fields at preFilter, uses canonical independent 8-note histories,
  and resumes ordered original continuation. Existing mode-511 source
  packet separates source control and downstream state; its exact rounding
  analysis remains important. Use those proven boundaries, not unbounded
  worker threads and speculative cancellation. The new note-cohort source
  has independent double phases per tap and flat immutable table reads.
- For a new explicit Gin-derived voice-engine option, begin with clean
  saw/pulse, no cross-FM, no media/warp/scan dependency. A and B have separate
  independent source phases and controls. Preserve actual per-note modulation
  and source level (including nonzero incoming B mid/side, which is part of
  the original rounding contract). Original A/B signature, topology fades,
  pan, bypass, melt, note sub/noise, analogue ZDF/filter modes, output and FX
  all remain actual code, not simplified fixture substitutes.
- Source/continuation split must retain the *current-age* values, never
  final envelope/phase. Build the 8-note active cohorts only across a
  chronological frame; no lookahead across MIDI, retirement or dynamic
  routing. Unsupported notes/partial cohorts use explicit scalar new-source
  equivalent or exact original legacy path as applicable. No callback wait,
  worker, allocation, lock, hidden voice reduction or rate change.
- New mode uses the approved eight independent taps per oscillator. Distinguish
  explicit new-mode 1–8 from legacy original 1–16. Existing projects/factory
  states must restore exact legacy route, no silent clamp to eight, no hidden
  quality switching. Keep original 119 states and unique Infinity UI/FX.
  Any new-mode/revoiced bank needs its own provenance. New source waveform
  and phase convention intentionally differ from old; an actual new mode
  must not change source families mid-note without continuous state and a
  qualified transition. Avoid importing upstream presets/assets.
- Extend the source to actual original physical-wave/custom table/scan
  ownership under explicit validated guards; do not claim all loaded factory
  pads exercised a new clean source if they fall back. In particular the six
  previous factory stress cases include physical and custom tables, not merely
  pure saw/square. Retain sample-accurate detune/spread slopes, both oscillators,
  original foundation and A/B melt.
- Compare real processor A/B source PCM and phase continuity first, then
  full callback ABBA (actual reference + exact/new bounded paths, positive
  cohort coverage; rates 44.1/48/96 kHz, blocks 128/256, two/four/eight held,
  24/16 overlapping releases, long tails, wet and dry). Same exact original
  input preset state; explicit new variant provenance. Actual plugin host
  output, all 108 regressions/119 factory, installer/state/rollback mandatory
  before final ZIP. The standalone direct error screen is neither absolute
  aliasing proof nor real FL Studio playback/listening. Do not release on
  synthetic data or repeat diagnostic-only native runs.

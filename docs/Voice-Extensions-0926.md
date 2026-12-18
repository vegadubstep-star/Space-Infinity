# Space Infinity 0.9.26 — Voice extensions & factory iteration

The 0.9.25 individually authored sound-design research and recipes remain the design baseline. This iteration uses the actual engine extension parameters. It does not copy commercial synthesiser presets. Neither candidate has a subjective listening approval.

## Calibration and compatibility

- Primary filter keyboard tracking: 0–1 octaves per played octave, centered at MIDI C4. Tracking uses gliding voice pitch, before the existing frequency ceiling/smoothing.
- Secondary filter: Off, HP12, LP12, BP12. Range 20–16000 Hz, resonance 0–1 maps damping 1.4142–0.3142. TPT SVF on mid/side, after primary filtering and resonance body; routed oscillators/noise (and routed sub if explicitly selected) are affected. Sources bypassing the main filter retain their previous path. Mode and frequency changes slew over approximately 5 ms. Off preserves input exactly. The oscillator-sub headroom reservation is still based on oscillator base gains, not instantaneous independent envelope levels.
- Each optional oscillator amplitude envelope has attack 1.5 ms–8 s, decay 1.5 ms–8 s, sustain 0–1, release 3 ms–12 s (release time to ~-60 dB). Existing common envelope governs total note lifetime and sub, including previous short release and CPU-tail improvements. There are no extra voices or heap allocations in the per-sample paths.
- Independent analogue drift 0–5 cents uses the existing independently seeded per-voice oscillator drift streams. This is additive to existing Signature/analogue variation. Neither a global LFO nor a fixed detune is represented as independent drift.
- Warp envelope depth 0–1 blends unity with a selected envelope. Dedicated layer-warp switch overrides the existing Off/Amp/Filter choice without changing its normalized automation range; when the layer envelope is off this adds no movement. Applies to existing FM/Mirror/PWM modes, not a new algorithm.
- Macro 4 is unipolar and assignable with sixteen flexible slots, including supported FX-rack controls. Old macro slots and host parameter indices are preserved. The independent layer controls, primary key tracking and secondary cutoff/resonance are actual new flexible destinations. Flexible LFO targets use the existing block-rate routing unless already voice-local; this is not new per-note LFO routing.
- New parameters default to old tone on loading older states, including older projects after a newly programmed patch. The old bipolar performance Shape macro remains and is tested in addition to the four unipolar macros.
- Secondary response controls in filter EDIT, oscillator layer and warp controls in each oscillator warp popup. These are source-level placements; DAW UI still requires manual confirmation.

## Factory replacement

prepare_factory_0926.py upgrades the existing 119 candidate A IDs, preserving original hashes, names, categories, assets and migration history. It derives distinct layer timings from the existing individually authored physical recipe and intended role: slow complementary B layers/low HP for pads, controlled upper layer in leads, short B transients in plucks and bass, and per-note drift only in suitable families. Fourth macro routes depend on the role. A/B comparison uses two distinct calibrated layer treatments; neither is represented as a subjective choice. Alternate and pre-upgrade banks are QA-only, not additional installed presets. No personal preset directory is accessed.

## Acceptance

- Prior 54 native tests plus SpaceInfinityVoiceExtensionsCore; explicit runtime assertions, not disabled Release asserts. Core sweeps 44.1/48/96 kHz.
- Existing 119 factory dry/wet/register checks and 0.9.25 design gates; 68 calibration renders including routed secondary filters, layer timing, key tracking and true macro 4 plus migration; 2975 macro positions (five tested controls, including legacy Shape); 252 CPU matrix tests.
- Real native WAV and MIDI provenance, actual hash lineage and matched dry comparisons before shipment. Realtime percentages refer to this runner only; manual FL Studio performance and listening remain unperformed.

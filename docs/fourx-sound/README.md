# Infinity — 4× voice processing, filter and unison refinement

6 December 2026. Development pass; installer delivery remains held.

## Implemented sound changes

1. Run the core instrument and its native preset-effects chain at **4× the host sample rate** instead of 2×, with two cascaded JUCE half-band IIR stages. The embedded SpaceStack rack retains its own processing/quality design at the host rate.
2. Centralize the processing factor so internal sample rate, maximum block size, MIDI event positions, host-chunk time and sidechain sample replication stay consistent.
3. Size the native workflow dry buffers for the actual processing rate; retain host-rate processing for the output safety limiter and SpaceStack.
4. Keep latency reporting derived from the active oversampler and limiter. Saved parameter IDs/ranges remain unchanged, but the new processing and detune behaviour can change recalled audio.
5. Keep procedural-noise colour tied to a physical time constant, and compensate for its audible-band energy when increasing the generator rate.
6. Allow filter-envelope and other cutoff modulation down to 20 Hz instead of the previous 50 Hz floor, retaining the existing base-control automation range.
7. Calculate the response display at the new internal rate.
8. Give Exp detune a normalized exponential distribution rather than its previous quadratic approximation.
9. Keep Inv detune's stronger lower-voice spread within the configured outer range.
10. Make Random detune pair-balanced, anchoring the odd central voice and avoiding an unintended shift of the centre pitch.

11. Expand sample-diffusion and comb buffers for the higher internal rates, preserving their intended millisecond timing and low-frequency tuning through the tested rate bounds.
12. Reset comb history logically on note start instead of clearing the expanded ring in the audio callback; stale samples are excluded until newly written.

Linear frequency spacing, Super mode, 75% equal-level Blend, stacks and the existing analogue filter choices remain available. Xfer's manual documents qualitative behaviours, not its numerical transfer curves. These are independent refinements, not a measured Serum clone.

## Verification scope

The dedicated core test covers **500 operating points**: 400 combinations of unison mode, count and depth, plus 100 filter cutoff/resonance impulse-and-tail combinations at 192 kHz. The native audio audit separately covers **500 sound scenarios**, including all 300 factory sounds, through the 4× engine. All 500 were freshly rendered after the rate/detune changes. After the buffer-capacity corrections, the 200 diagnostic scenarios were rendered again with the final executable. The 300 factory renders remain applicable: their 48 kHz host-rate diffusion is bit-exact against the frozen implementation, and none of the installed states uses a comb filter (see the core equivalence tests and `COMB-STATE-PARITY.json`). Counts describe verification scenarios, not hundreds of invented product changes.

Earlier results in `docs/sound-quality` describe the prior 2× pass and remain historical evidence. The current pass records its own results here. Four-times processing raises CPU cost, and offline tests do not establish physical Windows/FL Studio real-time performance. That host check and level-matched Serum reference listening remain pending.

## Results

- 500/500 native audio scenarios passed the defined finite-output, fidelity, headroom and stability checks.
- 500/500 detune/filter core operating points passed, including additional delay-capacity, frozen-reference equivalence and stale-tail reset assertions; ASan/UBSan also passed.
- 27 native regressions passed before the final capacity corrections; seven affected-path regressions passed afterward. These are overlapping checks, not 34 unique tests.
- All 10,532 host parameter IDs, ordering, names, types, ranges, defaults, Init values and choices were preserved. All 16 original SpaceStack DSP/helper fingerprints matched.
- Highest measured reconstructed peak: **−0.608 dBTP**. Maximum absolute per-preset LUFS shift against the previous 2× audit: **0.141 LU** for the fixed authoring phrase. This does not promise identical loudness for arbitrary notes or automation.
- The existing Ion Wire repeated-note flag remains an intentional rhythmic gate, as documented in the earlier findings. No new similarity candidates or technical failures were found by this screen.
- Final Linux VST3 and standalone targets built. No installer or public release was sent.

Reproduce evidence validation with `python scripts/sound-quality/validate-fourx.py <native-parameter-inventory.json> <final-build.log>`. `VALIDATION.json` records source and product fingerprints and the precise render freshness scope. Automated success remains separate from final listening approval and physical Windows/FL Studio testing.

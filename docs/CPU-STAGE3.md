# CPU optimisation stage 3 — modern rack and oscillator (2026-12-17)
Base: stage 2 commit 6d6c8abbbc9bbe1b2a540f927cc4a9e615e3945e. No preset, plug-in ID, parameter/state schema, default oversampling or UI layout changed.

## Implemented
- Delay and reverb sleep their expensive delay/feedback networks only after **all** relevant rings have been fully overwritten below 1e-12 and their loop filter memories are quiet. Keep the ring clocks, reverb phase, echo time smoothing, PPQ, wet EQ (including its own histories), ducking, perceptual gain tracking and dry mix running. Any input above floor or non-finite data prevents sleep. This is not a bypass and does not truncate audible tails. Conservative delay sleep can take at least one full eight-second ring after the last significant write. Convolver is intentionally unchanged.
- The 20-point ping-pong return tap uses contiguous reads when it does not cross the ring boundary, preserving weights and accumulation order.
- The distortion half-band FIR uses mirrored history and two-term SSE2 calculations, summing in original order with a scalar fallback. The nonlinear transfer, oversampling factors, phase alignment and latency are unchanged. After 256 exact-zero host samples with a zero-origin transfer, the FIR has fully drained and can return zero without processing; nonzero input or a DC-generating custom transfer immediately wakes it. 
- Distortion pre/post filter caches the shared stereo coefficients (including MIDI key tracking), leaving each channel's state independent. Parameter smoothing and trance gate timing/bass-protect coefficients also cached.
- Plain unwarped sine and legacy non-bandlimited triangle unison use the ordered 2-tap SSE2 phase path. The scalar waveform formula is unchanged. Bandlimited triangle, custom tables, PWM, FM and warped paths retain the original renderer.
- Modern-rack spectrum and stereo scope atomics write only while an owning Face requests capture. Face lifetime and visibility update capture counts. Metering stays active; scopes refill when reopened.
- Host benchmark gains modern-FX idle, wide-pad, reverb release-tail, sine/pulse chord and 64/512-buffer cases at 48 kHz. Benchmark-only 2x remains separate from production 4x.

## Executed standalone tests
`g++ -O3 -std=c++17 native-vst3/Tests/CpuStage3Core.cpp -o cpu-stage3-core && ./cpu-stage3-core`

GCC C++17, both a normal build and a local cross-version build against frozen stage-2 DSP sources, passed:
- 400,000 SSE2 waveform tap comparisons, max absolute difference 0.
- 100,000 mirrored FIR history comparisons, exact.
- Zero-input oversampling wake/flush and DC generating transfer tests at 2x and 4x.
- Delay/reverb impulse and long tail, parameter change during silence and retrigger; gate and drive automation. Largest absolute difference against previous code: 7.57809e-23 (reverb); all other tested module paths 0. Both time-effect networks reached suspension before retrigger.
- The optional COMPARE_BASELINE macro expects stage-2 versions of SpaceStack DSP headers and included .inc files under native-vst3/baseline/SpaceStack. Add a distinguishing comment to unchanged reference headers to prevent GCC pragma-once content deduplication. The normal test needs no separate baseline.

## Example isolated benchmark (median of 3 runs; 96,000 samples, 48 kHz)
Linux GCC Release, one core, DSP Engine only, no JUCE, no DAW/UI; times are illustrative, not guaranteed host savings. Tests include the same input generation on both revisions.

| Path | Stage 2 ms | Stage 3 ms | Relative time |
|---|---:|---:|---:|
| Delay idle | 9.27 | 7.49 | -19.2% |
| Delay signal | 16.69 | 16.35 | -2.0% |
| Reverb idle | 33.62 | 9.54 | -71.6% |
| Reverb signal | 35.33 | 35.81 | +1.3% |
| Gate idle | 5.81 | 3.57 | -38.6% |
| Gate signal | 8.21 | 6.01 | -26.8% |
| 4x Drive idle | 62.24 | 9.73 | -84.4% |
| 4x Drive signal | 66.69 | 63.32 | -5.1% |

Timing varies on shared hardware; active-path runs were mixed, and active reverb can incur slight tracking overhead. No full plugin or Windows build in this environment. UI viewer changes, MIDI host behaviour and the production routing need a JUCE Release build, real FL Studio test and CPU profiler. Run both --cpu-benchmark and --cpu-benchmark-2x; compare p95/p99, XRUNs, latency, tails and level-matched aliases before considering a user-facing quality mode. The actual engine still renders at its existing 4x production factor.

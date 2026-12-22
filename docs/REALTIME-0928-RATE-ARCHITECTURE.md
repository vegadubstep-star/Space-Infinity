# Diagnostic rate architecture, 22 December 2026

Release remains blocked. Base 2bc6ab251c803c84f18798596cd4cb657231b5e3 (candidate 13).
Candidate 13 native regression tests passed (Windows 107, Mac 109) and factory audits ran, but the ARM kernel exact native PCM/voice parity probe failed. Targeted before/after aggregated deadline misses increased (Windows 44,976 to 46,377; Mac 18,952 to 23,604). No evidence of a warmer oscillator was established.

This branch is intentionally non-release, isolated from codex/realtime-0928.
* Adds a prepare-time diagnostic 1x native-rate render path that writes directly into the host audio block; no dummy rate converter or resampler latency. Preserves 2x diagnostic and default 4x. No live switching, parameter changes, preset migration, CPU-triggered voice reduction, or global quality reduction.
* Quarantines C13 kernel additions by default: explicit probe mode is still available. The prior algorithms are used for ordinary renders. The known ARM comparison failure is not waived or represented as fixed.
* Uses the existing native harness with full note/voice coverage, actual overlap cap, tracked callback allocations, fast detune automation, complex waveforms, release, filter/warp and sample cases. Single-note dry captures at native host rates are compared with the full 4x reference. Matched-input rate comparison order 4,2,1,1,2,4 on each runner.
* Measures all callback deadlines and p99/p99.9. Saves actual paired PCM, relative spectral band/mono/stereo/level metrics and review flags, not a fabricated listening score. No packaging.
* If measured full-core 1x/2x output is unacceptable, use it only to quantify CPU ceiling, then split generation and nonlinear/filter processing by mode. Avoid a blanket lower quality default. A real hybrid path must measure aliasing against a higher quality reference, account for rate conversion and processing latency, preserve phase and voice state, and pass the real-time and subjective dry-audio gates. Do not approve a faster mode only because it passes timing.
* Next: isolate ARM eight-tap versus packed mip parity one kernel at a time; evaluate cross-note batched wavetable reads and selective antialiasing. Retain original factory patches until a separately versioned warm-engine design passes level-matched listening.

Local verification: Python analysis script syntax compiled and passed a synthetic fixture integration test (19 rows × 6 passes, paired 24-bit WAV, JSON output). This proves report plumbing only, not native DSP or performance. Native Windows/macOS runs must compile and measure the actual plugin.

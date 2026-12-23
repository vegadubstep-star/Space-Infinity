# Native edge stack follow-up — 23 December 2026 (QA only)

Parent 66b914a0740a1be158b652bcf7e49c1a1b7b65e4, diagnostic run [51268871739](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51268871739).
Windows artifact 17638721361, downloaded and SHA-256 verified 0431b0f95b76d20218517df65d963f433b922bd2ec1ef3bd6b2b0f9323009dd5.
Mac job cancelled before steps; no native Mac claims.

## Actual run evidence

Windows 21 cases twice per mode, 51,694 callbacks per mode, full 24 active/16 releasing notes in scenarios 23,37,38, 16 taps per oscillator, zero tracked allocations.

| Mode | equal-case mean ms | wall misses | no-miss cases | p99.9 <= 50% cases |
|---|---:|---:|---:|---:|
| 4x | 2.4871 | 25606 | 3/21 | 2/21 |
| 1x basic | 0.7466 | 3 | 19/21 | 12/21 |
| 1x enhanced | 1.0511 | 8634 | 18/21 | 12/21 |

The enhanced rate recovers spectral quality but plain high-register stacks dominate new deadline misses. Scenario 37 clean saw: 4x 4.295 ms mean, 4406 misses; 1x basic 1.299 ms, zero; enhanced 3.025 ms, 4314. Scenario 38 raw pulse: 4x 4.383 ms, 4406; basic 1.219 ms, zero; enhanced 3.800 ms, 4316. Both at 48 kHz/128 samples (2.667 ms deadline), 24 active/16 release. Audio metric on those renders: enhanced RMS change +0.032/+0.030 dB, mono energy delta <.001 dB and stereo correlation ~.9984/.9988; no body/presence flag on these chord renders. Very high correlation is part of these fixtures, not proof of lush stereo. 23 enhanced audio review flags arose at MIDI 81 (880 Hz), where 120–500 Hz is below the fundamental. Example raw dry saw 48k note81: band -124.55 dB (4x), -126.12 dB enhanced; nonharmonic proxy -43.92 -> -101.62 dB. Pulse -42.83 -> -102.38 dB. Character mode also has measurable intentional/other nonharmonic content; not equated to aliasing. No human listening claim.

Windows 84 isolated FFT passes. Factory 119/119 audit (unchanged inputs) passed. Full 106/108 native QA; SoundCharacter failed same-mode raw/clean width ratio 1.04319e-6 -> 1.04319e-6; AnalogueExpansion raw/clean saw ratio 5.95792e-10 -> 5.95792e-10. These are genuine gate failures: in this QA experiment plain raw and clean both use the same sinc correction. Do not degrade raw to manufacture a ratio. All original relative thresholds remain gates, including on QA native. Extra 4x reference tests separate legacy behavior from native quality and require native raw and clean to meet the original margin vs 4x raw AND not exceed clean 4x alias; fundamental threshold remains. The native distinction gate is deferred until the end so later checks can run, not dropped. Native raw/clean tonal semantics and compatibility still need a separately validated solution. Production remains unchanged 4x, no delivery.

## Concrete remediation for high-register cost

Previously full sinc correction fell through generic frame/warp/phase handling for every tap. Plain poly stack with full edge mix now bypasses that dispatch, preserving per-tap double phase, actual detune multiplier, weights, stereo distribution, accumulation order and every sinc edge. Portable exact scalar specialized kernel shares step lookup coefficients for saw/pulse and uses bounded single-period lookup; high rates retain all overlapping discontinuities. x64 16-tap case uses capability-gated AVX2 on double phase/rates and gathers adjacent sinc table samples, evaluates both edge distances and scalar fallback for invalid/high-rate lanes. Extra table guard is zero. Float index conversion introduces only bounded tiny error; no hidden tap reduction, no allocations, no audio-thread lazy table build. Legacy single-voice offset and partial crossfade/warp paths retain original generic renderer. No NEON claim: ARM executes portable specialized path and requires real native timing.

Local GCC x86-64 core: 30,000 randomized 16-tap stacks per waveform (60,000 total) across varying pitch, duty, phases, weights and pan including high-rate fallback; phase identical, maximum SIMD mix errors 1.19209e-7 mid / 4.47035e-8 side. Existing 84 Fourier fixtures all pass same thresholds, plus 84 actual dispatched stack fixtures all pass, both worst -95.98 dBc. Local synthetic 48 stacks x16 taps x4800 frames, ABBA-style alternating 4 repeats: median note84 saw 38.150 -> 17.681 ms (53.65%); pulse 67.836 -> 32.707 (51.79%); note96 saw 43.288 -> 17.247 (60.16%); pulse 82.076 -> 34.010 (58.56%). This is a kernel-only microbenchmark, not real callback results. Timing includes one shared table reference and stack accumulation; clang/MSVC/macOS not locally verified. See CSV and reproducible core tests.

Next workflow is the same 21x2 paired Windows/Mac diagnostic (not release), preserving factory and regression suite, with doubled isolated FFT fixture checks. Read full callback traces and Mac thread CPU/wall. Resolve the remaining native raw/clean semantics and selective nonlinear/warp quality before considering any production mode change; no packaging until all original release criteria pass. DAW use, manual subjective listening, Intel Mac runtime, plugin and installer gates not yet performed.

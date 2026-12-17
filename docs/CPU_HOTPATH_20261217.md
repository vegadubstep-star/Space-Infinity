# Infinity 0.9.22 CPU hot-path optimisation — 17 December 2026

Base: `8750270156483154082a91b602e64945ad230532` on `codex/sample-pitch-native-audit-0921`.

## Implemented changes
- Preserve 4× voice processing, unison counts, oscillator anti-aliasing, nonlinear filter models, oversampling latency, parameter IDs and all existing presets.
- Prepare each enabled LFO's curve bend exponents, initial value and smoothing coefficient once per internal render block. The active segment, phase, delay, rise and memory still update at audio rate. Linear segments bypass pow(t,1).
- Skip curve reads for disabled LFOs; publish display phase once per block instead of storing every internal sample.
- Share four equal-power source pan coefficient pairs across all active voices and update only when the smoothed pan moves.
- Cache the legacy pre-filter drive gain/normalisation across voices and consecutive identical drive values.
- Hoist the oscillator transition exponent and sample cloud smoothing coefficient out of the voice loop.
- Calculate the legacy exponential attack coefficient only in the branch that consumes it. Skip unused vibrato sine evaluation while preserving the free-running phase.
- Avoid reconstructing an empty flexible-modulation graph when there are no assignments or old offsets/heads to clear; retain its existing reset path.
- Clear only the sidechain prefix actually used by a host chunk, and don't copy the modern-rack sidechain when that rack is unused.
- Walk the ordered MIDI messages once across bounded host chunks; supply both the original host-rate events to the rack and the existing 4× event positions to the synth.
- Extend denormal protection to the full audio callback including the host-rate FX rack and output limiter.
- Add a prepared-LFO reference-equivalence check to the existing unison suite and an optional native callback benchmark.

## Verification required before installation
The local development environment failed to start. Source edits are committed separately, but **none has been compiled, benchmarked or auditioned in this turn**. No executable or installer is released; do not merge into production before passing these checks.

1. Build Windows x64 Release using the existing `scripts/build-windows.ps1`, and run `ctest --test-dir native-vst3/build -C Release --output-on-failure`. Also exercise the source/sidechain MIDI tests, legacy/new preset recall, LFO automation and rack hot edits.
2. Run `SpaceInfinitySmoke --cpu-benchmark` from the Release build. It reports 48 kHz / 128 and 256 samples, idle, single seven-tap dual-oscillator lead, heavy 16-tap dual-oscillator chord, poly LFO chord, modern FX chord and overlapping releases. It prints mean, p95, p99, maximum callback time, average fraction of the real-time deadline, deadline misses and peak. Do not treat a faster CPU or different host as a valid before/after comparison.
3. For an identical baseline benchmark build, use the base revision and copy only `Tests/CpuBenchmark.h` and the corresponding include/CLI dispatch in `Tests/Smoke.cpp` into its temporary worktree; do not apply the DSP edits. Warm the same computer and run at least three times per revision under identical conditions. Compare medians of mean and p99, and check no active case produced silence.
4. Render equivalent patches and MIDI before/after at 44.1, 48 and 96 kHz with 64/128/256/512 sample blocks and variable block lengths, including non-centred/pan-automated sounds, per-voice LFOs, sample cloud, oscillator morph, heavy unison, FM, noise, legacy and modern FX, and note/panic events on chunk boundaries. Compare audio at matched levels; aim for null-equivalent samples except floating-point rounding and denormal behaviour. The LFO shape test uses 2e-6 absolute tolerance. Confirm latency and automation remain correct.
5. Install only a verified build and test FL Studio with editor open/closed, slow preset changes and multiple plugin instances, repeated fast notes, long pad release and plugin removal. A 128-sample buffer at 48 kHz provides 2.667 ms per callback before sharing the deadline with other host work.

## Remaining high-impact investigations
- Profile the legacy rack's always-warmed delay/reverb/compressor and modern rack separately. Disabling their processing immediately would change bypass history and automation transitions; add state-aware sleep/wake only after comparing tails, dry gain and fade behaviour.
- Make a controlled 2×/4× selective oversampling experiment, not an unannounced quality regression. Measure aliasing, transients, filter response, source/noise level, latency, automation and preset parity first.
- Profile the nonlinear ladder/acid filter solves, active voice iteration, wavetable addressing, sample reads, independent oscillator taps, rack convolution and GUI atomics separately; use SIMD/cache layout improvements only where measured.
- Preserve existing note allocation and release-pressure fade unless benchmarks and musical renders justify a different policy. Never delete held notes or cap requested unison silently to claim lower CPU.
- Report verified performance savings rather than an estimated percentage.

# Native-rate edge quality candidate — 23 December 2026

## Evidence from prior diagnostic run

GitHub Actions 51099461839, exact commit bf7beebf18130a2e828f2dab4829930c5feb30fc, matched 19 cases × 2 repeats × 42,694 callbacks per internal-rate setting.

| Native runner | 4x misses | 2x misses | 1x misses | 1x deadline-passing cases | 1x headroom cases |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows 2022 x64 | 14614 | 4406 | 0 | 19/19 | 14/19 |
| macOS 15 ARM64 | 9475 | 546 | 6 | 15/19 | 8/19 |

Equal-case mean callback time fell by ~70% at 1x on both hosted runners.
Peak-heavy overlap had 24 active notes (16 released), with two 16-tap
oscillator stacks per note. No tracked C++ callback allocations. Wall deadline
misses remain failures, not excused by runner load. Mac's six 1x misses
included a 13.82 ms moving-detune callback; the three overlap misses occurred
with no MIDI events, 24 active and 16 released. Added audio-thread CPU-time
measurement on macOS to separate actual work from time off-core.

Original Gin DSP reference probe 51102408049 compiled and ran on Windows; Mac
job cancelled without executing. Gin's 4x isolated oscillator still missed all
400 deadlines in each of four high-load repetitions, as did Infinity's
isolated table kernel. At 1x they were broadly comparable; Gin was modestly
faster at 2x. There is no evidence to justify replacing the entire oscillator
engine with Gin. No Gin source or assets linked in this candidate.

The 1x rate experiment flagged changes in the 120–500 Hz band for 22/123
Windows audio files and 24/123 Mac files, mostly A5 (880 Hz) single-note dry
fixtures. One dirty saw fixture at 48 kHz moved -47.33 to -33.75 dB relative
band energy, with only +0.064 dB RMS. This is below the expected fundamental
and is consistent with alias/spurious energy, not automatically improved
or reduced musical body. Existing 4x audio captures are the matched reference.

## Proposed oscillator architecture

Original (not copied) 32-sample symmetric Blackman-windowed sinc step
correction, fractional table resolution 256 per host-rate sample and
cutoff .42 cycles/sample. Normalize the integrated step response, retain
the original waveform phase and DC component, correct both rising and
falling edges; sum all nearby periodic discontinuities where they overlap.
Eager immutable 16 KiB table construction before the callback, no allocation
in the scalar correction. No per-voice downsampler, no voice-count changes,
no global quality switching while playing.

In the opt-in 1x diagnostic, plain unscanned, unwarped saw/pulse stacks may
use the correction. Legacy raw (Clean VCO disabled) and single-tap cases use
the enhanced correction; clean poly-unison crossfades continuously from the
existing fast PolyBLEP path over phase increments .007–.014 cycles/sample.
All warped/FM paths, other waveform families, nonlinear filters and saturation
remain unchanged at this stage. This is NOT a complete selective oversampling
architecture. A raw waveform's folded alias products will deliberately differ;
judge the legitimate harmonics and character, not PCM equality for this mode.

The ordinary production default remains exactly 4x. The dedicated CMake
option SPACE_INFINITY_QA_NATIVE_EDGE_DEFAULT is OFF by default and sets the
new 1x path only in explicit non-distributable CI builds. Ordinary state,
parameter IDs, presets, unison geometry and asset data are unchanged.

## Local oscillator checks

C++17 isolated core compiled and passed bounds, wrap continuity, duty-edge
continuity and Nyquist rejection locally. Across 84 coherent integer-frequency
FFT fixtures (3 host rates, 7 frequencies, 2 waves, 2 phases), worst
nonharmonic energy was -95.98 dBc; smallest improvement over the fixture's
standard PolyBLEP oscillator was 67.22 dB. Fundamental level stayed within
0.1 dB of the raw reference. See native-edge-quality-local.csv. These numbers
apply ONLY to steady-state isolated test signals, not the full synth,
modulated filters or actual listening. Python reporting compiled and passed
a synthetic integration fixture reusing archived audio and timing records;
that is not new native evidence.

## Native workflow / release gates

The same binary compares unchanged 4x, prior full-core 1x and enhanced 1x
in alternating mirrored order. Adds clean saw and raw pulse octave-up 24-note
overlap cases; verifies note allocation counts, records tracked allocations,
wall deadlines, p99/p99.9, raw deltas and Mac thread CPU timing. Preserves raw
PCM, harmonic-proxy metrics for dry tones and spectral review flags. Then
runs all native regressions and all 119 unchanged factory states with the
explicit QA candidate as default, rather than accidentally testing the 4x
production default. Results and failures are archived even when a later test
fails. Hosted ARM-native QA is not a test on an Intel Mac or FL Studio itself.

No package or deployment is permitted by this workflow. A good isolated
spectrum alone does not prove the synth is ready. Remaining gates: native
candidate actual callback/headroom improvement through release and moving
detune, inspect wave/warp/nonlinear differences and design appropriate
selective antialiasing, full compatibility/factory tests, host plugin/installer
testing, and level-matched dry/wet audition. Do not suppress actual deadline
misses or treat scheduling attribution as release approval.

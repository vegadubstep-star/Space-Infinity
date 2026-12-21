# Space Infinity 0.9.28 real-time investigation — candidate 1

Baseline: `ebf805e2f38e2148f35be90212158c2ee6ec4cd8` (verified 0.9.27 cross-platform).

## Source audit

- Production renders 4x internally. Both 16-tap oscillators and eight held notes can represent 256 taps per internal frame (1024 per host frame nominally). Octave stack modes multiply this further. No oversampling, unison, spread or antialias quality reduction is introduced.
- The existing SSE2 saw/pulse/smooth paths, fine-pitch polynomial and mipmapped bandlimited read paths remain. Target ratios were regenerated in every render chunk, even if detune and topology did not change. Cache the exact result using all ratio-defining inputs. Cache the base mipmap log2 by exact voice rate, preserving dynamic values.
- The renderer runs denormal protection in processBlock and renderBlock. The sample data publication uses a nonblocking try-lock but skips a voice on contention: a direct output discontinuity. Candidate adds a bounded fade from the last output and a recovery fade. This is not lock-free sample ownership, and dropped/retriggered notes during publication still need investigation.
- Sample block-start clamping destroyed legitimate playback overshoot (and could pin a one-shot at the end rather than allowing retirement). Only trim edits now clamp the cursor, with declick transition when repositioned. Non-looped samples declick at the final 1.5ms in output-time, before the synth layer mix. Refined non-periodic loops receive a small minimum crossfade when declick is on; the existing smooth-periodic seam path is unchanged. Original audition bypass is preserved.
- Existing adaptive release-pressure policy could fade audible released voices. Candidate restricts it to the normal quiet retirement threshold; do not treat a CPU improvement achieved by dropping audible voices as valid. This may expose substantial remaining CPU bottlenecks under overlap.
- No claims are made yet that the changes solve the user's CPU spikes. Source inspection is not a sampled CPU profile; current measurements and host tests are required.

## Measurement and gate

The diagnostic CI builds the same 0.9.27 baseline and candidate on each runner, using the same benchmark harness and final 119-preset bank. The version remains 0.9.27 internally during diagnostics to prevent accidentally distributing an unverified 0.9.28 installer. The matrix covers 1/4/7/8/12/16 unison, 1/4/8-note phrases, zero/high/automated detune, 44.1/48/96 kHz, 64/128/256/512 host buffers, dry overlapping releases, saw/pulse/table modes and forward/reverse sample one-shots and loops. It records each case's mean/p95/p99/max, callback deadlines and misses, signal RMS/peak/correlation/max adjacent step, plus selected longer WAV comparisons. Spectral-band delta and RMS-matched difference are reported without declaring perceptual equivalence. Existing native regression suite and factory audit are retained. Test clips are synthetic.

The candidate is not a release: investigate remaining deadline misses and audio differences, repeat profiling on representative hardware and test actual FL Studio VST3 playback, record audio and underruns. Native processBlock harness is not a DAW test. Apple Silicon CI exercises only the actual runner architecture, even for a universal build. No commercial-ready label until real-world validation. This candidate does not yet implement complete lock-free resource publication, SIMD ARM64 extensions, a sampled profiler trace, or a fully measured DSP redesign.

# CPU optimisation — stage 2 (2026-12-17)

Based on the CPU-hotpath branch at 785bf1e207250633ee049b5726b86aab0faa1953.
Production remains at the original 4x render factor, with no preset, plugin ID, UI or state-format change.

## Changes
- A stable active-voice list avoids visiting all 24 idle voice slots on every internal sample. MIDI timing, release fades, free-running idle phase accounting and voice mixing order are preserved.
- Unwarped, non-drifting pulse unison has a two-tap SSE2 fast path and scalar fallback. Other waveforms, PWM/drift and custom tables retain their existing paths.
- Stereo analogue ladder, acid and character filters share only computed coefficients. Their histories, nonlinear solver, number of iterations and drive remain independent.
- Studio delay caches its high/low-pass coefficients until smoothed settings actually change. The delay and smooth flanger skip expensive work only after the complete ring has been overwritten below 1e-12 and, for the delay, all filter memories are quiet. Smoothers, ring clock and flanger phase continue. Significant incoming audio wakes them immediately.
- Studio multiband compressor caches static band makeup gains.
- Test-only 2x oversampling selection at preparation time, with sample rate, MIDI offsets, sidechain upsampling, latency and scope decimation derived from the chosen factor. The shipped/default factor is still 4x; no user-facing quality switch.

## Verification
`g++ -std=c++17 -O3 native-vst3/Tests/CpuStage2Core.cpp -o cpu-stage2-core && ./cpu-stage2-core`

Passed locally with GCC: 204,800 simulated voice samples and randomized MIDI boundaries; 400,000 SSE2 pulse tap comparisons (maximum absolute difference 0); tail tracker boundary/wake tests; 160,000 stereo samples per filter family (maximum difference 0). A second local run using frozen pre-change AnalogueCircuit.h and CharacterFilters.h as the reference also returned 0 for all three filter families; the optional COMPARE_BASELINE macro expects those source snapshots in native-vst3/baseline/ and is not enabled in the normal test target.

These dependency-free tests do not exercise the full plugin, JUCE controls, actual delay/flanger impulse responses or FL Studio. No claimed whole-plugin CPU percentage or Windows binary. A Windows Release build and host testing remain necessary.

## Full plugin benchmarking
Run the Release SpaceInfinitySmoke executable twice with `--cpu-benchmark` (4x) and `--cpu-benchmark-2x` (2x). Compare p95, p99, deadline misses, peak and host-reported latency for the same patches/settings. Include 44.1/48/96 kHz, 64/128/256/512 samples, both UI closed and open. Confirm MIDI/controller timing, automation sweeps, pitch/glide, rapid retriggers, pedal sustain, tails/tempo changes, preset recall, aliasing and level-matched listening. Treat 2x as experimental until those tests pass. Profile modern modular FX separately; do not bypass reverb/convolution tails merely because voices are idle.

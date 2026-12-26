# FigBug engine import — experimental, isolated

Daniel explicitly requested the FigBug/Wavetable basic oscillator/unison engine, prioritising eight voices per oscillator, with Infinity's existing analogue/ZDF filter and A/B Melt, UI, modulation, presets and effects kept separate.

- Wavetable source: https://github.com/FigBug/Wavetable (commit 841805a1e28a001f7531c777086463697ad4fd8e). Original BSD-3-Clause licence in Wavetable/LICENSE.
- Actual oscillator implementation is in its pinned Gin submodule: https://github.com/FigBug/Gin/tree/b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53. Original BSD-3-Clause licence in Gin/LICENSE.
- Snapshots are source only; line endings normalised. No upstream GUI, branding, preset bank, WAV files, or other separate-licence wavetable content imported.
- The original eight-voice implementation is compiled directly via FigBugOriginalCore.h (standalone dependency/table storage facade). Upstream render and unison methods are included verbatim. The voice source shows sequencing and original fixed eight-phase array.
- FigBugWavetableEngine.h is the adapted native-rate, fixed-phase/optional AVX2 prototype. Its direct Gin pan/detune/level distribution is preserved, but the interpolation, phase precision, table selection and automation-smoothing changes are not bit-identical to upstream. Neither path is yet connected to SpaceInfinityProcessor.
- Original-core smoke tests use generated synthetic bandlimited fixture tables, two oscillators, 24 overlapping voices, eight physical unison phases per oscillator, animated detune. They do not test Infinity's existing filter, full modulation, FX, host, project recall, or factory presets. The fixture's held overlap is a workload approximation rather than actual envelope release.
- Windows and macOS standalone qualification is separate from full installation QA. This branch must not be distributed as the release until real VST3 integration, validation, and third-party notices are included in the installer/manual.

Local Linux results (26 Dec 2026): original-engine first pass had zero misses across 2,880 timed callbacks; the repeat strict pass showed four wall-clock misses across 2,880 callbacks despite median times of 0.104–0.214 ms. Shared-runner scheduling or DSP spikes are not yet distinguished. Do not declare deadline qualification until repeatable integrated Windows-host results are available.

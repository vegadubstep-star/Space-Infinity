# Scoped actual warp automation continuity and native dependency investigation

The previous measured packed result and input-to-output step timing are in
[NATIVE-CLEAN-WARP-PACKED-RESULT-0928.md](NATIVE-CLEAN-WARP-PACKED-RESULT-0928.md).
The 96k native-rate overlap still substantially exceeds its callback budget.
The top30 moving PCM steps cluster exactly at the inferred delayed global
automation edit: distinct from oscillator steady-state aliasing and not solved
by faster interpolation. Original 4x also exhibits the same clustering.
Do not target this with blanket high-cut/EQ, saturation, reduced taps or tails.

Explicit [qa-warp-continuity] runs only this CI-injected research, never the
normal default or installer. Existing packed clean saw warp waveform C
unchanged; legacy original 4x independently evaluated, guarded LOD OFF.
Two **independent** candidates, not combined:
- S: continuous 2ms cubic smoothstep transition at the original internal sample
  rate for the block-global clamped clean mirror/PWM amount only. Same-target
  host chunks do not restart; retarget from current value, exact endpoint;
  first value/raw/FM/sub-FM/nonwarped paths and mode changes immediate as before.
  No extra audio buffer/latency, no note LFO, per-note warp envelopes,
  oscillator phase, gain, or taps reduced. Global automation response is
  intentionally changed by up to 2ms, and retarget slope is not guaranteed
  continuous; not equivalent to production moving audio or arbitrary
  sample-offset automation. The 2ms choice is research, not default.
- D: independent CPU hypothesis, enable the previously tested 4x dependency
  proof for native HQ research with clean warp: local targets detune/scan/
  attack/cutoff/warp can leave other grouped controls and note kinetics shared
  exactly; local per-note fields remain, local cutoff prevents shared cutoff,
  unknown configured route forces fallback. Not a control-rate or quality cut,
  no extra smoothing. Same actual algorithm/coverage as prior proof, but
  native context needs PCM and timing evidence. Additional case47 uses an
  independent local mix LFO (target8) to verify conservative fallback.

Standalone C++17 GCC -O3 -ffp-contract=off, 7,130,000 samples of supported
mode endpoints, monotonic bounded slew, repeated targets and rapid retarget
across 44.1/48/96/192/384k internal rates passed. Actual source injection
anchored to verified exact parent, Python syntax checked. Native MSVC,
processor timing and sonic outcomes remain **unknown** until new artifact.

Same binary C/D/S/S/D/C on native at 48k128 and96k256, scenarios46 held,
44 moving amount/detune every4 blocks and note-local LFO, 47 same plus
local mix LFO. Original full4x separately C/S/S/C both rates, held/moving.
2250 callbacks/case/pass (6 seconds); actual full16x2, 24 incl16 tails,
zero traced allocation/delete, p50/95/99/99.9/max/misses/slack/raw cycles.
Repeated same-mode PCM exact, C/D all exact, C/S held exact and moving must
intentionally change. Separate untimed count passes check full16 original
or analytic vector coverage, D control frames and note visits in case44 and
zero on case47 fallback, S nonzero transitions/advances/completions and exact
sample duration, held zero. Stationary 84 C/D and 84 C/S native pairs and
168 full4x C/S pairs exact. Raw captured diagnostics retained. Log reported
plugin latency for each case. Compare step distributions at actual delayed
automation edit and neighborhoods, excluding note windows, compared to
interior and whole waveform. Predeclared research target edit RMS and p99
at least 25% lower without >5% whole max or interior p99.9 regression, <=.5dB
RMS/mono, <=.01 stereo correlation and <=2dB 8–16k shift. These are recorded
hypotheses, not replaced release gates, failed criteria remain visible.
Not an alias decomposition, no subjective/DAW proof; all established
regression/factory/CPU/sound requirements and 4x production remain.

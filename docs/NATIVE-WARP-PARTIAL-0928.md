# Field-level native clean-warp dependencies and held exact phase packets

Explicit [qa-warp-partial] CI-injected Windows-only research. No tracked
production processor changes; the full 4x release path and all ordinary
regression/factory/release gates remain. Previous actual result:
[NATIVE-WARP-CONTINUITY-RESULT-0928.md](NATIVE-WARP-CONTINUITY-RESULT-0928.md).
2ms clean mirror/PWM global slew met targeted actual native click metrics,
but not the full4x criterion, and all 96k full-overlap callbacks remained
late. Use the same intentionally smoothed experimental sound for every
tested mode, no hidden quality cut. Prior FM/scan/nonlinear gaps remain.

D is prior partial dependency proof + S global slew; E adds only:
- Fine proof for local targets mix8, resonance10, noise11, widthA/B12/13.
  Compute mix and bodyMixer locally when modulated, resonance and width in
  original per-note expressions, noise without shared noise when local.
  Other grouped controls/kinetics retain original proven dependency
  rules. Unknown routes incl sustain16 fail closed. All note LFOs, filters,
  envelope state, taps, stereo, release and motion still advance every
  sample.
- Block-local per-note/oscillator phase step, support and inverse packet
  only if original full16 positive packed warp route, original ratio ramp
  settled at block start, zero local detune offset on that frame, and
  exact rate+detune key; invariant geometry/rates by same callback. Cache
  rebuild if pitch changes incl MIDI; no phase/amount/level/stereo
  cached, no allocation, no approximate reciprocal. Fallback original
  packed route during local detune or moving ramp. Packet is independent
  of field-level proof. Fixed storage ~20KB for 24 voices x2 on stack.
  Prior ordinary code not modified.

Standalone actual GCC AVX2 injected WarpProbe compiled and 300k full-stack
comparisons exact including keys changing and phase, mid/side. Also 1M
random exact original shared-control field/mixer checks; noise uses
original direct local path. Synthetic kernel only 5.15–8.26% median held
gain, near zero on moving hence conservative held-only reuse. Dense
smaller cubic table rejected (slower 15.5–30.5% at all 72 medians).
MSVC, actual processor correctness/performance remain unknown until CI.

D/E/E/D each 48k128 and96k256, same binary, plus S-only reference once at
each rate to establish D+S composition. Cases44 moving dual mirror/PWM
with detune and local retrigger LFO,46 held,47 local mix route,48 local
mix+width+resonance+noise,49 additional unsupported sustain route.
2250 callbacks per case/pass, full16x2, 24 incl16 releases, zero
new/delete. Each repeated mode and both D/E must be exact PCM to S at
same rate and scenario; 168 stationary pairs exact. Separate untimed
coverage: D shares case44 only; E 44/47/48, case49 fallback, exact
held packet hits>1M and build count positive, both modes route and
slew counts identical. All step distributions and audio metrics plus
raw traces, p50/95/99/99.9/max/deadline slack/misses. S one pass not
paired timing; no comparison to production equivalence. If E fails or
doesn't improve actual worst-case, don't adopt. Original full gates
unchanged; Windows first only once real CPU and sound targets pass.
No paid service, no user installer or claims of DAW/subjective proof.

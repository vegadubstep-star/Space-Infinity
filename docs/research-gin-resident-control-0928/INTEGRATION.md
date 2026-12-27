# Integration contract, not a processor patch

Repository source pinned to 52809ea069c0cea75502e16238e0ffc1935b442e.
Reference remains actual diagnostic mode 71 (4x Gin bounded cohort time tile).
Mode 111 single-cutoff scatter was slower on all six actual cases; do not
stack it onto this candidate. This resident prototype transposes multiple
coupled control states once per tile, rather than packing/unpacking just
cutoff at each age. It is not a production engine selector.

## Actual source insertion map

The authoritative original prefix is PluginProcessor.cpp lines 1892–2040
and synth-only continuation lines 2140–2158 at the pinned commit. The
authoritative generated tile is inject_gin_cohort_tile_0928.py (ginTileGroup,
ginTileLength) followed by inject_gin_prefix_tile_0928.py (mode 8 reference
adds profiling only). Preserve all actual source/post-primary code from the
tile script. Do not replace with a simplified stand-alone synth, and do not
call packed-cutoff injector merely to supply these helper files.

- tile start: retain ginTileLength proof and all existing original fallback,
  add a **whole-tile**, before-mutation proof of prepared curved filter,
  prepared curved amp and musical-tail eligibility, exact duration controls
  and no sharing cutoff, fixed relevant smoothing context, exact pitch and
  local LFO dependencies. Curved filter condition:
  `upgraded||filterHold>0||filterContour`; curved AMP condition is
  `curvedAmpActive`, plus the original released/declick/MusicalTail route.
  Never skip nonqualifying lanes or force a dirty parameter into a guard.
  Initial scope requires no local attack override, or reproduce actual
  ampWithAttack for affected lanes (not currently implemented). Generalize
  the cutoff helper's shared cutoff behavior or fallback at the entire
  group's age, without double-advancing lifetime controls. The helper's
  finite-state/phase preconditions are necessary. For 5/6/other primary
  filter routes retain actual frame fallback until separately proven.
- initialize preparedNoteKinetics and preparedNoteMask exactly as original
  prior to first use, cache timing by original exponent, retain
  `kinetics.amp[size_t(voiceHasSub)]`, and update lane times on every
  hasSub change; voiceHasSub is distinct from voiceSubLevel.
- import/export fields from actual InfinityHotVoice (VoiceState.h):
  filter/amp=curvedFilter/curvedAmp, tail=musicalTail, coeff=filterCoefficients,
  smooth=smoothFc, env, life=lifePhase, noteSeconds, pitch, note (int→double),
  glide=glideProgress, glideStart, cachedExponent=cachedPitchExponent,
  cachedPitch=cachedPitchRatio, drift, cal=cutoff calibration, tuneA/B
  calibration, sub=subEnvelope; rateA/B=idleRateA/B, exactCutoff=cutoffRatio.
  Avoid exporting stale coefficient states, envelope fields, phase, rates
  or cache after a fallback. Do not mutate note/generation ownership.
- age start: actual LfoFrameMemo, routeDynamic(...,3,oldEnv), local/shared
  controls, levelByVoice, prepared kinetics, old pitch and sub must read
  resident current lane values (not stale Voice members). Preserve LFO
  memo keys/order and original note-local route arithmetic. Use lane-specific
  sustain, filter modulation, pitch modulation and pitch envelope offset,
  not a common value where the real processor has different values.
- step resident filter then life/cutoff (key tracking uses pre-glide pitch)
  then actual coefficient update with same stereo/signature context. The
  bounded cutoff path deliberately leaves cutoffRatio unchanged, including
  shared scalar cohort cache, which can resume exact queries after a flush.
  Do not claim bitwise equality with legacy libm.
- original body mix, transition morph uses *old* noteSeconds; increment
  exactly once per age; preserve layerEnvelope.tick, widths, original
  per-note gain; then original curved amp or musical tail per released mask.
  Preserve lifecycle/retirement proof and no newly early retire threshold.
  Current prototype increments noteSeconds in pitchAndDrift; move to its
  original position at integration time, not twice.
- original pitchEnvelope.next is independent of glide but only advances
  when actual pitchAmount/source guard is true. Do not skip it. Glide,
  drift RNG, pitch cache, freq, rateA/B are resident. Actual freq is used for
  subPhase and weightPhase continuation (independent of audible gain, retain
  all BLEP and oscillator arithmetic, foundation and fades). Avoid
  recomputing rates or copying whole Voice state every age. Export
  current scalar values needed downstream directly from resident arrays.
- existing GinDeferred, eightNotesTile and exact bounded optional source
  policies; keep A/B accumulation/phase hints, signature, melt, sub/noise,
  both primary/secondary filter states and ZDF fallback, postCircuit, final
  voice ordering, gain match and all FX/tail behavior. Never use source or
  filter rate reduction to hide a performance deficit. Flush phase, resident
  lifetime/control and downstream bank at original MIDI/generation/host
  boundaries and any failed eligibility proof. An unexpected invariant
  failure must be a test failure, not silent audio.
- use MSVC-compatible AVX2 separate TU or compiler dispatched target guarded
  at runtime, strict floating point and original baseline TU ISA. Header
  inline GCC test is not proof of compatible Windows dispatch. No heap,
  locks/workers or new latency. New selector only; do not change legacy
  default, factory states, preset IDs or saved state schema.

## Acceptance before promotion

Build actual source locally with the exact injection chain, including full
anchor verification, inspection for stale reads of env/pitch/sub/coef fields
and no double advancement. Require direct differential at MSVC and actual
six-case 6.4s mode 71/reference vs new mirrored timing, separate count pass,
positive full 24 active/16 release and actual resident group-age coverage
and original source/tail/melt coverage, zero invalid/fallback within eligible
groups, zero tracked allocations or invariant failures, all raw hashes and
actual 71 reference full prior hashes; same-mode exact repeat, cross-mode
strict waveform/phase/step/RMS/mono/stereo/band/latency/lifecycle screen.
Measure true callback p99.9, max, misses plus stage times only in count
passes. A local control-subset speedup cannot be extrapolated to a release;
the prior 4x 96k/128 full mean is ~4.84x its deadline, and even eliminating
all sampled prefix operations cannot meet it by itself. Need actual broader
resident/fused source-to-tail gains and full warm bank / legacy proof.
Do not push this local research or archive alone. No paid/duplicate workflows.

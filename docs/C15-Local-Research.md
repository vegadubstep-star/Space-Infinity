# C15 local research — not native verified, draft branch only
22 December 2026, 16:07 UTC. Source base C14 commit 8ea055107b198215a9ba116f078c71b995d5800a. C14 run 51101995287 Windows failed baseline compilation due mixed C13/C14 test headers; correction staged in ../candidate14-research/build-remediation; Mac still running. Do not dispatch duplicate workflows or package before gates.
 
## Cross-note SIMD transpose evidence
../candidate14-research/packet-transpose/PacketTransposeProbe.cpp and results.csv: actual-type internal source/voice pipeline proxy, not native plugin nor a full callback. Eight MIDI note lanes at a time; vector-register transpose retains actual 16 tap order, independently updates 16 real tap phases on each oscillator, with exact float accumulation. 491,520 exact internal stereo frames vs actual existing PositiveSaw16 across 44.1/48/96k and 4/8/13/16/24 notes. 6,389,760 scheduled note frames (16+16, 4x). Both packet styles match all observed phase/Signature/envelope/release/voice states. Existing sparse positive path is mathematically reassociated and not bit-identical; observed proxy max audio error 3.72529e-8, null -137.917dB, circular phase error 6.595e-14; release and envelope state identical.
24 actual timings in four rotated repeats: vector packet median mean gain 24.910% vs positive16 (24/24 improve), 20.161% vs current sparse (24/24), 10.870% vs scalar transpose (24/24). Median p99 gain vs positive16 25.548%, vs sparse 30.003% (20/24 improve; substantial OS variation). 24-note 48k128 held mean ms positive/sparse/scalar packet/vector packet: 2.377704/2.201188/2.421056/1.756170; p99 5.682282/6.994125/11.139862/6.266964; max 6.032720/11.273473/18.698659/8.405765. Event mean 2.536324/2.097091/1.823316/1.648154; p99 14.487752/5.172246/4.280892/3.945176; max 17.474274/6.100954/5.568840/4.124947. Still above 2.667ms p99; no claim of full deadline stability. Actual C13 instrumented stage fractions (separate timing build, 48k128 full16+16 held saw): Win A+B 28.4%, VCA 12.6%, envelope/pitch 9.8%, synth prep 8.7%; Mac A+B28.3%, VCA12.5%. For table, oscillator Win41.8%, Mac47.8%. End-to-end need additional note-level optimizations; kernel acceleration alone insufficient.
 
## Local original wrapper tests
packet-native/native-vst3/Source/PackedNotePacket8.cpp implements exact double-lane AVX2 transpose for packed tables and positive saw. Standalone table wrapper ran 1,000,000 exact note frames and 16,000,000 tap updates per tested alternative; saw wrapper **1,048,576 exact note frames, 16,777,216 phase/tap advances**, variable rate/gain/existing raw & side, canonical sum order. Both compiled locally using existing standalone headers; this is not a native JUCE build.
 
## Draft native integration
packet-native/ is a draft, not compiled natively, not pushed. C14 production default mode remains unchanged, ARM existing path retained with preprocessor guard. x64 mode4 test-only, runtime AVX2 detection, >=8 dense note voices, only positive full16 both oscillators, clean saw or built-in table, no modulation dependencies/warping/sample/FM/filter mismatch, level matching or prefilter drive; no sparse shadow bank; full phase/amp/gain and exact original order. Per-note fallback handles remainder. Native test Candidate15Smoke.h collects 27 ABBA pairs full16+16, actual 8 and overlapping maximum 24 active/16 release, with exact scalar/packed prior vs packet AND separate current sparse default tolerance gate. No changing persisted parameter IDs, no 4x/tap/release reductions. Current draft factors shared note generation/finalization helpers on x64; may affect compiler/code layout even when diagnostic mode off. Must validate exact default WAVs, all regressions, 119 inputs and audio hashes, full targeted 287 rows and full matrix, actual packet tap and voice counts, zero allocation instrumentation, and compare complete same-binary ABBA timing on native hardware. Need adapt profile instrumentation (duplicates ARM/source region and helper anchors), add runner mode dispatch and workflow only AFTER reading C14 complete native evidence; do not push draft prematurely. Need broader note-level common control/VCA/filter/mixer work to meet worst-case. No production tonal revoicing, no listening/DAW playback, no actual verification of subjective warmth or stability. 
16:08 UTC: fixed inherited C14/C15 diagnostic comment bug that consumed both unison setters; both now set and assert actual 16 count before timing. C14 build remediation additionally contains the fixed C14 native diagnostic header, docs, and workflow. 

## 17:58 UTC continuation, 22 December — C14b Windows still running
Verified C14 Mac artifact 17572008482 from run 51101995287, actual archive SHA256
7b861e155a24c9303de5ae22a27177c1acb9089f264de7be28df74d1fe29ea18 and successful ZIP CRC.
110/110 native tests, 119/119 inputs and all 1122 section audio SHA exactly
match C12; all 54 default stress WAVs exact, sample event windows unchanged.
**287 targeted rows**, 123 failing rows,
26,584 -> 23,375 deadline misses; median p99 improvement 17.484%,
18 repeated baseline/candidate ABBA rows median mean improvement 0.537%,
p99 5.737%, p99.9 6.653%. At 48k/128, 2.667 ms deadline, 24 live/16 release:
saw p99.9 4.815 -> 4.4485 ms, misses 147 -> 529; wavetable p99.9 8.19204 -> 7.03575 ms, misses 2196 -> 2203. Fails end-to-end acceptance.
ARM experimental kernels 3/36 exact only, max abs error 8.94e-8; default remained exact old paths. No release from this evidence.
Offline corrected warm analyzer on the actual 126 WAVs produced 108 matched
pairs. Pair-alternate B median body +0.00024 dB, 120-500 Hz side/mid
+5.681 dB, correlation -0.00691, crest +0.1348 dB. Does not prove audible
warmth/fullness; no human audition/actual DAW performance.
C14b run 51120120440 exact baseline built and timed, actual candidate native
build completed; targeted candidate render still in progress when checked.
Do not move the active branch until this run is terminal and evidence is read.

C15 draft instrumentation now supports split x64 note continuations, original
ARM path, and packet oscillator timing; checked all exact insertion anchors
locally. Runner maps note-packet to actual new smoke argument. Full baseline
source/test/CMake restored before each build, both native architectures configured.
C15 draft currently assumes C14b baseline; if C14b Windows default PCM is not
exact, do NOT promote this draft without remediating that regression and
selecting the last verified exact baseline instead.

New ARM diagnostic-only canonical four-note packet (saw/pulse/top-mip table)
compares against the actual positive16 and packed mip0 source and decomposes
legacy scalar/paired NEON stage differences under native compiler contraction.
Native ARM executable not compiled or executed in this Linux workspace.
No ARM dispatch change. Existing x64 experimental mode 4 remains off by default.
Timing is kernel-only; not a claim of callback headroom.

## Independent controlled multirate research (not release)
See docs/research/probe.py and results.csv/results.log for 51 measured offline
pairs. Whole source reference uses original Ensemble geometry, full 16+16
taps, 1/8 notes and overlapping 24 at 48k, 44.1/48/96k. Ref 4x vs source 2x
with a 65-tap halfband reconstruction feeding the *same* 4x note-level filter,
envelope and simple nonlinear colour model. 8 host samples latency aligned
offline; actual causal timing, JUCE IIR resampling, plugin-specific table
assets, audio-thread performance, FM/warp/feedback, true native spectra and
human audition are NOT validated. All 51 differ; relative null median saw
-51.324 dB, pulse -50.603 dB, synthetic table -44.727 dB; worst -45.309,
-47.077, -36.141 dB respectively. Body differences small (median +.0018,
+.0014,+.0019 dB); upper-air median -.0899,-.0862,-.0983 dB. 4x high-rate
residual median -44.23,-44.02,-39.42 dB. Not bit equivalent: even though
actual source-tap eval count halves, no proven callback gain after FIR
and latency. Do not adopt as hidden reduction; retain full 4x for current
release, do not select this experiment without separately versioned and
objective/native/audible validation and Daniel's authorization.

## Further evidence at 18:06 UTC
C14b Windows native build, exact baseline and candidate timings, targeted
comparison, all 54 default stress WAV equality, event trace, sample event
analysis and repeated ABBA steps succeeded according to actual job status.
CTest still running; no conclusion claimed for timing totals, factory or
installer until the actual artifact can be downloaded. Diagnostic success
of compare step means completed analysis, NOT zero deadline misses.
Current C15 draft is saved on codex/realtime-0928-c15-draft only, no Actions
push triggered; promote only after reviewing terminal C14b evidence.
Added the two existing six-second rapid-chord fixtures (48k/128, saw and
table, actual 16x2, 24 active/16 releasing, 2250 callbacks per trial) to
the original 18-case ABBA. The native harness will require 20 rows, actual
coverage and tracked allocation zero, raw per-trial stats plus total
callbacks, misses and p99.9 trial range; unchanged targeted/full stress
matrices. This is not a completed native test yet.

### Further exact wavetable addressing research
research/common-mip/ contains independent AVX2 probe built locally with
-O3 -mavx2 -ffp-contract=off, actual PackedTable16Scalar source as baseline.
For a group of 16 fractional LODs, the monotone clamp and float conversion
of cached min/max log ratios proves when all use identical integer mip
pair. Select common table bases once; preserve individual double phase,
float LOD fraction, two-mip interpolation, frame interpolation, actual
tap count and original accumulation. No quality or pitch compromise.
At mip boundary or top mip use old implementation. Two versions each
passed 1,000,000 exact note stacks / 16,000,000 actual phase taps
(including 561,840 common and 438,160 fallback in randomized and exact
boundary cases). Actual 40 local kernel combinations 8/24 notes, 5 base
rates, held/moving pitch and 0/.37 frame morph, two ABBA repeats each.
First wrapper median mean +11.53%, p99 +7.44%, max +9.31%; common-only
24 rows +14.01% mean/+12.12% p99, fallback-only -7.59% mean.
Revised caller-level direct fallback median mean +12.87%, p99 +7.33%,
max -1.17%; common-only 24 rows +13.94% mean/+15.01% p99, max +1.82%;
fallback-only 8 rows -2.71% mean, p99 -42.26%, highly variable host.
No native callback evidence or production adoption; need conservative
min/max ramp caching at actual control boundaries and repeat native
end-to-end performance against exact C14b. Source test is GCC prototype,
not MSVC/NEON implementation. Keep C15 production default unchanged until
its independent native diagnostics pass. Do not stack unverified changes.

### Held detune is not the same as automated detune or note overlap
Actual original archived full native comparisons, 12 matched rate/buffer
conditions at 8 MIDI notes, dry saw with 16 requested taps on both:
initial baseline fixed .75 vs zero detune median mean change +0.28% Windows,
-0.01% macOS; in second full comparison baseline -0.05% Windows, +0.16%
macOS. Older candidates respectively -0.07/+0.01% and +0.02/+0.92%.
These sequential hosted measurements are not new C14 or C15 results; the
small mean difference in these tests does not support a general claim that
a held detune position itself causes a huge cost increase.
Actual C14 Mac 48k/128 six-second scenario23: 49 callbacks with MIDI events,
2201 steady no-event, 2156 overlapping no-event. Saw 513 after misses
without events vs 16 on event callbacks; table 2156 after misses without
events vs 47 on events. All 2158 after full-polyphony wavetable callbacks
missed. Sustained full note load, not just reset or MIDI scheduling, is a
demonstrated bottleneck. No hidden voice/tail cuts.
C15 ABBA expanded from 20 to 32 cases: adds 12 short matched conditions
at 48/96k, 128 buffer, eight held MIDI notes and 16+16 taps: detune zero,
maximum, and repeated host parameter automation for both saw and table.
Existing .75 held rows and shared vs local modulation retained; two
six-second rapid chord cases unchanged. Native tests pending; compact
percentile sample size remains limited, long overlap captures 2250
callbacks per trial. No duplicate workflow.

## C14b terminal Windows evidence, 18:50 UTC, 22 December 2026

Actual GitHub run 51120120440 completed success, job 157863210073.
Downloaded artifact 17580209833; SHA256
58d4f324e2085945ee864bcf87333ffa5813c4d0006c082e15b2d49227567586,
verified archive CRC. Windows: 108/108 native CTest passed (316.62s);
119/119 factory native audits, all original input SHA256 and 1122
channel/section audio hashes identical to candidate 13. All 54 baseline
and candidate WAV files exact. These are not performance passes.

Targeted 287 rows: 176 failed callback cases, total misses 50900 -> 52190.
Median gains mean -1.124%, p99 -0.714%, p99.9 -0.275%, max -0.400%.
ABBA 18 rows median mean -0.162%, p99/p99.9 +8.170%. At 48k/128,
16+16 taps, overlap scenario 1, 24 active/16 releasing, saw mean
3.83164 -> 3.90842ms and p99 5.2328 -> 5.3344ms, 71 -> 71 misses;
table mean 5.37731 -> 5.49564ms and p99 7.4412 -> 7.5044ms,
86 -> 94 misses. Available callback budget 2.66667ms. These timings
include scheduling noise; the repeated same-binary isolated mode trials
are decisive evidence NOT to choose either packed path by default.

Same-binary x64 mode 2 (packed scalar load) vs mode 1 (prior adjacent):
9/9 PCM parity, median mean -2.298%, p99 -2.483%, p99.9 +0.837%,
max +6.212%; total misses 11813 -> 12385. Mode 3 (packed gather):
9/9 PCM exact, median mean -3.156%, p99 -1.080%, p99.9 -1.179%,
max -2.996%; misses 11874 -> 12486. Explicitly restore the measured
prior adjacent mode as production default on x64, avoid constructing
packed bank in mode 0/1; modes 2-4 remain diagnostic only. Native C15
same-binary packet tests now use mode 1 as baseline (plus separately
sparse saw comparison). C15 paired baseline remains actual C14b commit
8d7c4c1367cb39901d66d55ed31f18961f213105, whose default is packed, so
reversion is itself measured and all default 54 files must remain exact.
No reduction of 4x, count, release, waveform, interpolation, gain,
width, or audio-rate modulation. ARM default untouched.
No release or payment authorized by this diagnostic evidence.

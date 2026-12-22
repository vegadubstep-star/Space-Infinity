# C16 research draft — 22 December 2026, 19:07 UTC

**Not a release, not a new diagnostic workflow.** Actual C14b Windows run
51120120440, commit 8d7c4c1367cb39901d66d55ed31f18961f213105 succeeded as
a diagnostic. Artifact 17580209833 SHA256
58d4f324e2085945ee864bcf87333ffa5813c4d0006c082e15b2d49227567586 verified
CRC. Native 108/108 regressions, 119/119 factory safety checks, 1122
channel/section audio hashes and all factory input hashes identical C13;
54/54 default stress WAVs exact. **Fails actual deadline gate:** 176/287
targeted cases, 50,900 -> 52,190 misses. Same-binary test of C14 packed
mode 2/3 exactly preserved PCM, but both increased mean cost and deadline
misses against previous adjacent mode 1. Do not deploy either by default.
C15 commit 3e6376fe04612e35037b97cb35b25bcfd53c5905 restores the prior
exact adjacent default on x64 (no packed bank construction in modes 0/1),
with new experimental cross-note packet paths separately tested, full
native regression, factory audit and unchanged 4x/tap/tail quality.
Actual new run 51141326926, native jobs 157937531695 Windows,
157937532473 Mac. Windows baseline build passed; timing underway at
19:05, macOS queued. Do not restart or overlap it. C15 diagnostic tests
are not release gates. Standard runners on public repo; no paid services.

## Actual factory CPU triage

The existing 119 PASS means its safety checks passed, not that the CPU
was under deadline. The actual test code renders dry at 48k/256, three
registers, and 4-note chords for polyphonic non-bass/acid (26 of 32 leads,
26 of 26 pads); retains original preset parameters. Prior mean/max
explicitly excluded initial 0.25 seconds. Budget 5.333ms. Actual Windows
C14b factory chord results:

| Category | Chord fixtures | median mean realtime % | warm max > 5.333ms | mean >100% |
|---|---:|---:|---:|---:|
| Pads | 26 | 90.370 | 19 | 3 |
| Lead | 26 | 64.031 | 10 | 0 |
| Pluck | 19 | 57.027 | 2 | 0 |
| Stabs | 9 | 55.945 | 0 | 0 |
| Arps/Sequences | 5 | 54.018 | 1 | 0 |

Glass Sanctuary 104.803% mean chord cost. Silicate Air 9.844ms maximum.
These are actual warm-region max/mean against nominal block size, not
deadline miss counts/p99.9. Need start-inclusive timing and actual final
partial-block budget. See C14b-Windows-factory-triage.csv/.log: all 561
fixture sections / 1122 audio hashes, exact native input provenance,
body/brightness, correlation, peak data. Category outliers to audition,
NOT defects inferred from stats: Whiteout Signal lead (3.359dB chord
body/presence), Nebula Strings pad (0.938dB), Ion Striker pluck (-0.411dB),
Chrome Siren stab (-0.593dB). Highest brightness may be intentional.
Do not alter any original 119 input state or preset identity on statistics
alone. Separate optional revoicing only with proven musical improvement.

Native-vst3/Tests/SoundQualityAudit.cpp draft adds complete measured
callback history with preallocation before processing, captures onset and
release as well as warm area, actual block budget including short final
block, p50/95/99/99.9/max, miss counts and event vs non-event misses. Old
warm metric math and audio/render/fixture inputs unchanged. Timing
metadata only. Native compilation and exact prior audio hashes required.
No CPU acceptance threshold relaxation; final release gate must inspect
full timing fields and fail closed on misses even if safety PASS. Existing
full controlled real-time matrix remains essential.

## New original exact built-in table layout experiments

mip-pair/ independent GCC AVX2 -O3 -ffp-contract=off research compares
actual prior AdjacentTable16 source to two mathematically exact layouts:
(1) padded 520-float per mip (append wrapped 8-sample guard; no wrapped
pair branching), (2) 9 padded pairs per frame, interleave each adjacent
mip at each phase point, four float unaligned vector loads per tap group,
transpose into original arithmetic order. All original mip fractions,
frame morph, double phase, accumulation order, stereo and 16 contributions
retained. Top mip 8 duplicates itself for safe guard only, no changed
harmonics. Original raw float table stays immutable. No callback memory
allocation in standalone kernel.

Each alternative matched prior **1,000,000 exact stacks / 16,000,000 tap
advances** incl forced phase wrap and LOD boundaries. 40 local combinations
8/24 MIDI notes, 5 pitches, held/moving pitch, 0/.37 morph, 2 rotated
A/B/C/C/B/A repeats, 120 x 512 internal frames per iteration. Measured
median gain vs prior: padded all mean +2.35%, p99 +3.12%, p99.9/max +3.27%
(28/40 mean gains); pair all mean +12.27%, p99 -0.48%, p99.9/max -18.32%
(33/40 mean gains). Mip-active 32 cases pair mean +13.98%, p99 +3.60%,
p99.9/max -15.00%; top-only 8 pair mean -5.89%, p99 -17.40%.
24 notes pair mean +12.71%, p99 +3.60%, max +1.63%. These are kernel-only
hosted local measurements, OS noisy (120 blocks so p99.9 effectively max).
No basis to deploy as default: worse tails in aggregate, extra immutable
memory (~2x for interleaved full bank), no native whole-callback result.
Investigate exact guarded mip-active variant separately, retain measured
previous adjacent/top paths by default. No additional workflow while C15
active; no hidden change to antialiasing or source fidelity.

## Independent dry source energy calibration

tone/energy_balance.py plus CSV/log: 48 source fixtures × 5 alternatives
(240 rows), sample rates 44.1/48/96k, 1..16 taps, 1/4/8 notes, two
oscillators, full native-rate x4 source evaluation and same offline
resample_poly, saw/pulse, zero/moderate/max detune, width/blend/phase
cases. Uses existing EnsembleUnison ratio/phase/pan law, nominal
CircuitVoicing gain; original source only, NOT actual JUCE oversampler,
filter, nonlinear stages or musical audition. Legacy at 16 taps/blend .75
has 65.5% summed centre amplitude in two coherent central taps. In
ideal decorrelated outer model that is ~98.05% predicted center power:
.655^2/(.655^2+.345^2/14). This is a plausible cause of near-mono body;
not proof metallic perception is this one fault. Explore different
coherent-centre/outer energy target with unchanged phase and all taps;
static control calibration, no signal-dependent pumping, cap +3dB gain.
19 full16+16 high-detune nonzero width/blend rows median results:

| Alternative | stereo body dB change | body side/mid dB | correlation change | matched crest/peak dB change | matched gain dB |
|---|---:|---:|---:|---:|---:|
| energy80 | -0.160 | +11.135 | -0.021 | +0.936 | +2.370 |
| energy65 | -0.303 | +14.436 | -0.045 | +1.332 | +4.443 |
| energy55 | -0.417 | +16.176 | -0.067 | +1.532 | +5.556 |
| energy65_altB | -0.230 | +20.777 | -0.167 | +1.622 | +4.231 |

Worst matched crest/peak +4.479/+6.332/+7.379/+6.880dB respectively.
Widening incurs body/crest and gain costs. No evidence of the desired
warmer fuller source; do not adopt. Alternative B pan table is a static
research hypothesis, not safe automated mode. No production changes or
blanket EQ, no hidden narrowing or tail cuts. Evaluate separately defined
source/harmonic and filter/phase designs, actual musical reference
recordings and human audition before promoting any tone option.

## Native VST3 hosted QA

hostqa/ draft actual-bundle loader (JUCE 8.0.7 project, not linked
processor), separate CMake snippet, documentation. 30 paced 6-second
native host cases, real VST3 interface/parameter readback/state
roundtrip, 3 rates x4 block sizes x both oscillator waveforms, release
overlap, host parameter automation, editor peer/message pump and two
instances. Preallocate host MIDI input buffers, measure actual process
time and absolute scheduler slack, do not skip callbacks. No claims of
native compilation, runtime validation, pilot DAW/device playback or
actual per-tap counts from VST3 wrapper. Must compile/test on Windows and
Mac, confirm all wrapper parameter names and rack empty before using as
evidence. Add pluginval separately when available. Keep strict original
native and release gates, no expensive duplicate run.

## 19:09 UTC runner status correction

Run 51141326926 remains in progress. Windows job 157937531695 completed
baseline build and measurement and is building C15. macOS job 157937532473
was cancelled at 19:06:57 UTC after 15 minutes queued; runner_id=0, no
runner name or steps, and job log API returns BlobNotFound. No macOS C15
build or result from this attempt. Cause unconfirmed. Do not duplicate the
running Windows job. After it finishes, inspect actual evidence and latest
pending jobs; if needed schedule only a standard macOS attempt under the
existing public-repository/no-paid-service constraints. Never report a
macOS pass based on the previous candidate or this cancellation.

## Callback budget sensitivity: why the oscillator alone cannot solve this

New `callback_budget.py` joins the native C14b actual uninstrumented
targeted comparison with the same-key sampled-region profile, matching
rate, buffer, note count, tap count, scenario, wave, and .75 detune (28
unambiguous cases). See C14b-callback-budget.csv/.log. Amdahl sensitivity
uses instrumented shares as an *illustrative* weighting, not p99 stage-time
measurements; clock overhead, sampling, and scheduler variation bias the
shares. It demonstrates why the next architecture experiment has to cover
the note-level graph.

* 48k/128, 16+16 saw, 8 triggered/24 active during long release: actual
  p99 5.3344ms vs 2.66667ms deadline: about 50% cost reduction required.
  The sampled oscillator A/B regions are just 30.4%, other note regions
  62.3%. Even zero oscillator cost would imply 3.714ms on the simple
  weighting; 2x both grouped note regions and oscillators implies 2.863ms.
* 96k/128 same scenario: p99 5.449ms vs 1.33333ms, about 75.5% reduction
  required. Approximate shares oscillator 29.7%, other note 62.4%.
* 48k/128 held 8-note 16+16 table: p99 3.429ms; oscillator 41.7%, other
  note 50.3%, 22.2% reduction required. 96k held case needs 52.5%.

These data argue for a wider, exact cross-note hot-state pipeline, rather
than repeating another speculative oscillator-only optimisation. Current
source already shares common controls, caches local controls, prepared
kinetics and exact LFO cohorts. Candidate 15 note packets are *not yet
proved*. Next code experiments should stage bounded contiguous note
coefficients and state: exact filter cutoff/coefficient cache for
synchronous equal-key states, stereo SVF/filter across notes, envelope
kinetic and VCA per-note hot SoA, mask/retire transition state, and
specialised common flat-control topology preserving the actual state
updates and full subvoices. Match per-note calibration, filter envelope,
drift, float evaluation order and final voice summing before performance
promotion. Keep stateful bypass dependencies and per-note trajectories.
No estimate in this section is a measured candidate improvement, or
permission to weaken the original 4x/tap/release quality gates.

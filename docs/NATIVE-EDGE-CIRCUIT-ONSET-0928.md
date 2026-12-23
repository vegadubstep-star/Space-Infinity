# Native HQ circuit onset placement — 23 December 2026 (QA-only candidate; not a release)

Parent 487cb567199c76e0aa70d4c3608e75f4dd206d28, paired run [51315318179](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51315318179). Windows job 158524659521 ran to completion; Mac job 158524659942 was cancelled after approximately 15 minutes queued, with no assigned runner or build steps. No Mac result can be claimed for the bounded positive stack yet. No overlap with this run. Downloaded Windows artifact 17659131872 (90,387,239 bytes), SHA256 002c11cab619d5bfff4515c1bb1bbc176215ca1ca40248c912823e8e4237a331, verified exactly and extracted. Last actual Mac result remains run 51303832609, in NATIVE-EDGE-POSITIVE-STACK-0928.md.

## Real processor Windows results, same binary and mirrored pair

AMD64 Family25 Model1; different runner vs preceding run. Identical 21 cases twice per mode, 51,694 callbacks/mode; all allocations tracked zero; 24 active /16 released, full two ×16 taps; no hidden cutoff. Equal-case mean, not arithmetic mean of all callbacks.

| Mode | Mean ms | Wall deadline misses | Zero-miss cases | p99.9 <= 50% cases | Max ms |
|---|---:|---:|---:|---:|---:|
| 4x | 3.074780 | 33386 | 2/21 | 2/21 | 11.8521 |
| basic 1x | .928758 | 1 | 20/21 | 8/21 | 2.9489 |
| HQ1x | 1.055828 | 15 | 18/21 | 6/21 | 5.3899 |

HQ mean -65.66% relative to 4x, but **not** zero misses on this host. Native HQ 48k/128: mixed scenario23 mean 2.038805ms /4 misses; high clean saw37 1.985175ms /1 miss; high raw pulse38 2.15699ms /10 misses. The same full overlapping workload and release counts. All callback, slack, percentile and raw thread-cycle evidence preserved in native-edge-run-51315318179-callbacks.csv (126 rows); raw cycles are not milliseconds or proof of perfect scheduling. 250 file/factor audio rows, 21 HQ body review flags (not all tonal gates cleared). High saw/pulse RMS difference +.03903/+ .03039dB; relative mono energy differences <.00005dB; corr delta <.000021; 120–500Hz delta -.02683/-.02171dB, step delta +.000371/+ .010474. No subjective listening claim.

Native Windows scalar benchmark (full 48 ×16 ×2400 frames with alternating order; not the complete processor or ARM): raw pulse note48/60/72/84 30.7/33.2/43.2/34.0% faster, note96 fallback -.4%; clean pulse 33.0/37.7/43.2/.2/-.2%; saw 18.2–38.2% faster. Actual Windows AVX2 path is unchanged, so these scalar numbers are **not** proof of end-to-end speed-up. CSV preserved, no Mac benchmark because cancelled. All 672 isolated FFT checks, all 119 unchanged factory states pass; Windows CTest 107/108, only AnalogueExpansion failed early native VCO relative threshold.

## Measured cause of the remaining native early spectral gate

Exact complete processor 1757.8125Hz coherent fixture, not a hypothetical source. Reported early raw/clean 5.95792e-10 -> 4.50313e-10 (ratio .756 fails original <.65); settled 1.46128e-10 -> 3.45219e-13 (ratio .00236 passes); fundamental 54.7876 -> 54.772. Original 4x gate passes .00279232 -> .000178922. The new exact 2048-period diagnostics on Windows were:

| Window | Raw relative period difference | Clean | Raw mean difference | Clean |
|---|---:|---:|---:|---:|
| 85.33ms | 2.68295e-9 | 2.68433e-9 | 1.06282e-6 | 1.06129e-6 |
| 512ms | 0 | 0 | 0 | 0 |

First/second raw means 1.20381e-6 /1.40988e-7; clean 1.20204e-6 /1.40748e-7. The exponential residual decay, mean delta, exactly periodic settled signal, and common raw/clean floor substantiate a real note-on circuit-memory issue. See manual isolation in [issue #1 comment](https://github.com/vegadubstep-star/Space-Infinity/issues/1#issuecomment-7990147527): actual NativeEdge StepTable and CircuitVoicing 8Hz DC blocker reproduced early ratio .7112 vs processor .756; same 72-sample existing ramp before instead of after circuit yielded .008084, phase offsets .0084–.0119. This is not a change to the alias threshold or DC protection.

## Fix and scope

Move the **existing** new signal onset ramp before the memory-bearing CircuitVoicing/post-signature stage, solely for native HQ QA with circuit revision enabled and synth source. Do not feed the already-processed old voice-steal tail into the new circuit. The old tail remains blended after the new voice processing with same ramp, and new signal is not multiplied twice. Same stereo gain, ramp length, counter, sample offset (72 samples at 48k ordinary/192 with sub), pressure fade and retirement path. Both ARM scalar and x86 scalar/SoA inputs use the same helper; both finishVoice call sites correspond to that pre-fade; retirement/invalid media paths do not call it. No new per-note state, allocation, locking, pitch/phase or unison/tail changes. Saved projects, sample path, basic 1x, and production 4x remain as before; test-only hook toggles new ramp placement before prepare. No new advertised release mode.

Reproducible local GCC x64 actual native StepTable + CircuitVoicing + VoiceOnsetFade: 16 phase/ramp/raw-clean fixtures. At phase0, 72 sample raw early period-residual energy 2.77581e-8 -> 6.5724e-11; clean 2.76778e-8 -> 6.57193e-11. Across quarter-phase offsets and both profiles, 72 sample candidate maximum 1.09553e-10; 192 sample candidate max 8.03013e-13. All 16 exact settled sample max deltas zero at 512ms onward. Some old phases already have low transients; no claim of a fixed percentage improvement per phase. New local tests require bounded early residual, aggregate reduction, settled equality tolerance and exact identity-circuit old/new mix with stolen output tail including first/last sample and no double fade. Raw step/FFT core remains unchanged. Local 672 existing FFT cases all pass; 120k random and 40k moving phase/tap parity checks pass. Log native-edge-circuit-onset-local.txt committed. **Not** a native processor result.

Native AnalogueExpansion retains existing early/settled absolute, relative, fundamental and original 4x gates **unchanged** and logs actual old/new same-fixture early results with test-only hook (additional 4x reduction of clean transient floor required). Additional whole-processor regressions compare stereo output for poly, 25th-note stealing with all 24 slots used, mono, legato, sub, release and nonzero MIDI offsets at 48k/128, including peak, max sample step, settled and tail energy; 4x/basic1x and audible sample-only output must be bit-identical between the hooks. Additional maximum-step and energy tolerances are comparative safety checks, not subjective click certification. Full regression and 119-state audit required. The integration has not compiled or rendered on native hosts yet.

## Remaining

Native Mac scalar positive dispatch needs actual measured verification; Mac 51303832609 had 1524 HQ wall misses (1499 CPU at/above deadline) dominated by high pulse, so do not claim Mac stable. Windows newest 15 misses vs previous zero, under changed runner conditions. No speculative new packed table algorithm (mixed local performance); keep original bounded scalar candidate. Separate mixed/warp/nonlinear native quality and worst-case work, body flags, extended DAW/subjective listening, Apple Intel runtime, native installer/real plugin validation and combined release remain pending. Production remains 4x until explicit equivalence and full release gates met. No hidden quality changes or release ZIP.

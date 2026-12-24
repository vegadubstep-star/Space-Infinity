# Windows 0.9.28 diagnostic: full raw triangle correction, heterogeneous compact bands

## Actual preceding Windows result

[Run 51504554509](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51504554509), job 159170984758, exact commit `4e53bfdf2314230ba80e7912b9df7d76943a3a21`. Artifact 17737493911 downloaded and ZIP verified; SHA256 `338bd9e0e489bea190ad6e9efe9eef704d147feac395114f57a695d355d85bc3`. Windows Server 2022 AMD64 Family 26 Model 2 Stepping 1, AuthenticAMD. All 108 native CTests, all 119 unchanged factory dry/wet audits, 1344 isolated Fourier cases. Actual factory log 119 completed, zero require review. All 141 previous/adjacent HQ, scalar/wide compact, four/wide compact, corrected scalar/vector triangle pairs bit-identical (24-bit WAV), 97 unaffected compact and 127 unaffected triangle files also exact. Zero tracked allocations and actual 24 active/16 release peaks on full dual 16-tap overlaps. The fixed A5 raw triangle 400Hz folded peak -123.9060dBc (old -69.8556, 48k 4x -110.3491; improvement 54.05dB), first six odd harmonic ratios within .111dB vs actual 96k-host 4x. Clean triangle ninth/eleventh -37.4804/-40.9318 vs high-rate reference -37.3864/-40.8356, original gate intact.

Same binary mirrored passes, 65,194 callbacks/mode over 25 cases:

| Mode | equal-case mean ms | deadline misses | zero-miss cases | p99.9 half-deadline |
|---|---:|---:|---:|---:|
| 4x | 2.024196 | 29175 | 5 | 2 |
| basic 1x | .608414 | 9 | 22 | 14 |
| previous HQ | .683319 | 52 | 17 | 7 |
| adjacent HQ | .669888 | 43 | 17 | 12 |
| scalar compact | 1.086202 | 4649 | 15 | 10 |
| four-lane compact | .708007 | 80 | 21 | 11 |
| wide compact | .713335 | 38 | 18 | 11 |
| scalar corrected triangle | .767427 | 129 | 18 | 10 |
| vector corrected triangle | .729339 | 27 | 21 | 9 |

Vector candidate reduces mean by 63.97% vs same runner 4x, 4.96% vs scalar corrected. Still not a release gate pass. Raw triangle high overlap case39 scalar->vector mean1.72167->1.25499ms, p99.9 5.1802->3.2765, max5.7847->3.9564, misses33->7/4500. New case40 with actual block automated detune and note-local retrigger LFO, full overlap mean1.89107->1.43542, p99.9 5.3263->1.7872, max6.9237->1.8837, misses18->0/4500. All figures deadline2.6667ms. Other vector misses: case23 saw14, case23 shape37 four, case37 high clean saw two. Shape37 case23 mean1.49383->1.48338ms, p99.9 4.5433->2.7994, max4.9047->3.0085, misses29->4; this path has not changed with triangle SIMD; cannot attribute variation to it. Matched peer median wall/cycles2.417/2.422x, cycles/ms1.002x; not actual thread CPU or evidence that an OS scheduler caused the misses.

Actual Windows isolated triangle paired kernel static -12/0/+12/+24 gains20.42/40.62/54.60/57.59%, moving21.03/40.87/55.20/56.89%. Kernel result separate from processor. Archived 450 timing rows, 1128 audio metric rows, all actual harmonic/parity/miss and paired benchmark evidence. 25 body review flags remain, previously isolated A5 subfundamental folded peaks distinguished from intended low harmonics; no subjective proof of perfect sound. Mixed warp/FM/nonlinearity, expanded matrix, GUI/multi-instance and real DAW testing outstanding.

## Candidate: SIMD heterogeneous compact mip groups

The exact compact native mixer previously fell back to four scalar interpolators when individual detune increments crossed a mip boundary inside a four-lane group. Keep each lane's exact band lookup (use a single comparison if actual min/max are adjacent tiers), exact double phase advancement and per-lane fractional index, individual table length and base pointer, original six-point polynomial and frame/mip blend; no lost phase, tap, stereo weight, gain or tail. Load original adjacent float quartets and pairs with existing padded bounds, transpose to SIMD; zero blend lanes select first band exactly; equal-size bands share coefficients; preserve sequential accumulation. Existing homogeneous wide path, scalar and feature/CPU fallbacks remain. Toggle only affects explicit native compact QA, current production 4x remains untouched. No extra table memory.

Local GCC no global AVX2, FP contraction off: 100k randomized exact scalar/four/wide/mixed phases+float sum, plus 40k persistent moving pitch/scan/local detune/ratio exact phase+mix against old wide; boundary hint checks retained. Six mirrored pairs with 48x16x2400 frames, ratio exponent spacing .0075/.0175. Local native bench static savings -4.11 to 4.37% (one regression; disclose), scanned .37 gains3.93–11.12%. Independent broader random/spread test 100k exact with 66,608 uniform-band cases and static1.45–6.23%, scanned9.36–12.75% gains. These are synthetic/local kernel results only, not end-to-end or native MSVC timings. Candidate retained for actual paired hypothesis test, no assumed gain/production switch. If no demonstrated end-to-end benefit, reject or narrow optimization; note-level and saw overlap profiling still required.

## Native matrix extensions

All 25 existing cases and 141 captures remain, ten diagnostic modes mirrored (two runs each) with corrected-raw-triangle-vector as exact comparator. Add full 24 active/16 release case41 scanned harmonic families with block automated detune and local retrigger LFO route to detune/scan; actual 142nd WAV. Add three buffer/note/unison points without audio capture: 44.1k/256 4 taps/4 notes held minimum detune; 48k/512 8 taps/16 notes automated detune; 96k/256 16 taps/16 notes maximum held detune. Retain every earlier pair/null/fold/harmonic gate and actual 108 native regressions/119 factory; new 142 WAV mixed vs previous parity plus same absolute raw fold and clean harmonics evaluation on final candidate. Original full overlap assertion for case41. No native compile/test result yet. No manual/installer delivery until validated objective performance, sound, compatibility and actual installer/plugin gates. Current native QA build does not deliver a VST installer.

Mac last actual run 51303832609 still 1524 misses (1499 CPU overs); four unassigned free standard runner attempts cancelled. No paid or speculative retry. Windows independent; Mac continues when standard runner is viable. FL Studio playback, real audio-device timing, Intel Mac runtime and subjective listening not performed.

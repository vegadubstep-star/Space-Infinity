# Space Infinity 0.9.28 — C17 native evidence and C18 research decision

22 December 2026 UTC. Release HOLD. Issue #1 remains open. No new release workflow or installer was launched in this research pass. Latest main branch commit `be585dbe24f5682df3053c4e16d3aecc3b652519`, diagnostic run 51181380336, completed failure. Windows job 158076505827 completed successful diagnostic; macOS job 158076506407 failed experimental ARM parity. The original diagnostic 50912871482 (ac422b207f9fce7676a1e9cbf96fc4752fee27ba) also failed. Both native artifacts independently downloaded, CRC extracted and SHA256 verified:
- Windows 17605306441: 52064a9b82bff6d199480d18dc2cb1d9cd40cba6e0a8f0c978f53d36afc74a8d
- macOS 17605008142: 9b0b37fdf7db216d1d24cc1303ce9c0da06f92030c7069e49350d18007b8ceb6

## End-to-end gates

| Measurement | Windows x64 | Apple Silicon |
|---|---:|---:|
| Targeted cases | 287 | 287 |
| After cases with deadline misses | 136 | 148 |
| Before to after sequential deadline misses | 38173 → 39779 | 19238 → 19524 |
| Sequential paired median p99 gain | −2.97% | −8.28% |
| 32-case ABBA total misses, before → after | 12877 → 12923 | 7910 → 7260 |
| ABBA median p50 gain | −3.09% | +5.43% |
| ABBA median p99 gain | +1.82% | +44.13% |
| ABBA median p99.9 gain | +1.42% | +44.35% |
| ABBA median max gain | +0.47% | +44.35% |
| CTest suite | 111/111 | 113/113 |
| Exact default WAV pairs | 54/54 | 54/54 |
| Factory safety + unchanged input hashes vs C16 | 119/119 | 119/119 |
| Exact factory channel audio hashes vs C16 | 1122/1122 | 1122/1122 |
| Factory timing failures | 5/561 regions, 8 misses | 18/561 regions, 50 misses |
| Paced 1-instance 48k128 compute misses, before → after | 1054 → 1065 of 1800 | 122 → 202 of 1800 |
| Paced 2-instance 48k128, after | 1800/1800 | 1439/1800 |
| Tracked targeted callback new/delete | 0/0 | 0/0 |

At 48k/128 the deadline is 2.667ms. Six-second overlap fixture (8-note chord changes, max 24 active notes, 16 released, both oscillators 16 taps, 4x, adaptive pressure disabled) ABBA medians:

| Platform/source | p50 before→after ms | p99 before→after ms | p99.9 before→after ms | Total misses /4500 before→after |
|---|---:|---:|---:|---:|
| Windows saw | 3.485→3.662 | 3.990→3.922 | 4.529→4.233 | 4317→4316 |
| Windows mixed table | 5.031→5.154 | 5.406→5.475 | 6.886→6.292 | 4408→4408 |
| Mac saw | 2.407→2.387 | 4.582→4.393 | 6.541→5.997 | 532→484 |
| Mac mixed table | 4.387→4.284 | 8.519→8.996 | 12.398→12.737 | 4406→4406 |

These are callback timings on hosted native runners, not actual audio-device dropout counts. Mac baseline/candidate trial variation is large. A favorable median aggregate p99 does not compensate for failing the complete stress gate. Relative to actual C17 p99.9, merely reaching 2.667ms would need reductions of 37.0% and 57.6% on Windows saw/table and 55.5% and 79.1% on Mac; these are arithmetic requirements on the measured callback times, not predicted improvements. Full 4x and all taps must remain. Do not relax tail or workload. No human DAW playback or listening has been performed.

### Held detune versus automation and sustained overlap

ABBA mean ms for 16+16, eight held notes, 128 host frames, candidate. Held detune zero / .75 / max, then repeated detune automation at .75:
- 48k Windows saw: 1.490/1.498/1.514/1.593; mixed table: 1.980/1.988/2.000/1.984.
- 96k Windows saw: 1.482/1.472/1.480/1.585; mixed table: 1.959/1.962/1.934/1.946.
- 48k Mac saw: 1.030/1.081/1.030/1.219; mixed table: 1.732/1.801/1.712/1.731.
- 96k Mac saw: .940/1.001/.979/1.176; mixed table: 1.809/1.587/1.642/1.668.

Held detune does not demonstrate a monotonic independent major CPU penalty. Automated detune adds ~6.3% and ~7.7% to Windows saw mean, ~12.8% and ~17.5% on Mac (48/96k), but variation and other processing remain confounds. At 96k Windows saw and mixed table each 376/376 misses even in held cases. In traced 6s overlap, Windows 4269/4312 overlap-no-event blocks missed, 4316/4316 max-polyphony blocks missed; Mac 2288/4312 and 2295/4316. MIDI event blocks are only 95/98 and 53/98 misses respectively. Groups overlap. Sustained workload is a demonstrated root cause, not only resetting/retriggering or a GUI spike. Callback zero tracked new/delete is not proof that every possible blocking or RT allocation API has been eliminated.

### Stage bottleneck and experimental dispatch

Sampled 48k128 16+16 eight-note stages A+B share: held saw 27.2% Win/27.1% Mac; mixed table source (Parabolic A, sine B) 40.7/48.1%; FM/warp 57.3/61.1%. Saw VCA/colour 11.9/12.0%, mixer/noise 11.8/7.8%, envelopes/pitch 9.3/7.5%, filter control plus DSP 12.8/16.2%. Timer perturbation and scheduling bias apply; these are not directly interchangeable with whole-callback deadline data. A saw-only rewrite cannot plausibly deliver the required overall improvement alone. Same-binary guarded synth specialization 10/10 exact; median p50/p99/p99.9 gains Win +1.18/+2.74/+5.95%, Mac +2.71/−.57/+4.63%; misses 13734→13728 / 10220→10091. This is not a release pass.

Windows 8-tap positive saw experimental kernel had 9/9 native exact rows, p50/p99/p99.9 median gains +15.03/+9.78/+11.10%; misses 10453→9545. Main source already has this 8-tap default guard; no duplicated change. It does not meet the primary 16+16 objective. Mac 8-tap saw/pulse: 0/9 exact each, median p50 +12.30/+16.10, p99 +10.69/+9.76, but deterministic raw floating PCM errors up to 5.96e-8/8.94e-8. Mac packed mixed table 8 taps 0/9 exact, 16 taps 3/9 exact, negative median p99 gain -5.11/-4.39%; no promotion, no relaxing exact tests. The 33 failing rows out of 36 remain a visible gate. Archived data include callback summaries, all paired distributions, native kernel and sample curves.

## Dry sound and sample continuity

Default 54/54 stress render pairs exact; factory channel PCM hashes exact vs prior candidate. This preserves the compared character but cannot demonstrate improved warmth or a resolved audible bug. Native experimental tonal captures 108 comparisons per platform. Median 120–500Hz side/mid delta for gentle/mid/wide phase geometry +4.602/+6.695/+8.829dB, median total body delta approximately zero; those are width differences, not proof of warmth or a universal quality improvement. Prior time-window analysis identified coherent cancellation and narrower side in some settings; no mode promotion. No blanket EQ, forced saturation, narrower width, hidden taps or changed factory input. The native sample seam test captured 88 paired cases per platform: 52 exercised experimental guard, 48 altered PCM, 36 exact untouched guards, four unity near-floating threshold exercises were PCM identical. Sample source fidelity, note counts, and repeats validated by the native analyzer. High pitch wide-seam mode improved many slow mismatched samples but +octave1 chirped fixture increased max host-output second difference by +1.56–1.66dB (all 12 platform/rate/direction combinations). Re-analysis of the actual 24-bit WAVs shows increased local acceleration at previous and new maxima, repeated near the loop cycle (~89.25ms) rather than unrelated isolated transient somewhere else. Actual 48k forward max .000618577→.000743628 at .180583s; reverse .000617146→.000746846 at .181875s Windows (Mac essentially identical). At the same times null acceleration ~.000125–.000130. No implied audible click classification from derivatives alone. Held RMS delta ~−.00968dB for that chirp; worst native RMS change across all cases .254dB. New C18 research addresses the demonstrated seam tradeoff separately, not enabled by default.

## Next actions and release status

Investigate a compact, exact note-level control/processing pipeline in combination with oscillator paths. Avoid running another full native suite for a microbenchmark regression or tiny unverified gain. C18 scalar packed table substitution is exact locally but regresses timings, not a candidate. C18 sample seam research is separate and should be accepted only after broad guard/continuity checks and native audition; report below. Explicitly preserve native exact PCM for performance-only changes. No verified release package, full gate not passed, no installer/manual delivery. Production branch untouched during this research pass.

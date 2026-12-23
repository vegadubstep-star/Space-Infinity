# C23 — actual source continuations and bounded positive-pair dispatch

23 December 2026 04:59 UTC. RELEASE HOLD. Production head be585dbe24f5682df3053c4e16d3aecc3b652519, actual latest diagnostic 51181380336 completed failure; original 50912871482 failed. Verified again before archiving. No new native workflow, no paid service, no release artifact or change to production branch.

## Actual source-level progress

The scheduling work now extends past C22's stage proxy into actual source changes, **still a research draft**. All seven sequential C22/C23 patches apply cleanly to exact production PluginProcessor.cpp blob a9354b25b14365293db3903a67765c8bd0361a74, yielding eaf9f24f0187fda23cdf129277fbe0083cf0eb83. Source check archived. Current patches:
- prefix-stage: exact production pitch cache, per-note drift ratios, shared sub/phase/foundation, waveform read, scan routing, FM source and idle phase rates extracted into prepareSynthPrefix. No extra state advancement.
- osc-post: actual original oscillator A/B signature, body/mid probes, topology declick fades, pan and bypass/filter routing extracted into OscPost23.h. Both architectures share expression order; current x86 packed dispatch and ordinary scalar/ARM continuation use it. No intentional tone changes.
- positive-pair: existing positive pair guard and stack widths/normalisation/rates/LOD/warp/noise and NoteContinuation captured in reusable record; guard rejection does not mutate note state. Existing packedMode 4 stays unchanged. An **OFF-by-default** build option permits source one-frame positive-pair continuation for adjacent table/saw, restricted to existing batchPost/clean/full-unison/no-local-route/no-warp eligibility. Still no actual 8-frame dispatch enabled in native renderer. PositivePair23.cpp isolated to AVX2 translation unit and called behind CPU feature check; portable source stays baseline ISA. No ARM time kernel supplied.
- mixer-stage: original note mixer/sub-headroom/noise RNG/colour-input preparation separated from filter integration, with current frame free white/free noise explicit. Exact C17 filter bank input/coefficient packing now a separate helper. Ownership and mask commit remain chronological. No intended change of filter or envelope response.

Replay locally: apply C22 continuation/frame-stage/note-stage then C23 prefix-stage/osc-post/positive-pair/mixer-stage and cmake-draft patches; copy NoteContinuation22.h, OscPost23.h, PositivePair23.h/.cpp, TableTime21.h/.cpp, TransposeTime20.h, TemporalSaw.h into native-vst3/Source. Other dependencies on C17. Do not enable on release branch. C23 standalone tests compiled with Linux x86 AVX2 g++ -O3 -DNDEBUG -ffp-contract=off -mavx2 -mfma; native JUCE toolchain unavailable. Full source patch-applied, not native compiled; prefix/mixer refactor not independently PCM-verified. Not a native regression pass.

## Executed exact parity

PostPairParity23 uses verbatim original production A/B lambdas as reference; compared 144,000 post-stage calls over 44.1/48/96k x4, randomized gain/width/signature/pan/body-probe/filter mix/topology transitions and both synth/sample guards. Shared prepared-pair helper vs canonical single-frame positive saw/adjacent table kernels with original A/B post: 403,569 exact internal frames, 43,200 full eight-frame tiles, 14,400 short tiles, 108,408 first-tap wraps, 73,995 mixed-mip cases. Same stereo/bypass samples, all 128 phases on both banks, signature and topology histories. Each pair 16 taps on each oscillator. Moving frequency/level/width, mip/morph extremes and partial tiles. No interpolation quality reduction.

C22 staged pipeline fixture converted to use actual PreparedPositivePair directly as compact note record, with same C17 filter and post-VCA banks. Shared kernel vs three original C22 layouts: 1,769,472 exact internal stereo frames per layout, 21,140,130 note frames including 3,514,200 released; 78 retirement events and 42,030 retirement fade frames. Fourfold internal rate, up to full 24 notes, both 16-tap stacks, arbitrary blocks and repeated MIDI events. Independent source post parity uses actual afterA/B; pipeline fixture retains its original synthetic afterA/B calibration for comparable fixture results. Not native plugin recordings, host audio-device/DAW tests or human audition.

## Paired timing pilot

32 paired alternating trials, 150 measured 128-sample callbacks per method/trial after 16 warmups. 24-note capacity, 4x, 16x2 taps. Method 3 shared helper actual prepared layout; method 2 same fixture/record and previous compact temporal kernel. Candidate median paired gain (positive better): p50 -1.449%, p95 -1.531%, p99 -2.536%, p99.9/max -3.081%. 150 blocks/trial means p99.9 equals maximum; not robust tail estimate. No performance promotion. CSV retains all trials, counts, quantiles and misses.

| Host rate | Oscillators | Event changes | Median trial p50 ms previous -> shared | Misses prev -> shared /600 callbacks |
|---|---|---|---|---|
| 48k | saw | no | 1.138 -> 1.159 | 0 -> 0 |
| 48k | saw | yes | 1.129 -> 1.146 | 0 -> 1 |
| 48k | both tables | no | 2.602 -> 2.633 | 108 -> 195 |
| 48k | both tables | yes | 2.564 -> 2.599 | 73 -> 148 |
| 96k | saw | no | 1.111 -> 1.132 | 9 -> 15 |
| 96k | saw | yes | 1.115 -> 1.133 | 18 -> 11 |
| 96k | both tables | no | 2.583 -> 2.610 | 600 -> 600 |
| 96k | both tables | yes | 2.567 -> 2.596 | 600 -> 600 |

Deadlines 2.667/1.333ms. Source migration, not CPU target. Shared dispatch ~1.4% p50 overhead vs equivalent C22 compact fixture; reject as performance promotion. Native historical C17 overlap deadline misses and sample click/tonal gate failures remain; Windows 111/111 CTests, Mac 113/113, 119 factory safety/identity each, 54 exact stress PCM pairs, but 136/287 and 148/287 timing cases missed, native ARM experimental parity failed. No new warmth or click improvements demonstrated by C23.

## Next concrete integration work

1. Actual temporal scheduler still needed. Per-frame capture must include source pans, oscillatorPostControls, free noise, live scalar values, note-control and modulation snapshots, filter/VCA controls and exact MIDI event offsets. Initial guard only fixed scalar/control, settled geometry/ramp, clean synth both positive; no shared global audio-dependent colour state, local routes, phase warp, sample or pressure fade. C22 documented dependencies remain. visualCutoff/Resonance writes need chronological replay even on retiring frames. Guard must prove eligibility before changing phases or state (or replay original per-frame path), with no duplicated state or reinitialisation on fallback. Never silently drop taps/tails.
2. Actual compact scheduler must produce per-frame filter/VCA records rather than repeated copies; remove measured helper overhead by integrating small pack/dispatch path in target AVX translation unit, with reference controls canonical. Continue note-level optimization, especially serial VCA/colour, filter and modulation, not only tap microbenchmarks.
3. Only after local integration and objective evidence meaningful, run controlled native full ABBA and all acceptance gates; original factory identity. No paid or duplicate jobs. No installer until full native release gates pass, plus explicit report DAW/listening not performed. Separate C22 sample convex draft and tonal research remain disabled. No blanket EQ, forced saturation, narrowing, or hidden oversampling/unison cuts.

# Actual fixed-delay aggregate event source: Windows research result
Run [51699153086](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51699153086), job 159816072926, commit `12c296d4ec4a4be0a35e5dcb037d39c04828dbb2`, artifact 17815521114. Downloaded 100,974,103 bytes, SHA-256 `db303031b8133ac9f57f5fffb8a3e256b2c859204ef72b19766dfb6834def7e5`, ZIP CRC verified. Windows Server 2022 AMD64 Family 26 Model 2 Stepping 1. Native processor compile and explicitly scoped experiment succeeded. Full normal CTest/factory suite not repeated on this isolated CI-only research.
 
Same binary R/E/E/R, five cases per rate, 2,250 callbacks per case/pass; 90,000 timed callbacks and 45,000 separately counted. Actual full 16x2, 24 active including 16 release notes, zero tracked allocation, bytes or deletion. Both R (packed) and E (aggregate event corrections) use the same **extra source-only delay of 32 host samples**. No production source change. Original reported plugin latency was not changed to account for that delay.

| Rate/case | R mean ms | E mean ms | R p99.9 ms | E p99.9 ms | R misses | E misses |
|---|---:|---:|---:|---:|---:|---:|
|48k44|1.5622|1.2314|3.2015|1.8856|11|0|
|48k46 held|1.4982|1.1732|2.2978|1.5859|0|0|
|48k47 local mix|1.5577|1.2734|2.7235|1.9785|6|1|
|48k48 further local controls|1.6203|1.3505|2.8456|2.1027|6|0|
|48k49 local sustain fallback|1.6770|1.4283|2.7415|1.9766|7|2|
|96k44|2.9978|2.3183|6.0313|3.0463|4315|20|
|96k46 held|2.8294|2.2098|4.9928|5.1833|4315|96|
|96k47|3.0463|2.4039|5.7266|4.5923|4340|88|
|96k48|3.2280|2.5379|6.6099|4.6961|4316|564|
|96k49|3.2950|2.6214|6.7959|3.4074|4318|1608|

Deadline 2.66667 ms in each case. Equal-case mean 48k 1.58307→1.29137 ms (18.43% reduction), 96k 3.07931→2.41825 ms (21.47% reduction). Misses 30→3 and 21,604→2,376 respectively; full overlap no-MIDI misses 30→3 and 21,110→2,279. Per-pass 48k R/E/E/R misses 23/3/0/7; 96k 10,790/1,530/846/10,814. p99.9 worsened in held96k case46; all 96k cases still miss at least one deadline. Runner variations remain; different CPU from prior F runs, not directly comparable across runs. Raw cycle metrics are not actual thread CPU time or scheduler proof.

Independently verified exact format of all 40 24-bit stereo WAVs, hashes, exact repeat within each mode, every 90,000 trace row, 40 pooled timing rows, and all 10 relative PCM comparisons. Representative 48k relative waveform differences -96.91 dB (44), -101.47 dB (46), -96.75 dB (47), -96.76 dB (48/49). 96k -111.28, -117.96, -111.10, -111.10 dB respectively. Worst mid/side discrepancy is side -86.28 dB (48k); RMS delta ≤1.22e-6 dB and common20k band changes ≤2.71e-5 dB. All ten scoped quality flags empty; not complete alias decomposition and not comparison to original production. Both arms deliberately have source-only latency, with source history reset on retirement/steal, not a demonstration of aligned lifecycle, automation or host compensation.

Actual separate counts per case/oscillator: 6,769,664 full16 calls at 48k; 13,539,328 at 96k; 392 starts, 368 steals, 0 retirement events, 12,544 startup samples, phase checks calls-392. E event counts archived; no backwards split crossing in these fixtures. 40 route rows; original plain/other warp path did not run. Each of both rate/case/mode pairs has complete mirrored coverage. 120 matched groups, 80 boundary-step rows, 80 trace groups, 40 PCM metrics and actual compressed report/native log archived in `warp-aggregate-51699153086/`. Raw WAV/trace files in verified artifact.

**Decision:** meaningful processor-level source progress, but no release. Both latency/lifetime integration and broad quality (FM/scan/nonlinear) are still unresolved. Current worst 96k case49 is proven fallback, 1608 misses; 48/49 had identical PCM because the sustain route was saturated. Next controlled field-level research must explicitly demonstrate unsaturated local sustain and active local decay/release while retaining independent original envelope state and fail-closed unknown routes. No native/2x production switch or installer.

# Actual Windows clean warp packed experiment — 24 Dec 2026

[Run 51647821873](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51647821873), job 159646059644, exact commit bffd60229868fd7c3eb9325eb3fdc149eefd6961, success as **research**, not a release. Artifact 17795000020, 52,554,313 bytes, downloaded SHA256 38e2e2059fcc4ce3ccf5a70b9dd838a0f3b139d4d814ff1e47f11f11ddb603df and CRC verified. Server 2022 x64; exact CPU family not established. Prior original full CTest and factory gates weren't rerun on this explicitly injected experiment. Production remains original 4x.

Same binary B/C/C/B at 48k/128 and 96k/256 in held (46) and block+note-local moving (44) cases. Each case 4500 pooled callbacks/mode, actual 24 active including 16 released, full 16+16 taps, zero tracked new/delete. 18,000 total callbacks/mode. Raw pooled linear percentiles (not the native per-pass order statistic):

| rate/case | B mean ms | C mean ms | B p99.9 ms | C p99.9 ms | B max ms | C max ms | B misses | C misses |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
|48k held|2.356425|2.168148|3.4070|3.0427|3.5098|3.3893|494|18|
|48k moving|2.393397|2.340667|2.7667|3.6135|3.2170|3.9938|20|67|
|96k held|4.334441|4.249965|5.9275|5.6793|6.5079|7.2752|4406|4406|
|96k moving|4.595708|4.558799|5.8617|7.5415|7.3977|8.0040|4406|4406|

All deadlines 2.66667 ms. Actual 48k mean savings 7.99% held/2.20% moving, 96k 1.95%/.80%; isolated prior 12–22% is not the real callback saving. Total misses 9,326 -> 8,897; 96k every no-MIDI 24/16 callback missed both modes (2,111/repeat/case). Moving p99.9 worsened at both rates. Large host variation: 48k held B first 487 vs second 7 misses. No proof of scheduling cause; raw cycle cohorts separately in CSV. No release. All 16 stress PCM records exact within corresponding rate/case, all 84 stationary B/C pairs exact, route selection verified: each case/mode/oscillator 6,769,664 full16 calls at48k, 13,539,328 at96k, scalar 0. Note waveform parity is to prior experimental analytic waveform, not production.

Separate 96k-host original 4x reference (not paired speed measure) mean 18.992/20.6918ms held/moving, both2250/2250 misses. At96k moving C/reference RMS -21.713/-21.772dBFS, 8–16k -23.244/-23.406 dB, 16–20k -33.599/-34.379 dB, max step .144183/.111731. Held max step .085122/.083222. No null or listening proof.

## New demonstrated automation-boundary hypothesis

Existing source reads block-global warp amount directly (no smoother); note-local mod is added per internal sample. In actual captured case44 PCM the **30 largest** adjacent-sample steps of C at48k all occur at sample index mod512 = 109; at96k all 30 at mod1024 = 157. Separate 96k4x reference 28/30 at offsets161–162 (23 at162), remaining two at 51. Held case46 does not show this clustering. These empirical offsets are consistent with the exact source TruePeakSafety delay = ceil(detector oversampling latency) + 1 ms; 109/157 imply fixed61 samples. The older fixture did not log actual latency so this is an inference, not verified delay. At the inferred exact edit delay (excluding note event windows), C 48k moving step RMS .056483, p99 .174831 vs interior .014156/.046849; C 96k .038849/.124673 vs interior .007550/.026054; 96k4x .028277/.086948 vs interior .007314/.025045. These actual step statistics indicate a targeted discontinuity risk, not an isolated source or confirmed audible click. The new test logs actual plugin latency to verify alignment and treats the global warp knob changes independently from local note LFOs.

Raw captures and traces are retained in the verified artifact. Recomputed 16 pooled timing rows, 37 same-pass/case/active/released/MIDI matched miss groups, 30 unshifted and 24 inferred-delay distribution rows, 180 largest-step rows, previous 18 timing/group/metrics, 8 route rows, 16 stress and 84 stationary parity rows, and exact native report in clean-warp-packed-51647821873. Analysis source included; run from scratch dir containing extracted artifact. No regenerated sound, no real DAW playback or Intel/Mac qualification.

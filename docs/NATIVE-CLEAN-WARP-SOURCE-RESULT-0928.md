# Actual native clean saw warp source result, Windows research only

Commit 483f30377e836720d1bbd3242d63f3f00476f068, run 51638527628,
job 159615142279, Windows Server 2022. Checkout, explicit injection,
voice instrumentation, real processor compilation, paired experiment and
artifact upload succeeded; full ordinary regression and preset audit skipped
as intended for this narrow experiment. Not a release pass. ZIP artifact
17789358258, 31,305,649 bytes; downloaded and independently verified SHA256
54007da915c0a5621d60f824c2346e8cc747440400f5a14976269c92985583b8,
ZIP CRC test passed. Raw traces, same-format WAVs and metrics in that artifact.
Actual metrics, parity, route counts and matched-group summaries archived
in clean-warp-51638527628. Do not infer CPU family from another run.

Same binary native HQ baseline A / analytic source B / B / A, 4500 callbacks
per pass (two cases), all 16x2 taps configured, actual max/final 24 active
including 16 releasing, zero allocation/deallocation. Separate original 4x
reference. Per-pass full/no-MIDI actual 2111 callbacks per case.
Separate counted pass: each case 6,769,664 full16 mirror and 6,769,664 full16
PWM calls; zero scalar. Counts excluded from timing.

|48k/128 case|mode|mean ms|p50|p95|p99|p99.9|max|misses|
|---|---|---:|---:|---:|---:|---:|---:|---:|
|46 held|A pooled|1.95851|1.9086|2.68661|2.89741|3.92389|5.2382|310/4500|
|46 held|B pooled|1.72440|1.71305|1.85121|2.88266|4.37875|5.765|51/4500|
|46 held|original4x|7.35419|7.4914|7.7769|8.01341|14.08247|17.1284|2207/2250|
|44 moving|A pooled|2.11009|2.10635|2.23521|3.22045|4.72063|6.4876|91/4500|
|44 moving|B pooled|1.84126|1.83915|1.95921|2.41929|5.21721|6.0915|35/4500|
|44 moving|original4x|7.93838|7.97385|8.52437|8.71582|16.35957|18.904|2250/2250|

Pooled percentiles recomputed from raw traces (linear interpolation); archived
per-pass native values use the native order-statistic rule. Deadline 2.66667ms.
Mean reduction 11.95% held/12.74% moving against native HQ; 401->86 misses
on 9000 callbacks/mode, 391->85 full/no-MIDI. Both pooled p99.9 regress;
not stable and not a release. Group raw cycles track many missed wall
times, not thread CPU or proof of scheduler/DSP attribution. A1 held missed
310, A2 zero, B1/B2 48/3: appreciable runner variation, not a guarantee.

Actual stationary 336 rows, 20,128 harmonic rows, 78/78 unaffected native
PCM exact and 6/6 intended clean plain saw mirror/PWM changed. At 48k A5:
mirror nonharmonic/8–16k A -40.15/-20.50dB, B -105.71/-14.80,
original 48k4x -55.03/-15.25, 96k4x -61.09/-14.70. PWM A -39.73/-19.96,
B -104.98/-13.60, 48k4x -55.04/-13.80, 96k4x -60.54/-13.35.
All six B nonharmonic -104.74 to -105.71; B's 8–16k restored substantially
toward reference; B RMS vs 96k4x within 0.18dB. This is strong stationary
evidence for the targeted source, not every harmonic or full alias
decomposition; 96k4x itself is not an ideal. No listening/DAW proof.

Moving full overlap actual B vs 48k4x: RMS -21.697/-21.807dBFS, 8–16k
-22.765/-23.776, 16–20k -32.914/-35.444, max sample step .213817/.147550
(+44.9%); held B vs 4x RMS -23.908/-23.936, 8–16k -21.903/-22.447,
max sample step .128312/.126830. A and B repeat PCM hashes identical within
mode; B differs intentionally from A/4x. Broadband and peak metrics
do not isolate moving folded energy or transients. Frozen per-sample warp
approximation is not a complete time-varying event solver. FM, scan, other
waveforms, nonlinear rates, and full overlap CPU gates remain unresolved.
Do not adopt wholesale 1x/2x, do not ship. Production remains 4x.

# Actual failed qualification: native clean-warp dependencies
2026-12-24. Run [51665770575](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51665770575),
job 159705751151, exact commit 2ba79edc5065abf6401b730fb8e072bd12f847ef.
Windows Server 2022 (processor model not reported by completed artifact).
Native compile and all injections succeeded; experiment failed in the
first-rate coverage assertion. Artifact 17802355145, 42,404,726 bytes,
SHA256 d4f49f8aea4717ac9b4c50eece0eabb79b7453f1df3794971b62926011677a35
downloaded and ZIP CRC verified, 83 files. No production change or package.

Actual 48k128 results only; five cases, 2250 callbacks per pass/case:
D/E/E/D/S. All 25 same-format 24-bit PCM records exact by scenario against S,
all 16×2 configured, max/final 24 active incl. 16 released, zero tracked
new/delete/bytes. 2111 full/no-MIDI callbacks per pass/case. S single pass
not paired. Pooled linear percentiles from raw traces, unlike order statistic
per-pass CSV. Deadline 2.6666667 ms.

| Case | D mean ms | E mean ms | D p99.9 | E p99.9 | D misses | E misses |
|---|---:|---:|---:|---:|---:|---:|
|44 moving|3.03056|2.98810|4.94269|3.53722|4320|4317|
|46 held|2.94814|2.24272|4.63688|4.66255|4314|89|
|47 local mix|3.17167|3.04916|4.99349|5.84387|4316|4316|
|48 mix/width/res/noise|3.25660|3.19816|3.72240|5.50091|4316|4317|
|49 unsupported sustain|3.26002|3.26019|3.92127|4.19942|4316|4316|

Each count pass and case had 6,769,664 full-16 mirror and 6,769,664
full-16 PWM calls, no scalar. D shared 44 only; E shared 44/47/48:
288,000 frames and 6,769,664 prepared notes each; held46 and fallback49
zero partial shared frames. All moving cases 562 slew starts/completions
and 53,952 advance samples per oscillator; held none. The actual E held
phase packet recorded **zero hits, 13,539,328 builds**. Other E cases each
16 builds and zero hits. Failed the positive-hit requirement, as designed.
Native code computes the actual rate including live Signature calibrated
wander (fixture signatureVoicing=.65; both driftA/B multiply frequency).
Held detune controls do not imply held pitch. Do not remove the wander,
alter the held fixture, or pass the invalid cache by weakening the gate.
The held E average improvement cannot be attributed to reuse; p99.9 did
not improve and other tails vary. Raw cycle groups do not establish
scheduler causality. The isolated field proof has real exact 48k PCM but
has not been qualified at 96k or for individual field motion yet.

Remaining 96k passes, stationary parity and full report were not reached;
ordinary regression/factory intentionally not run in this narrow probe.
Archive 25 callbacks, 30 pooled, 50 trace groups, 51 matched groups,
25 exact stress hashes, 10 route rows and actual count logs below
[warp-partial-51665770575](warp-partial-51665770575/).
Raw PCM/traces in the verified artifact. The packet is rejected;
subsequent F is field proof only, with extra non-timed qualification of
actual local control differences, the original 5 scenarios and both rates.
See independent forced-rebuild [benchmark](research-warp-packet-miss-0928/NOTES.md).
Existing CPU, spectral/continuity, compatibility and release requirements
are unchanged. Never infer production 4x equivalence or DAW/listening proof.

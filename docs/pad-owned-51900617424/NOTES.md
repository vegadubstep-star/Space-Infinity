# Actual Windows owned note-job quick result — 51900617424

Exact commit 2eb1f2e8b4bbfad8e0409e485a0f256cf866fe2d, job 160462966340, Windows Server 2022 AMD64 Family 25 Model 17 Stepping 1. Native scoped build and quick analysis succeeded. Artifact 17894686633 downloaded 42,355,184 bytes, SHA256 b62e6b765a27c24344614e3f6b5896932e5d3fefd29b0e39fddba6713e0d2e93, all 159 ZIP members CRC checked. The included independent verifier checked 36 WAV payload hashes and format/length, input and recorded host-float hashes (not recomputed from raw float buffers), prior exact mode15 identities, 36 traces, all 36 pooled summaries and source/ownership/allocation counts. The actual full regular regression, 119-preset audit and installer tasks were skipped by design.

## Full 24 active / 16 release / no MIDI group

Original 4x serial tile mode15 vs private owned serial31 (single attribution pass) vs owned speculative workers63. Same binary, 15/63/63/15; separate count pass63. All 14,110 callbacks per paired mode missed including all 5,762 full-overlap/no-MIDI callbacks. Mode31 all 7,055 including 2,881 full missed. All sound hashes exact to prior diagnostic, not perceptual proof.

|Preset / rate / block|15 mean / p99.9 ms|31 mean / p99.9 ms|63 mean / p99.9 ms|deadline ms|
|---|---:|---:|---:|---:|
|First Light 44.1k/128|11.4391 / 19.2944|9.4455 / 12.9098|7.9938 / 9.0504|2.902494|
|Open Water 48k/128|12.2778 / 13.4967|9.8697 / 10.3244|8.0168 / 9.4100|2.666667|
|Analog Stratus 96k/256|26.4439 / 29.4113|21.2522 / 23.0360|17.0898 / 19.7587|2.666667|
|Afterimage Vault 48k/256|25.6206 / 31.9533|25.4833 / 26.1570|25.9085 / 32.1168|5.333333|
|Wide Horizon 44.1k/256|26.4027 / 31.0587|21.3754 / 22.4656|18.1661 / 19.8745|5.804989|
|Silk Foundry 96k/128|13.3182 / 14.9539|10.7602 / 17.2939|8.3577 / 11.2592|1.333333|

Mode63 actual 30–37% same-run mean improvement for supported five cases, huge deficit remains. Custom30 Afterimage Vault exact existing fallback. All actual primary filter mode0. No causal speed attribution beyond measured paired difference. Separate route count full 16x2 positive configuration, 24 active/24 release peaks, actual 24/16 overlap; 63,440 owned tiles, 77,261,240 note samples, 1,717,499 full frames, 956,997 caller-claimed, 1,191,919 accepted, 20,497 cancelled and duplicated, 234,922 worker completions, no pool exhaustion, 9,380 unsupported tiles. Three worker threads on four reported logical cores. About 19.7% of accepted jobs finished on workers. Worker/caller tracked new/delete zero. Original source/tile counts exactly matched. Process and caller GetProcessTimes/GetThreadTimes totals unusually near-identical even with actual worker completions: do not infer aggregate CPU from this, independent worker CPU not measured in this run, no scheduler attribution. Different runners are not causal comparisons. Full 3.2s renders truncate long tail; no real FL Studio multi-instance, listen, complete pad gates, installation or state rollback. No beta or release.

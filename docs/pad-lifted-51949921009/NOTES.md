# Actual lifted note downstream candidate: research, not release

Run 51949921009 job 160619313452 completed success at exact source eac5b0f54ee010c0abe458022481f01c1fd8a211. Artifact 17913257820 127820414 bytes SHA256 a5fe7e5ab5e0b2833ebd9ace3de1c62db400f9da18eafb72d70077d164137f44, all 309 ZIP entries CRC verified. Windows Server 2022 Intel64 Family 6 Model 207 Stepping 2. Do not compare absolute timings across different hosted runners. Native compilation, MSVC exact lifted downstream fixture (7,014,552 ages, 14,029,104 components and match powers each, 41,472 state checks; 1298.13→970.421 ms stage-only) and pinned stress passed. Ordinary regressions/factory/installer were intentionally skipped in this scoped workflow. The stage timing did not transfer to whole callbacks.

Independently checked all 48 WAV payload and raw host-float hashes, format/length, input and phase/control identities against prior 3327 and actual repeat/hash report. Verified 48 traces and 36 pooled metrics, original route and lifecycle counts. All 16×2 geometry; 24 peak active and 24 peak released, full overlap means 24 active/16 released/no MIDI in callback. Zero tracked regular new/delete caller and worker. Does not include arbitrary malloc/system allocations. 3.2s workload truncates long tails, no full 2/4/8 note /119 preset/FL Studio audition/install/state/rollback/multi-instance proof.

Mirrored 3327/7423/23807/23807/7423/3327. Two passes per mode 14110 callbacks each, misses 12710→12704→12707. All 5762 full-overlap callbacks per arm missed on all three. Full mean / p99.9 ms:

| Case, rate/host block | exact pinned 3327 | exact specialization 7423 | exact lifted 23807 | budget ms / callbacks |
|---|---:|---:|---:|---:|
| First Light 44.1k/128 dry held | 7.18177/12.4390 | 6.44697/8.7444 | 6.49249/8.3994 | 2.90249 /900 |
| Open Water 48k/128 dry moving | 6.07911/8.2970 | 5.96163/9.6607 | 6.00758/8.0763 | 2.66667 /980 |
| Analog Stratus 96k/256 dry fast | 10.28888/16.2691 | 10.15068/15.8969 | 10.23663/17.1361 | 2.66667 /980 |
| Afterimage Vault 48k/256 dry moving | 15.52977/26.0515 | 15.37602/22.6917 | 15.43155/22.5645 | 5.33333 /490 |
| Wide Horizon 44.1k/256 wet held | 15.54754/20.3213 | 15.40629/20.8206 | 15.31977/20.7448 | 5.80499 /450 |
| Silk Foundry 96k/128 wet fast | 4.96057/6.5758 | 4.81699/6.4896 | 4.85658/6.3897 | 1.33333 /1962 |

Paired process/caller/worker lifetime CPU ms 196015.625/101453.125/94500 ->190453.125/99984.375/90453.125 ->191593.75/100562.5/91015.625. Worker duplicates 10081/8523/10884; accepted 543663/545221/542860; worker done407731/407442/405143; 3 workers. No scheduler causation or real host proof. Count arms exact route/lifecycle counts physical_cached70094848/custom_cached11845632, tile_frames4646217, note samples88760312, full frames1968890, fallback170167, compact/special tiles15239, special full frames1374394, custom pinned1776, shared read prepared2997094/hits46682312/misses5609912, special_sparse_tiles1456 (case0 actually positive). Lifted15239 tiles/276872 notes/56728632 ages/0 restarts. Pinned stress432000 accepted exact,51200 ordered frames exact,200001 destructed,575 pins346 duplicate/cancel17425 deliberate fallback812 reads after cancel,0 tracked new/delete. No hidden tap/rate/tail change; production 4x remains.

Decision: corrected sparse specialization qualifies exact narrow research coverage, but no release CPU qualification. Reject lifted for performance promotion: despite stage fixture 25.25% win, versus specialized full callback mean regressed five of six cases, one small improvement. All remain far over deadline. No beta/installer. Need major broad end-to-end improvement rather than repeating these experiments or lowering quality. Reuse original 514536 actual capture and previous actual evidence.

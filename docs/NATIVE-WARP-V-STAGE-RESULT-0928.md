# Actual V whole-callback reprofile (Windows, research only)

Run 51810371218, job 160173749207, commit 70c40e6ff5fe7a94f957b16a89632bacf6538fef, artifact 17858897233. Downloaded actual 125951370 bytes, SHA256 fe723e5c99ef88455c6a0fb212dbd5d2ddd01d92875a0315e85100d839af2662, ZIP CRC pass. Windows Server 2022 10.0.20348, AMD64 Family 25 Model 17 Stepping 1, AuthenticAMD (actual report). Native compile and explicit profile succeeded; full ordinary regression/factory intentionally not run for this diagnostic. Archive: warp-v-stage-51810371218; complete traces and PCM remain in the actual artifact. Independent verifier recomputed timing and stage statistics, checked all 48 full 6s 24-bit stereo PCM hashes versus verified prior V, matched stage/callback traces and explicit route counts. 108000 timed and 18000 separate count callbacks, 48 timing records, 96 groups, 32 sampled full groups, 104 native count records. All 16x2 full taps, actual max/final24 including16 releasing, zero allocations/deletes. Each pass/case 2111 full/no-MIDI callbacks.

Unclocked mode0 (instrumented binary, clocks off), full/no-MIDI cohort, first/last pass on same runner. Deadline 2.666667 ms. Linear percentile.

| Host | Case | Mean ms | p50 ms | p99.9 ms | misses per 2111 |
|---|---|---|---|---|---|
| 48k128 | held46 | 1.68916/1.68612 | 1.67600/1.67940 | 3.25798/2.49655 | 4/1 |
| 48k128 | moving44 | 2.05050/1.79854 | 1.81690/1.79490 | 3.11211/2.349 | 373/1 |
| 48k128 | local amp/noise53 | 2.11178/2.04205 | 2.04090/2.02950 | 3.46631/3.37407 | 122/19 |
| 48k128 | pitch/drive54 | 2.30910/2.31373 | 2.30540/2.30750 | 2.66010/3.16659 | 2/6 |
| 96k256 | held46 | 3.16746/3.17555 | 3.16470/3.16650 | 4.02677/4.16321 | 2111/2111 |
| 96k256 | moving44 | 3.39866/3.38594 | 3.37820/3.37750 | 5.71314/4.06074 | 2111/2111 |
| 96k256 | local amp/noise53 | 3.84082/3.86133 | 3.83720/3.85530 | 4.30913/5.89266 | 2111/2111 |
| 96k256 | pitch/drive54 | 4.36074/4.36498 | 4.35220/4.35850 | 4.87355/5.18861 | 2111/2111 |

All percentiles, slack, maxima, raw cycles, full and all groups are retained in CSV. Runner variability appreciable (48k moving case); comparisons to earlier different runners not speed measurements. At 96k **every** full/no-MIDI callback missed across both mode0 passes. About 39% mean reduction still necessary just for case54 to reach deadline, ~69% for 50% headroom, before p99.9 risk.

Mode3 rotating 1/16-frame clock medians at 96k (microseconds, both repeat passes): note loop ranges 397–399/401–404/426–429/464–465 for cases46/44/53/54; source stack/routing 126–128/126–128/117–120/136–138, including nested stack 74–76/74–76/75.8–77.9/77–78.8. Other distributed stages note control ~12/12/28.7/29, pitch ~13.3/13.4/12.7/27.3, local drive ~10.6/10.6/10/19.6; noise age ~11.3–11.6, filter age ~13.2–13.6, gain age ~12–12.4. Mode4 additionally sampled aggregate prepare ~23.1, tick ~63 including nested event deposition ~8.4–8.6, and stack nesting ~158–160. These are nonadditive, perturb timing, not extrapolated CPU or scheduler proof. No single event-kernel optimization can close the deficit; larger note/source/downstream dataflow change is needed. Next exact research consolidates the aligned per-note age packet, not reducing any tap/quality or changing the source waveform. No production switch, full factory/DAW/listening or release authorization.

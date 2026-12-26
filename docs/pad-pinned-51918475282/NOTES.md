# Exact compact owned tile and pinned custom source: actual Windows quick result

Commit 6f3d919bc502ed2e4bfe4d56517031d0ea202702. Run 51918475282, job 160519855716, artifact 17900864492 (95,860,794 bytes, SHA256 c4912ef85fcc96b4f14456ff259a364caab6859644b1df7f05318a80aab18677). Independently downloaded and validated all 232 CRCs and 36 WAV PCM payloads, raw float lengths/hashes, input and phase/control hashes against report and prior exact 255. All 36 traces, zero tracked caller/worker allocation/deletion and 36 pooled stats independently checked. See verifier, CSV, logs and native report. Windows Server 2022 AMD64 Family 25 Model 17 Stepping 1.

Native compile plus pinned mailbox stress and actual quick processor test passed; ordinary regression/factory/installation skipped. All six real loaded factory pad cases stress full 16 taps on both oscillators, peak 24 active/24 released, full 24/16-release no-MIDI groups. 3.2 s does not cover full tails; no real FL Studio, subjective listening, or multi-instance/host safety qualification.

|Case|Deadline ms|255 full mean / p99.9 ms|2303 full mean / p99.9 ms|3327 full mean / p99.9 ms|
|---|---:|---:|---:|---:|
|First Light|2.90249|5.79159 / 7.3775|6.65904 / 9.8831|5.67996 / 7.6965|
|Open Water|2.66667|5.50938 / 7.5205|5.18634 / 5.9774|5.28305 / 6.4087|
|Analog Stratus|2.66667|9.26143 / 13.4807|8.73628 / 12.5259|8.87697 / 12.9191|
|Afterimage Vault|5.33333|20.00579 / 20.7548|20.04980 / 20.9438|13.96174 / 20.9667|
|Wide Horizon|5.80499|13.55132 / 18.2968|12.98433 / 17.1821|13.23041 / 19.565|
|Silk Foundry|1.33333|4.55135 / 5.968|4.37308 / 5.6491|4.35998 / 6.0314|

255/3327 ABBA 14,110 callbacks/mode, 12,948 -> 12,586 misses; all 5,762 full overlap missed BOTH. 2303 single attribution 6,412/7,055 misses and all 2,881 full overlap misses. Afterimage average gain ~30.2%, p99.9 slightly worse. Aggregate lifetime process/caller/worker CPU ms 162828.125/97031.25/65765.625 -> 167015.625/88875/78125: lower caller CPU but more total reported CPU. No cross-run comparison or scheduling attribution. Pinned stress exact 432,000 accepted, 512 pins, 323 cancellations/duplicates, 17,488 pool fallbacks, 880 reads after cancel, 200,001 snapshots destroyed, 51,200 exact ordered frames, zero tracked new/delete. Deliberate exhaustion, not proof of host safety. Actual count: 70,094,848 physical cached, 11,845,632 custom cached, 15,239 compact tiles, 1,776 pinned custom wide tiles, 1,374,394 compact full frames. No beta/release.

Next focus substantial end-to-end CPU reduction, not minor queue/kernel changes with the same workload. Actual current owned tile max 256 internal samples from outer 64-host chunking. Audit independence of shared frame preparation versus per-chunk ramps, sample-offset MIDI, output/filter matching and FX; only coalesce scheduling boundaries if exact audio and controls can be verified. Reduce duplicate work/worker scheduling without real-time waits or load-dependent sonic changes. Existing synthetic/native source-only rate cuts failed quality and/or timing; preserve original 4x reference. Reuse existing note-state fixture rather than capture again. Need much larger architectural improvements and all beta gates, including true tails and installer/state rollback, before delivery.

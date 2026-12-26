# Actual Windows scope: source adapter coverage failure

Run 51998363320, job 160772459009, commit dc3998b76ef792fd8919587d13ceefc592738ea2, tree c896ebdf82acffa3f03ab98d1fb6d315469400a7. Windows-2022 AMD64 Family 25 Model 17 Stepping 1 AuthenticAMD. Actual native compile and independent Gin source tap/band checks passed. The 42 processor renders were generated and the final same-source parity and repeat gate passed. The required full source coverage gate failed, not waived.

Artifact 17932312530, actual 111775535 bytes, SHA256 9dcb31d56045ac2e0cd26e4485c746438e529a9b05c4168be3475ad9435a6b8d, all 228 CRC checked independently. Verify.py rechecks all 42 actual host float files, 24-bit WAV PCM and original input identities and trace indices, 36 pooled summaries, lifecycle and tracked allocations. Artifact is raw diagnostics, not a deliverable.

Afterimage Vault case 3: 15,071,328 new source calls and 8,619,936 unsupported-source fallback calls per pass in each new-source arm. All five other cases new-source calls positive and fallback zero. Exact source eligibility includes actual scan zero, warp zero, plain saw/square and independent 8 taps. The one failing case is consistent with its loaded scan modulation, not established by per-reason counters in this run. The next fixture removes only scan-targeting destinations explicitly for the revoiced plain-source experiment and reports each removed destination. The original 119 factory files and the legacy engine remain unchanged; no quality or CPU claim for original custom/moving scan. If coverage still fails inspect the actual cause, not loosen the gate.

Paired 7 legacy /15 new scalar /23 new per-note AVX2 each 14,110 callbacks, misses 13,548 /14,110 /14,103; ALL 5,762 full24/16/no-MIDI callbacks missed in every arm. Full mean/p99.9 ms:

| Case | Legacy 7 | New scalar 15 | New AVX2 23 | deadline |
|---|---:|---:|---:|---:|
|First Light|7.82748/11.9456|8.10903/8.9233|7.90959/9.3239|2.90249|
|Open Water|7.29209/9.3133|8.11191/14.1579|7.88224/9.1901|2.66667|
|Analog Stratus|14.53469/16.2757|16.15070/17.8386|15.79161/22.0874|2.66667|
|Afterimage Vault (fallback)|15.71424/17.5903|16.68218/18.5498|16.38958/20.1308|5.33333|
|Wide Horizon|14.80563/15.7502|16.31420/16.9165|15.90184/18.1699|5.80499|
|Silk Foundry|7.39773/10.3594|8.18003/11.3548|7.95022/8.7543|1.33333|

New per-note source not an end-to-end CPU fix. The deliberately new source is not sample-equivalent to the legacy wave/phase geometry (relative host difference around +2.6 to +3.15 dB); never automatically migrate a saved legacy project. 3.2 seconds truncated, no actual FL Studio or subjective listening, no 108 original regressions/119 factory audit, no installer or state checks. Both new source arms exact to each other and repeats, but required coverage failure retained. No qualification.

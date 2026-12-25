# Run 51705316585: partial exactness, failed coverage, no qualification

Exact tested head ce13c330842dcdde36bb7f7f55b0357d9aa00ea9, Windows Server 2022 AMD64 Family 25 Model 1 Stepping 1, job 159836218031 completed FAILURE. Artifact 17817168142 downloaded 54,340,288 bytes, SHA256 315ae42b9352bdff7d2dec9b91625c7b2c20bb4f392a67e8ae00a6f7047eabc2, ZIP CRC verified. Native build and all 48 kHz timed and counted passes completed. The 96 kHz portion did not start. Ordinary full regression and factory tests were not requested by this CI-only research tag. This is not a release.

Independent extraction: 8 cases × 2250 callbacks × E/G/G/E, 72,000 timed callbacks and 36,000 separate counted. Every timed pass/case reached and finished 24 active including 16 release tails, 16×2 taps, zero tracked allocation/deletion. All four 24-bit PCM digests identical within each case (32 files, 8 parity rows); every measured oscillator route exactly 6,769,664 full16 calls in both counted arms per case, with equal event counts. All per-case timings, 64 trace groups, 32 pooled groups, 96 matched same-note/MIDI groups, 32 PCM metrics and 16 field count rows archived. Full raw trace and PCM remain in the cited diagnostic artifact. Pooled percentiles use linear interpolation, not original order statistics. 2.66667 ms deadline.

| Case | E mean ms | G mean ms | E p99.9 ms | G p99.9 ms | E misses /4500 | G misses /4500 |
|---|---:|---:|---:|---:|---:|---:|
|44|2.42262|2.33528|4.67187|2.88466|292|34|
|46|2.22237|2.21280|3.70446|2.80001|28|12|
|47|2.40199|2.39679|3.97993|3.15423|59|47|
|48|2.52703|2.52557|3.10671|3.38235|185|157|
|49|2.62058|2.53499|3.25453|3.47346|1854|200|
|50|2.61617|2.53181|3.56421|3.20026|1596|166|
|51|2.89933|2.84914|3.58620|3.48426|4318|4314|
|52|2.98968|2.98879|3.63881|3.84493|4315|4315|

Equal-case mean 2.58747→2.54690 ms (−1.57%); misses 12,647→9,245; full 24/16 no-MIDI misses 12,225→8,931; maximum 5.0724→5.7516 ms. Even narrow stress fails timing. Runner variation evident in unchanged/fallback cases, raw cycle counters are not thread CPU or a scheduler explanation. No comparison across runner types.

## Coverage failure and targeted correction

Case51 G actually recorded 6,769,272 each nonshared sustain/decay/release value differences, but zero prepared curved-decay and curved-release visits and 4,490,240 prepared tail-release visits. This was a real gate failure, not a PCM mismatch. Original test set padEnvelopeRange=1 and attack=.025 s, therefore configured attack is .300 s (12x scale, before timing calibration): note group is retriggered roughly every .125 s. It never reaches curved decay. It also intentionally used signature voicing=.65, which takes the musical-tail release path. The original gate must not be relaxed.

Next CI-only test shortens attack only in new diagnostics 50–53 to .001 s (effective .012 s before calibration), retaining original six-second 8-held+16-releasing chord overlap, pad scale, .9 release, hold/decay/curves and full oscillator fields. Original 44/46/47/48/49 untouched; 50–52 otherwise preserve earlier design; new separate 53 disables signature voicing, keeps declick and long release, explicitly tests curved release, whereas 51 retains signature and requires actual prepared musical-tail release. Both must qualify real decay consumption (>1000), 53 requires >1000 real curved-release visits with no musical-tail visits, 51 requires >1000 tail and zero curved release. Unknown target5 in 52 still fails closed. Same exact PCM and all identical full-route and lifetime gates, E/G/G/E at 48 and 96 kHz, now 9 cases ×2250×4×2 =162,000 timed blocks and 81,000 counted. The original G processing patch is unchanged. Native compile and results of revised test are not yet known. Partial CSVs saved before count qualification to assist future failure analysis. No production or quality/budget acceptance changed.

Delayed E/G both still have nonintegrated source-only extra latency and unresolved broad quality/architecture. FM event research archived separately in research-fm-events-0928; neither that mathematical study nor this partial measurement proves production equivalence, live DAW stability or listening quality. Keep 4x production; no Windows installer yet.

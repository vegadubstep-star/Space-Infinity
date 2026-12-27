# Real Windows explicit Gin 4/2/1x diagnostic results
Run 52028168843 job 160867966957 completed SUCCESS (diagnostic execution/coverage, not release quality or CPU). Commit a78ab462626ef56665088cf0c3353cece3b63fd2. Artifact 17944366094, independently downloaded 178407100 bytes, SHA256 aa45ca72637e6399a48c990091b7ec0ed43e5c868037154ba432d90d42795d8b; all 271 ZIP CRCs passed. Windows 2022 AMD family25 model1 step1. Independent verification of 36 actual PCM/raw float and complete semantic input identity / lifecycle / declared latency / zero tracked allocation checks, 36 pooled timing rows, 12 cross-rate metrics and spectral bands. All same-rate parity and actual source/tile coverage passed; 12/12 prior 4x prefix hashes exact, 26/36 raw loaded-state identities; only known fresh Rack UI UUID/Fold refs normalized. All full24 active /16 released/no MIDI, positive true new-route coverage, no fallback or tile invariant failures.

Performance FAIL. Modes 71/95/103 = 4/2/1x. All 28216 callbacks each: misses 23178 / 19225 / 7813. Full overlap 5762 callbacks each: misses 5762 / 5762 / 2947. Median full mean savings 2x 47.88%, 1x 71.93%, same runner. Full mean/p99.9/deadline (ms), six cases, 1x:
- 1.99891 / 3.3685 / 2.90249 (1/900 misses)
- 1.92456 / 2.31 / 2.66667 (0/980)
- 3.84597 / 4.7445 / 2.66667 (980/980)
- 3.98557 / 4.7136 / 5.33333 (0/490)
- 4.15060 / 7.1926 / 5.80499 (4/450)
- 2.08103 / 2.569 / 1.33333 (1962/1962)

Quality FAIL: all 12 strict illustrative compensation screens failed. Constant reported latency 4x/2x/1x: 112/110/106 samples at 44.1k, 115/113/109 at 48k, 163/161/157 at 96k. Compensated relative residual 2x -30.58 to -19.71 dB and 1x -21.19 to -11.54 dB. Peak 2x 0.02548–0.16663, 1x 0.06318–0.40086. 1x low-band magnitude change modest in fixtures but 16–20k up to -8.60 dB (44.1k); 2x high band up to +0.597 dB. No fitted alignment. These are objective signal differences, not listening, alias isolation, or proof of audibility. 8 released notes remained in case1 at 6.4s; case1/4/5 wet tail energy remained. Other cases zero final active; no claim complete tails. No ordinary regression, full factory, warm bank, legacy, installation or DAW proof.

Reject lower-rate promotion: neither lower arm meets CPU + audio gates. No production or legacy change. Do not rerun unchanged rate study.

# Serial time-tile actual native result — 26 December 2026
Run 52013620246 job 160821491558 head 5242fa6e96e35d54989a668b561364627f321cde completed success for the scoped native quick test. Artifact 17938887253 independently downloaded 168235203 bytes, SHA256 59620fb8126cda76a6ee0076d9a544e537fc8013feacb8833523425d99bb0bb3, all 446 ZIP member CRCs verified. Windows Server 2022 AMD64 Family 25 Model 1 Stepping 1. Direct source MSVC 24M exact independent tap ages, 270468 band checks; resident source 20,736,000 ages / 442431 positive and 133569 rejected groups exact active/dormant phases/hints/mix, bounded relative -144.558dB. Actual independent melt/tail 8,847,360 ages / 1,105,920 cohorts / 34,560 exact complete state checks.

Independent verify.py checks actual 60 WAV PCM and raw host f32 hashes/length, input semantic identity (only fresh Rack slot UI UID and corresponding Fold canonicalization), 42/60 identical raw loaded-state bytes, actual trace indices and deadline misses, zero new/delete, 48 pooled callback statistics and 12 bounded quality metrics. All parity, coverage and illustrative screens pass. Exact modes 47/63 and bounded modes 55/71 bit-identical respectively. All six actual 8x2 full-overlap cases have positive tile coverage; minimum full24/16 internal ages 230655 across time tile passes, zero invariant failures. Source unsupported fallback 0. Worst bounded relative -135.673244dB, max peak error 4.76837158e-7. No claim of listening or legacy source equivalence.

| Mode | All misses / 14110 | Full 24 active / 16 released no-MIDI misses / 5762 |
|---|---:|---:|
|47 frame exact|14110|5762|
|63 tile exact|13633|5762|
|55 frame bounded|14110|5762|
|71 tile bounded|13491|5762|

Full mean improvements in same-run pairing: 47→63 17.2/13.63/13.69/12.5/14.27/13.63%, median 13.66%; 55→71 13.79/13.36/13.67/12.87/14.88/13.61%, median 13.64%. Tile bounded full mean / p99.9 milliseconds in fixture order: 7.08686/7.697, 7.09248/9.0951, 14.12949/15.3141, 14.45344/17.62, 14.27937/15.4931, 7.34406/8.0571. Budgets 2.90249, 2.66667, 2.66667, 5.33333, 5.80499, 1.33333. Exact arm and full distributions in reports. This demonstrates an exact substantive but insufficient whole-callback saving. No production promotion. Original 108 regression, 119 factory, complete tails, actual FL playback/listening, installer and rollback skipped. Next scoped candidate separates original control prefix note-major, with count-only stage timing. No overlapping or unchanged run. No rate/tap/quality/pressure/tail cuts.

Reproduce using Python with numpy and the exact scripts/gin_semantic_input_0928.py:
    OPENBLAS_NUM_THREADS=1 python verify.py artifact.zip 168235203 59620fb8126cda76a6ee0076d9a544e537fc8013feacb8833523425d99bb0bb3 extracted

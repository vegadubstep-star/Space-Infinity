# Exploratory native wavetable spectral study — 23 Dec 2026
Not a release candidate. No source changes or extra CI while the macos-15 recovery job is queued. Production remains 4x.

Actual Windows run 51337914816 wave renders: at 48k host, note81 (880 Hz), shape3 clean triangle 9th/11th harmonic are ~2.38/2.39 dB lower than the actual 96k host 4x reference; 3rd/5th/7th within .04–.09dB. Raw shape3 9th/11th within .1dB, and first 12 harmonic comparisons for plain clean saw/pulse within .18dB. This is evidence of clean table bandwidth loss, not proof of an audible defect or the exact cause of metallic tone. Current builtinMipBank uses 256>>level and oscillatorFrameSample chooses lod=log2(abs(step)*1024), at 880/48000 roughly 4.23 (16/8 harmonics); the fade can reduce wanted harmonics far below Nyquist.

Source-only NumPy study `native-mip-study.py` and `native-mip-study.csv` reproduce the authored triangle frame0 and shape37 frames0 and .5 formulas with 512-entry tables (double rather than JUCE float), 3 host rates 44.1/48/96k, seven integer f0 from 113 to 7039 Hz, coherent one-second renders, 63 scenarios for each of 3 paths. Old octave/linear vs dense 22 cap crossfade conservatively bounded at .48/step vs dense with 4-point Catmull-Rom phase interpolation. In-band amplitude error is relative linear norm vs original source harmonic magnitude, cutoff .35*fs, harmonic threshold -80dBc. Nonharmonic FFT energy is ratio to non-DC total, not a complete alias measure (folds coincident with harmonics excluded). Unequal rates and pitch do not imply equal perceived loudness.

| Mode | Worst nonharmonic energy dBc | Median | Median relative amplitude error dB | Worst amplitude error dB |
| --- | ---: | ---: | ---: | ---: |
| Old | -87.13 | -94.53 | -50.24 | -21.36 |
| Dense | -84.54 | -92.83 | -86.10 | -64.09 |
| Dense cubic | -90.23 | -118.98 | -125.67 | -64.25 |

Dense linear lowers magnitude error in 56/63 cases yet worsens nonharmonic energy >3dB in 1 case. Dense cubic lowers amplitude error in 61/63 and nonharmonic energy by at least 2.79dB in all 63. 881Hz/48k triangle old 16/8 crossfade has 44.64dB-below-reference relative magnitude error and some deleted lines, dense 25/20 88.74dB, dense cubic 136dB below; last is double-precision idealized model, not achievable production accuracy claim. Do not use unweighted dB RMS involving removed harmonics as a primary metric.

This is not an integrated DSP test. Strong candidate direction but may worsen callback cost significantly. Full 51*17*22*512 float bank ~39MB decimal vs ~16MB original, +23MB before packed ARM tables, and cubic accesses four points instead of two. Need measured all-family phase/LOD/morph and modulation/warp sideband comparison, normalization/stereo/pitch/DC checks, existing gates and actual full-callback ABBA (both architectures); consider exact harmonic-support-dependent tier reuse, compact bank, efficient coefficient caching and only justified quality modes. No change to legacy 4x/raw semantics, no unvalidated production replacement. Assess actual native ARM results first and prioritize measured high-saw/pulse callback bottlenecks.

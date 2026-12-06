# Infinity — bass/sampler first, 500 sound scenarios

6 December 2026. Completed native audit; installer and public distribution are held.

This pass renders the actual native synthesizer. A scenario can contain several measured assertions; it is counted once. It is not a claim of 500 listening approvals. Windows/FL Studio certification requires that host and remains separate.

| IDs | Scenarios | Purpose |
|---|---:|---|
| 1–80 | 80 | Known 30/50/100/1000/8000 Hz WAVs, four host sample rates, mono/stereo/opposite-phase/right-only files, even and odd host block sizes; compare output with the source. |
| 81–120 | 40 | Five bass oscillator shapes, four notes and both direct/open-filter routes; measure the fundamental, body, peaks and stereo. |
| 121–144 | 24 | Two acid waveforms, three resonance settings and four drive levels; automate a 180 Hz–8.1 kHz cutoff sweep through distortion with cutoff follow. |
| 145–168 | 24 | Lead unison counts, widths and single-note/chord playback; examine body, peaks and mono behaviour. |
| 169–176 | 8 | Sample octave/loop combinations with an independent oscillator layer; verify that the sample fundamental remains present. |
| 177–184 | 8 | Sample glide up/down at four durations; verify destination pitch. |
| 185–200 | 16 | Analogue warmth/movement combinations; examine DC, level, stereo and spectral changes. |
| 201–500 | 300 | Every installed factory sound: repeated notes followed by a sustained phrase, plus a second render with macros fully open and chords for non-bass sounds. |

The 48 kHz authoring phrase uses BS.1770 K weighting and gating. It records loudness, RMS, 4× reconstructed peaks, low/mid spectral balance, low-band stereo correlation, an amplitude contour and a spectrum signature. Similarity candidates and repeated-note flags require interpretation; intentional gates, differing attacks and different registers can legitimately change these measures.

Failures are retained and investigated. Re-running a failed scenario does not increase the distinct scenario count. Meter thresholds are not changed simply to turn failures green.

## Results and changes

All **500 distinct scenarios passed**. All **25 selected native regressions passed** (252.76 seconds), including the fresh 300-preset installation, personal-replacement preservation, sampler/hybrid playback, glide, banks, controls and the new sample-read core checks. Linux VST3 and standalone builds succeeded. All 10,532 host parameter IDs, ranges, defaults and Init values are preserved; original SpaceStack DSP helpers are unchanged.

- **Clearer sampler fidelity:** four-point Hermite reads reduce worst measured 8 kHz level error from **0.951 to 0.165 dB**. Worst 30–100 Hz level error remains below 0.001 dB. The legacy linear path is retained for states using it.
- **Tuned bass loops:** an already-smooth periodic seam now keeps its full period instead of being shortened by overlap crossfading. In the octave-raised loop probes, the fundamental recovers from 0.089/0.028 to approximately 0.120, matching the source amplitude. Unaligned material retains overlap blending. Short buffers, boundaries, forward/reverse looping and five playback rates also passed standalone ASan/UBSan checks.
- **35 safer level corrections:** constant reference gains address measured outliers without changing their samples, envelopes, macros or other audio parameters. Their average distance from the fixed authoring-phrase target falls from **2.68 to 0.66 LU**. Boosted presets were verified below 0.90 in both pre-limiter and reconstructed-peak measurements for the tested phrase and simultaneous fully-open macro/chord state. Other performances and individual macro combinations can differ.
- **Peak headroom:** the highest reconstructed output peak across the 500 scenarios and their normal/stress renders was **−0.608 dBTP**, with no detected clipping.
- **Preset distinctions:** all 44,850 preset pairs were compared using normalized spectrum and envelope signatures. None crossed both review thresholds (spectrum cosine >0.997, envelope cosine >0.995). This numerical screen cannot certify perceived uniqueness across every register and arrangement; no sound was removed on an unsupported similarity assumption.
- **Repeated-note review:** Ion Wire's quieter third hit comes from its intentional rhythmic gate. Its sustained on-segments remain stable. This was retained as part of the sound. The other baseline test flag caused by measuring beyond a transposed one-shot's actual ending was corrected in the probe, not counted as a synth defect.
- **Mix context:** three actual lead renders were combined with an authored kick, offbeat sub and hats. Band ratios and audition files support later listening; they are not a substitute for judging the instrument in a finished track.

### Evidence and reproduction

[500-row ledger](SCENARIOS.csv), [full measurements](SCENARIOS.json.gz), [baseline measurements](BASELINE-SCENARIOS.json.gz), [findings](FINDINGS.json), [level verification](LEVEL-VERIFICATION.json), [unchanged-payload proof](SOURCE-PARITY.json), [native regressions](Native-Regressions.txt) and [validation/fingerprints](VALIDATION.json).

![Measured sampler response and loop fundamental](Sampler-Measurements.png)

Build the `SpaceInfinitySoundAudit` target with `SPACE_INFINITY_BUILD_TESTS=ON`. In a native desktop session (or configured virtual X display on Linux), run `SpaceInfinitySoundAudit <output-directory> matrix` for cases 1–200 and `SpaceInfinitySoundAudit <output-directory> bank 201 501` for all 300 installed sounds. The optional sixth argument is a JSON object of stable preset keys to rerender. `scripts/sound-quality/review.py` merges the resulting scenarios, keeping each ID counted once; `levels.py`, `bake-levels.py` and `validate.py` retain the calibration and parity evidence.

Physical Windows/FL Studio testing and final listening approval remain pending. [Host checklist](WINDOWS-FL-STUDIO-QA.md). No Windows installer or public build is delivered by this pass.

[Current Serum 2 sound-capability comparison](SERUM-COMPARISON.md) distinguishes the manual’s documented features from unmeasured sonic parity.

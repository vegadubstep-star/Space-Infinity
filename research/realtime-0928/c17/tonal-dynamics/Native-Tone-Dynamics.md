# Time-resolved C16 native warm-tone research — not a production voicing decision

22 Dec 2026 UTC. Actual prior native C16 diagnostic 51156903279, candidate c86ae848eb47001f7ca472c9a965badd4e9ee7d0, Windows artifact 17594841015, macOS artifact 17593613514 (previously downloaded and verified). This analysis reads the existing native 24-bit stereo WAV files; it does not execute the new C17 candidate, rerun Actions, copy proprietary synth algorithms, or measure callback performance. C17 run 51181380336 is still in progress.

The existing native warm test has 18 legacy fixtures and 6 exploratory pan/width variants per platform, 126 WAVs ×2 =252 analyzed, including single/dual Osc A/B, saw/pulse/parabolic, 8/12/16 taps, 1/8 notes, widths, phase randomization and detune. Both oscillators select Follow A in this separate tone harness. Effects, sub/noise, pitch drift and many voicing controls disabled. Original full WAV SHA256s are recorded by row. This is the actual existing dry plugin output, not an ideal harmonic reference or a commercial synth comparison.

For the same .5–2 s held interval as the pre-existing static spectrum analysis, a 100 ms Hann window and 20 ms hop produce 71 power observations per clip. 35–120, 120–500, 500–2000, 2–8k and 8–16k Hz band powers are normalized by each clip's total stereo power across all frames (global, not per-frame gain matching; not LUFS). Report p05 energy (low floor of movement), p95–p05 variation, Mid p05, and Side/Mid ratio p05/median/p95. Presence/body ratio median and spread indicate time variation in the spectral balance, not perceptual roughness, aliasing, or harshness. 100 ms windows do not resolve rapid within-window modulation. Low-energy bands/spectral floors must not be interpreted as audible changes.

## Findings

Across 11 dual 16+16 fixtures on each OS with width .9, detune ≥.75 and measurable body, the following are median changes from exactly the corresponding legacy WAV, in dB (both platforms agree to 3 decimal places):

| variant | body p05 | mid body p05 | body p95–p05 | body side/mid median | body side/mid p05 | presence/body median | presence/body spread |
|---|---:|---:|---:|---:|---:|---:|---:|
| body-side-gentle | +.000 | -.006 | -.000 | +4.595 | +4.680 | +.003 | -.003 |
| body-side-mid | +.024 | +.000 | -.001 | +6.680 | +6.788 | -.219 | +.002 |
| body-side-wide | +.001 | -.019 | -.001 | +8.811 | +8.929 | +.000 | -.001 |
| opposite-B-side | -.001 | -.003 | +.002 | +5.303 | +3.412 | -.000 | +.004 |
| pair-flat-B | -.007 | -.008 | +.010 | +7.787 | +3.685 | +.028 | -.018 |
| pair-alternate-B | +.010 | -.024 | -.015 | +10.013 | +6.376 | -.025 | -.001 |

Legacy median body p05 −1.036 dB and body variability .665 dB against globally normalized stereo power. Legacy median body side/mid −36.789 dB, with p05 −39.900 dB: noticeably low relative side power in these specific configurations, despite wide control. Candidate variants increase side proportion substantially in dB but still from a very low absolute baseline. The median improvement in body energy floor is only 0.024 dB or less, and none materially changes variation of the presence/body ratio. The hypotheses therefore address one possible stereo limitation but do not demonstrate fuller central tone, less glassy/metallic sound, or better musical envelope dynamics.

For one vs two identical-shape 16-tap oscillators on three native dry single-note saw fixtures (legacy), adding the second oscillator at mix .5 lowers the body side/mid median by 3.574, 6.375 and 10.876 dB at MIDI 45/57/69 respectively, while body p05 is maintained or improves. It also lowers median presence/body ratio by about 5 dB; at MIDI 57 the variation of that ratio increases from .898 to 3.004 dB. This is observed with existing note-phase, geometry, mixer and downstream nonlinear processing; it does not isolate a single oscillator-phase cause. It guards against the false assumption that two unison stacks necessarily produce greater stereo body or that static brightness alone diagnoses metallic character.

Eight-note native pads at 44.1/96 kHz have legacy median body side/mid −33.401/−33.259 dB; pair-alternate-B −23.738/−23.633 dB while total body p05 only increases .010/.010 dB. Their body side/mid p05 remains −30.016/−29.987 dB. No forced EQ, GUI change or new release voicing. Preserve original presets and saved projects. As the existing previous spectral analysis also found potentially adverse harmonic changes, do not promote any candidate based on this supplemental result. A genuinely intentional optional new voicing could be designed and auditioned separately; exact compatibility remains required for existing banks.

Across platforms, the largest absolute difference in paired body p05 was 0.000000298 dB; body side/mid median 0.000040222 dB, presence/body spread 0.000036436 dB. Full WAV file hashes did not agree across platforms; no bit-exact cross-platform assertion is made. These are measured descriptive metrics, not evidence of DAW playability, audibly judged warmth or universal target. Native listening and real DAW playback not performed. Inspect C17 actual completed results before choosing any default change.

Reproduce with Python, NumPy, SciPy, using exact prior native artifact extraction:
```
python analyze_native_tone_dynamics.py <directory containing win16-evidence and mac16-evidence> native-tone-dynamics.csv
```
Raw per-file metric CSV, including file hashes, is compressed losslessly for archival; decompress with gzip. No release package created.

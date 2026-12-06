# Waveforms, FM and modulation refinement

This pass improves the existing sound engine. It adds no front-panel controls and preserves the existing host parameter IDs, ranges and preset formats. Installer delivery remains on hold.

## What changed

The six Clean VCO families below now have **102 individually revised frames**, with 17 positions in each family. These are waveform revisions, not 102 separate features. `FRAME-REVISIONS.json` records the wave index, position, SHA-256, level, DC and measured difference from its legacy counterpart. The raw/legacy families remain available when Clean VCO is disabled.

| Family | Authored behaviour across its 17 frames |
|---|---|
| Narrow pulse | Duty cycle moves from 12.5% to 22.5%. |
| Wide pulse | Duty cycle moves from 72% to 60%. |
| Rounded saw | Harmonic roll-off increases smoothly while retaining the fundamental. |
| Folded sine | Continuous symmetric folding increases from 1.6 to 3.8. |
| Double sine | Fundamental plus an independently shaped second harmonic. |
| Rectified sine | Full-wave to partly half-wave rectification, with DC removed. |

Cycles are authored at 4096 points, filtered before conversion to 512-point frames, then given nine bandwidth levels. Shared immutable caches are prepared before audio starts. The extra bank consumes approximately 2.6 MiB including retained source cycles and adds cold preparation work; this is not a zero-cost quality change.

Further implementation refinements:

1. FM carrier bandwidth follows the changing phase displacement, including per-voice warp spread.
2. Warped basic carriers use bandwidth-limited tables instead of an uncorrected analytic discontinuity.
3. Clean Bend has a continuous phase mapping; raw legacy Bend remains unchanged.
4. Flexible WT-position modulation is evaluated per sample and per voice for both oscillators. Static route order and sequential clamping remain unchanged.
5. Input and main drive automation also use the existing anti-click smoothing outside the Studio flow.
6. Studio/Vintage analogue coupling retains substantially more sub-bass; Calibrated behaviour remains unchanged.
7. Extended drift, tuning, filter spread, envelope spread and voice-level ranges are reduced to more musical spans.
8. SampleCloud fidelity uses cubic periodic reads and caches its loop-seam classification.
9. Grain startup avoids magnifying almost-zero window sums.
10. Dedicated granular fidelity normalises using the windows actually playing, so density automation does not immediately rescale old grains.
11. Dedicated granular playback respects Freeze.
12. An inactive stored sub level no longer lengthens attack protection or minimum release. Active sub voices retain their longer protection.
13. Legacy zero-release voices without an audible sub use a 1.5 ms protection floor instead of 6 ms.

## Verification and remaining work

`Waveform-Quality.txt` includes 150 waveform/scan cases, 42 eligible generated-wave alias comparisons, nine custom-table comparisons and 27 rendered warp cases. In that warp fixture, 25 of 26 eligible comparisons have lower measured unwanted energy; the geometric mean cleaned/raw ratio is 0.119442. Some reductions are negligible. Saw/Bend at 90% rises from 0.0000762701 to 0.000166019, so this remains a demanding case to refine. These are fixture-specific measurements, not an alias-free claim or a matched comparison with Serum.

Both free and retriggered Oscillator 2 WT modulation render identically at buffer sizes 64 and 257 in the two-note fixture. Disabled-sub envelope difference is zero. Sanitized core checks cover nine cloud operating points, grain-density transitions and 30 Hz analogue coupling.

The 500-scenario audit covers 300 installed factory presets plus 200 sampler, bass, envelope, automation and stress scenarios. Automated measurements and illustrative mix renders do not certify subjective musical quality. Actual producer audition and FL Studio host performance/automation/recall testing remain required. No claim of completing 500 separate implementation changes is made.

Seven measured static preset trims bring those patches to approximately −19 LUFS in the authoring phrase. Their samples, other synthesis parameters and macro routes are unchanged; `SOURCE-PARITY.json` records the proof. Changed presets are re-rendered before merging the final 500-case ledger. The one repeated-note flag is the existing intentionally gated Ion Wire patch; `LEVEL-FLAG-DISPOSITIONS.json` records its previous result and gate settings. Similarity screening finds no candidates at the configured thresholds, which does not replace comparative listening.

The final Linux ledger passes all 500 scenarios, with a highest measured reconstructed peak of **−0.608 dBTP**. All **38 native regressions** passed on sound-engine commit `064ff0f`; after the seven data-only gain changes, all four bank-installation/preset-management follow-up checks and all seven replacement audio renders also passed. Both final Linux VST3 and Standalone products build. `VALIDATION.json` freezes source, product and evidence hashes.

The initial Windows full suite passed 36 of 38 checks; two outdated test fixtures were corrected. The final [validation-only Windows run](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/47681535259) passes all **six affected workflow/editor and bank checks**, the waveform probe and the exact **10,532-record host inventory comparison**. This is an affected-check follow-up, not a fresh full-suite run. The production sound-engine source is identical across these runs. Earlier failures remain recorded in `WINDOWS-VALIDATION.json` and the retained logs.

Native logo coverage now passes **Software Renderer and Direct2D at 100%, 125%, 150% and 200%**. The fixture allocates its 2.1 MiB processor on the heap, matches the reference renderer to the native peer, uses the canonical 1280x868 aspect ratio, and keeps the tested header visible on the 1024px-wide runner desktop. It retains the 150-sample minimum and 90% stroke-coverage requirement, with one-pixel alignment and foreground-contrast guards; complete erasure and lower-stroke clipping must still fail. `WINDOWS-CAPTURE-MANIFEST.json` records all eight native/reference image pairs. `Windows-Native-Observed.png` is an actual final Windows capture.

Packaging and publishing jobs were explicitly skipped in every validation run. Actual FL Studio host testing remains open.

`CALLBACK-TIMING.json` records six 4× processing cases at 48 kHz/128 samples. The eight-note, seven-unison-voices-per-oscillator case exceeds the 2.667 ms callback budget on the shared Linux runner. Passing functional tests does not mean heavy patches are ready for low-latency real-time use. CPU profiling and actual Windows/FL Studio host checks remain open release work.

## Reproduce

Build with `SPACE_INFINITY_BUILD_TESTS=ON` on Linux (a desktop/X display is required for native editor tests), or use `scripts/build-windows.ps1` on Windows. Run CTest with `--output-on-failure`; the waveform probe also accepts an output filename for the 102-frame ledger. Its optional `--timing output.json` mode records callback timings for six combinations of polyphony and unison. Run timing separately from compilation and other audio audits; a shared CI runner is not a studio workstation.

The sound audit takes `output-folder matrix 1 201` and `output-folder bank 201 501`. Merge with `scripts/sound-quality/review.py`. Apply only measured, headroom-safe static gain corrections; re-render changed keys before merging final evidence. `validate-hundred-sound.py` checks the final ledger, native results, host inventory, original Suite hashes and compiled product hashes.

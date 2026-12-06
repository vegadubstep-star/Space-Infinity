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

The initial Windows validation compiled successfully and passed 36 of 38 native tests. Two harness defects were found: an oversized stack-allocated processor fixture, and a logo-coverage region still aimed at the previous left logo instead of the centred, letterboxed wordmark. The fixture now uses heap allocation, and the screenshot check retains its minimum stroke count and 90% native match requirement at the correct coordinates. A deliberately erased-logo negative fixture must still fail coverage. The first follow-up resolves the workflow crash and passes all four bank/preset tests, the waveform probe and the exact 10,532-record Windows host inventory comparison. Its remaining tiny-logo mismatch is an antialias-grid difference (525/622 exact-location matches). The comparison now accepts one pixel of alignment, still requires actual foreground contrast and 90% coverage, and rejects both a completely erased region and a clipped lower half of the foreground. Follow-up verification is recorded separately in `WINDOWS-VALIDATION.json`; the initial failure log remains available. Packaging and publishing stay explicitly skipped. Native Windows success would still not certify FL Studio compatibility.

`CALLBACK-TIMING.json` records six 4× processing cases at 48 kHz/128 samples. The eight-note, seven-unison-voices-per-oscillator case exceeds the 2.667 ms callback budget on the shared Linux runner. Passing functional tests does not mean heavy patches are ready for low-latency real-time use. CPU profiling and actual Windows/FL Studio host checks remain open release work.

## Reproduce

Build with `SPACE_INFINITY_BUILD_TESTS=ON` on Linux (a desktop/X display is required for native editor tests), or use `scripts/build-windows.ps1` on Windows. Run CTest with `--output-on-failure`; the waveform probe also accepts an output filename for the 102-frame ledger. Its optional `--timing output.json` mode records callback timings for six combinations of polyphony and unison. Run timing separately from compilation and other audio audits; a shared CI runner is not a studio workstation.

The sound audit takes `output-folder matrix 1 201` and `output-folder bank 201 501`. Merge with `scripts/sound-quality/review.py`. Apply only measured, headroom-safe static gain corrections; re-render changed keys before merging final evidence. `validate-hundred-sound.py` checks the final ledger, native results, host inventory, original Suite hashes and compiled product hashes.

The actual Windows image is retained as `Windows-Native-Observed.png`. It shows a complete logo. Window capture reduces faint edge contrast compared with the offscreen renderer: the native ROI contains 535 pixels above contrast25, versus 622 reference samples above contrast35. Native contrast10 gives 661 candidates. The check therefore uses contrast10 for native edge presence while keeping RGB tolerance55, one-pixel alignment, minimum150 reference samples and 90% coverage. Complete erasure and lower-foreground clipping remain failing negative fixtures.

The subsequent paired capture isolates a renderer mismatch: Windows default offscreen images can use Direct2D even when the native peer uses software rendering. The software peer is now compared with an explicit SoftwareImageType canvas; Direct2D keeps its native offscreen reference. This avoids using different rasterisation paths as a clipping oracle.

With matching renderers, Windows software capture matches 491/491 reference strokes at100% and512/523 at125%. The next assertion exposed an obsolete fixed1000x760 assumption: WM_DPICHANGED correctly reapplies the1280x868 aspect constrainer, giving1000x678. The native DPI test now requests that canonical size and allows one pixel of OS rounding.

Canonical-size capture passes software rendering through150% scaling. At200%, the1024px-wide runner desktop cuts the2000px-wide window DC: pixel analysis shows columns1024–1999 are black. The logo capture now horizontally centres its tested header on the visible desktop; it continues to verify the native image rather than silently accepting an offscreen region. Full editor bounds remain covered by the separate component-layout checks.

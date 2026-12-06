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

Cycles are authored at 4096 points, filtered before conversion to 512-point frames, then given nine bandwidth levels. Shared immutable caches are prepared before audio starts. The extra bank consumes approximately 2 MiB and adds cold preparation work; this is not a zero-cost quality change.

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

`Waveform-Quality.txt` includes 150 waveform/scan cases, 42 eligible generated-wave alias comparisons, nine custom-table comparisons and 27 rendered warp cases. In that warp fixture, 25 of 26 eligible comparisons improve; the geometric mean cleaned/raw unwanted-energy ratio is 0.119442. This is a fixture-specific improvement, not an alias-free claim or a matched comparison with Serum.

Both free and retriggered Oscillator 2 WT modulation render identically at buffer sizes 64 and 257 in the two-note fixture. Disabled-sub envelope difference is zero. Sanitized core checks cover nine cloud operating points, grain-density transitions and 30 Hz analogue coupling.

The 500-scenario audit covers 300 installed factory presets plus 200 sampler, bass, envelope, automation and stress scenarios. Automated measurements and illustrative mix renders do not certify subjective musical quality. Actual producer audition and FL Studio host performance/automation/recall testing remain required. No claim of completing 500 separate implementation changes is made.

Windows validation is configured as a reports-only workflow with packaging and publishing jobs explicitly skipped. Native Windows regression success would still not certify FL Studio compatibility.

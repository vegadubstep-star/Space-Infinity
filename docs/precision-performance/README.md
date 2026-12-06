# Precision, CPU and filter-context refinement — 6 December 2026

The native development source retains 4× processing. No installer, release archive or public build was produced for this pass.

## Control feel

Existing response curves and host parameter ranges stay intact. Frequency/ratio controls now use 450 px of full travel; time/detune 520 px; gentle/feedback 420 px; bipolar/amplitude 360 px. Continuous wheel and keyboard increments follow this precision adjustment. Shift remains ten times finer. These are physical interaction changes, not new parameter mappings or shorter envelope ranges.

## CPU without changing the rendered samples

Cache unison weights/spreads/normalisation per render chunk, cache invariant analogue-colour/warmth terms until their exact inputs change, and avoid computing filter coefficients unused by the selected path. Wavetable lookup skips log/interpolation work only when the corresponding factor is exactly at its endpoint. Modulation rate, oscillator resolution and oversampling are retained.

The 36 deterministic before/after renders cover unison counts/distributions/stack modes, authored/custom/physical waves, scan/warp, Lab settings, parameter changes and note release. **All 737,280 stereo sample values match exactly** in this native configuration. `AUDIO-COMPARISON.json` records per-case results; the comparison harness is `SpaceInfinityAnalogueWaveProbe --cpu-reference <directory> [compare]`. Reference captures were made before production-core changes; raw floats remain in the local review workspace.

`TIMING-SUMMARY.json` compares two diagnostic runs per version. The seven-voice-unison cases improve by approximately **11–13%** in average median callback time. The largest case still takes about **3.07 ms**, above the **2.67 ms** budget for 128 samples at 48 kHz in this shared Linux environment. This does not establish Windows/FL Studio real-time performance. Earlier `Timing-After` files are intermediate measurements; use `Timing-Final` for the completed core.

## Main-page context and sources

A single contextual knob beside the filter response shows **Velocity to Cutoff**, **Vowel** for the formant filter or **LP/BP/HP** for the morph filter. Input Drive joins Cutoff and Resonance; Character, Env Depth and Saturation form the second row. Duplicate expression controls were removed from the supplementary panel.

Source selection now lives in each oscillator header. A selects the main wavetable/sample engine. B selects its wavetable oscillator or a granular blend derived from A's sample. Its menu also opens the existing granular controls. **This is not an independent second sample-file engine.** Unavailable granular choices are disabled for wavetable A. Existing source/sample-layer automation IDs are retained, and source controls hide with MAIN.

## Compatibility and verification

`HOST-COMPATIBILITY.json` verifies all original 10,532 host parameter IDs, names, types, ranges, defaults and ordering. Nine authorised arp controls are appended after the existing full inventory. Old presets default the new arp to off.

Ten selected native regression suites passed after the audio/arp changes (`Native-Regressions.txt`). Four affected source-header/UI/sampler/pitch suites passed after source relocation (`Source-Header-Regressions.txt`). Final UI and direct-entry follow-up: all three arp/workflow/UI suites pass (`Final-UI-Regressions.txt`). The new exact-entry test initially inspected the disabled arp default; the corrected fixture enables playback before checking its resulting phrase (`Initial-Entry-Check.txt` retains the earlier result). Typed/keyboard pitch edits now explicitly select custom-phrase playback; velocity readouts round to whole percentages. A stale test expecting the old 350 px glide travel was updated to the deliberately revised 520 px travel before the passing run.

Windows/FL Studio recall, automation, real-time performance and listening review remain outstanding for this source revision. Historical hundred-sound audit evidence describes its earlier source snapshot; it is not relabelled as validation of this new arp/CPU revision.

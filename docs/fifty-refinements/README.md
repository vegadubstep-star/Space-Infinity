# Infinity — fifty refinements to the existing instrument

4 December 2026. Development branch; distribution remains held. This pass improves operating the existing sound engines and effects. It adds no synthesis engine, host parameter or factory patch, and changes no effect-processing algorithm.

## The fifty changes

| # | Refinement |
|---|---|
| 1 | Cache each control's response profile, invalidating it when its range, interval or identity changes, instead of repeatedly building string-based policies during painting. |
| 2 | Rebase an ongoing manual turn when host automation changes its base value, so the next mouse movement starts from the current sound. |
| 3 | Ignore wheel events during parameter or modulation dragging to avoid competing edits and nested host gestures. |
| 4 | Respect reversed/natural wheel direction for base values and native modulation amounts. |
| 5 | Ignore non-finite wheel input instead of allowing invalid values into a control. |
| 6 | Bound large Alt-wheel modulation bursts to prevent accidental large depth changes. |
| 7 | Make Shift-wheel genuinely ten times finer on stepped controls using accumulated fractional steps. |
| 8 | Clear opposite-direction wheel residue when reversing direction. |
| 9 | Clear wheel residue when starting a new drag or rebinding a control. |
| 10 | Prevent disabled controls from changing sound through double-click reset. |
| 11 | Prevent disabled modulation targets from starting or continuing an amount drag. |
| 12 | Close active host gestures and release pointer capture when a control is disabled. |
| 13 | Release native and embedded modulation pointer capture when an active control closes. |
| 14 | Escape cancels a base-parameter drag and restores its starting value without a second end gesture. |
| 15 | Escape cancels a native modulation-amount drag while preserving the base parameter. |
| 16 | Share existing exact-entry, copy/paste, reset and navigation keys with embedded FX precision controls, retaining native FX output MUTE entry. |
| 17 | Apply Shift precision to Page Up/Down, as well as ordinary arrows. |
| 18 | Move exactly one legal step per arrow on stepped controls, rather than sometimes skipping several values. |
| 19 | Use ten legal steps for Page Up/Down on stepped controls. |
| 20 | Accept mute and negative-infinity values through paste on output, sub and noise amplitude controls, including text copied from the displayed value. |
| 21 | Show a restrained cyan keyboard-focus outline on sliders and knobs. |
| 22 | Leave the current value intact when exact entry is malformed, empty or contains junk; retain valid MIDI note annotations on sampler-root values. |
| 23 | Decode UTF-8 unit symbols and Unicode minus signs explicitly rather than relying on ambiguous 8-bit string construction. |
| 24 | Accept a single decimal comma in exact numeric entry. |
| 25 | Accept well-formed scientific notation while rejecting malformed or overflowing exponents. |
| 26 | Accept microseconds, display very short times in microseconds, and make bare-number entry follow that displayed unit. |
| 27 | Accept spelled-out second and millisecond units. |
| 28 | Accept explicit minutes, clamping safely to the parameter's existing range. |
| 29 | Accept kHz and the common short `k` suffix, case-insensitively. |
| 30 | Use explicit, consistent Hz/kHz frequency readouts with suitable low-rate precision. |
| 31 | Reject mismatched units, such as Hz in an envelope time field, without changing the sound. |
| 32 | Preserve free-LFO and chorus/flanger/phaser period entry and extend it to the supported explicit time units. |
| 33 | Reject zero or negative LFO periods instead of turning an invalid period into a different rate. |
| 34 | Accept `C`, `centre` and `center` in pan entry. |
| 35 | Align pan percentage/L/R entry with clear centre and directional percentage readouts. |
| 36 | Clamp large numeric gain requests before exponentiation, avoiding infinite gain values. |
| 37 | Display near-unity amplitude gain as `0.00 dB`, avoiding misleading negative zero. |
| 38 | Switch a rounded 1000 ms display to seconds cleanly at the unit boundary. |
| 39 | Guard non-finite UI curve values and collapsed ranges before constructing display positions. |
| 40 | Include the control's musical range in its help, and explain legacy long-envelope values when present. |
| 41 | Explain dragging modulation-source buttons, reviewing destinations and adjusting independent amounts in their tooltips. |
| 42 | Escape in preset search clears only the query, preserving category, tag and favourite context. |
| 43 | Enter in search loads the result and moves keyboard focus to the preset list. |
| 44 | Clear restores saved bank order as well as filters, and is disabled when there is nothing to clear. |
| 45 | Add presets to recent history only after a successful load. |
| 46 | Expose full row names, creators, categories, tags and loaded state through tooltips and accessible row names; label metadata editors explicitly. |
| 47 | Improve browser scanning with taller rows, category boundaries, and a distinct colour for the currently loaded sound. |
| 48 | Show a list-focus cue, an informative empty-result message and current-sound metadata when no result is highlighted; F2 requires a real result. |
| 49 | Keep context-menu copy/favourite actions attached to the original stable preset key rather than a changing selection index; retain filter selection across case-only metadata changes. |
| 50 | Tokenize search once per query, normalize only the fields it needs, and bound long queries to keep the browser responsive. |

## Compatibility and verification

Host IDs, order, ranges, defaults, factory assets and modulation normalization remain unchanged. Existing one-second main amp editing limits and legacy long-envelope recall remain intact. The original SpaceStack DSP/helper fingerprints remain preserved; its embedded UI bindings are documented separately.

`RefinementChecks.h` adds interaction, numeric, search and browser checks inside the existing Studio Workflow test, keeping the test suite at 33 tests. The earlier five-scale control tests remain in place. All 33 native regressions passed in the full run. Nine final rechecks also passed after retaining sampler MIDI-note annotations, FX output MUTE entry and FX period entry. The final-source focused checks cover these cases explicitly.

- [Validation and production binary/source fingerprints](VALIDATION.json).
- [Complete parameter/profile compatibility](COMPATIBILITY.json): all 10,532 records are identical to the prior pass.
- [Full regression run](Native-FullRun.txt), [final compatibility rechecks](Native-Final-Rechecks.txt), [original FX proof](Native-FX-Proof.txt).
- [Main](images/Main.png), [compact](images/Compact.png), [preset browser](images/Preset-Browser.png), [preset editing](images/Preset-Editing.png), [sampler](images/Sampler.png), [populated FX rack](images/FX-Rack.png).
- [Fingerprints and dimensions of all 56 native screenshots](SCREENSHOT_MANIFEST.json), including 100/125/150/175/200% raster scales.

Both Linux VST3 and standalone targets built successfully. The bank and sound-processing algorithms retain the prior versions. Native Linux evidence does not establish physical Windows/FL Studio DPI, pointer capture or host behavior.

No Windows installer or public release is delivered by this pass.

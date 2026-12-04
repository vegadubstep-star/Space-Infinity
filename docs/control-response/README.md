# Space Infinity — instrument control refinement

Development work, 4 December 2026. This is an unreleased source refinement; the old Windows installer is not a build of these changes.

## Interaction specification

The shared native/embedded FX control layer uses relative vertical movement with no initial click jump. Standard controls use 240 desktop logical pixels over their range; pan uses 280, mix/tuning controls 300, and frequency, time, detune, resonance, feedback and modulation depth use 350. Shift reduces movement by ten. Horizontal jitter does not turn a rotary knob. Changes in fine mode during a gesture are incremental rather than recalculated from the original click. Host gesture start/end notifications remain intact. JUCE's unbounded mouse capture remains responsible for crossing screen edges.

Wheel adjustment uses 1% of normalized travel for an ordinary 0.1 wheel event, ten times finer with Shift. Discrete controls accumulate small wheel events and take whole steps. Pan gently snaps to centre outside fine mode. Knob double-click resets; value labels retain exact text editing. Individual assignment amounts remain bipolar, independently editable and removable, and display two decimal places. The modulation inspector distinguishes base from current values.

## Curves and units

| Parameter family | UI response | Purpose |
| --- | --- | --- |
| Cutoff, free LFO/FX rates, frequency | Logarithmic | Equal musical intervals occupy equal travel |
| Envelope and other times | Fourth power (glide: fifth power) | More travel for short attacks, holds and releases |
| Unison detune | Power 2.5 | Subtle spread before wide supersaws |
| Resonance, input drive, saturation | Quadratic | Gradual low-level intensity |
| Linear-amplitude output, sub, noise | Squared amplitude; dB text | Usable quiet levels and explicit gain |
| Parameters already stored in dB | Linear dB | Preserve their perceptual gain scale |
| Feedback | Flattened near limits | More control near regeneration |
| Ratio / Q | Logarithmic where positive | Precision over a large ratio range |
| Signed depths and other bipolar controls | Centred signed linear | Predictable zero and polarity |
| Octaves, semitones, switches, choices | Whole steps | Avoid meaningless intermediate values |

For main attack/release with the one-second ceiling, the validated fourth-power law places 5, 10, 25 and 50 ms at approximately 26.6%, 31.6%, 39.8% and 47.3% of the turn. Around 10 ms, one logical pixel changes time by approximately 0.36 ms, or 0.036 ms with Shift. These are calculations from Infinity's implemented mapping, not measurements of commercial references.

These are **UI mappings**. Host parameter ranges, IDs, ordering, defaults, stored preset values and modulation normalization remain unchanged. They are not reverse-engineered Serum DSP.

Time values below one second display milliseconds. Explicit `ms` and `s` are supported. A number without units follows the unit currently displayed; typing `10` into a milliseconds display no longer enters ten seconds. Native millisecond parameters convert units once. Output-amplitude entry accepts dB, mute, and legacy percentage text.

Main amplitude attack/release edits stop at one actual second, including exact entry and reset paths. Existing presets using the historical ×3 timing switch load with their original values; opening the editor does not rewrite them. Editing one endpoint does not shorten the other. Legacy long values can therefore be displayed beyond the new editing ceiling. This compatibility exception also applies to old host automation; changing host ranges would break recall. Filter and other envelopes retain their longer ranges.

## Layout and materials

The 1280 × 840 design keeps sources across the top, filter/routing/sub/noise on the right, equal-height amp/filter/LFO editors below, and performance/voicing/glide/pitch above the keyboard. A larger performance strip and a separate taller first filter row give the key tone controls room. Primary cutoff/resonance and macros have a larger knob body; supporting controls use a consistent smaller body, constrained by their cell. The restrained graphite, machined metal, original blue/cyan SpaceStack palette and Orbital Trance / Infinity identity remain.

The resizable window can fit smaller logical desktops at high DPI. Screenshot raster scale is not the same as native Windows DPI: local captures and synthetic transform tests cover 100/125/150/175/200%, while physical Windows/FL Studio pointer capture and display scaling require that host to be tested before release.

## Audio responsiveness

Manual/automated filter input-drive base values use a 10 ms ramp at the internal sample rate. The modulation offset is added after the base ramp so fast modulation is preserved. Original-sample audition and legacy signal flow retain their existing behavior. Glide reserves half its travel for approximately 0–16 ms, keeping short slides easy to set. No additional audio latency or audio-thread allocation is introduced. Existing cutoff and saturation smoothing is retained.

## Primary reference research

- [Serum 2: Using Knobs and Sliders](https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders): relative dragging, Shift fine adjustment, exact text, mouse wheel and modulation context menus. The user's requested knob-double-click reset takes precedence over Serum's double-click text-entry convention.
- [Diva official user guide](https://u-he.com/downloads/manuals/plugins/diva/Diva-user-guide.pdf): Shift fine adjustment, wheel editing, distinct analog envelope behaviors and separate output balancing. Envelope character is circuit/model dependent; there is no single universal analog response curve.
- [Vital published parameter definitions](https://github.com/mtytel/vital/blob/main/src/common/synth_parameters.cpp): fourth-power time display scaling illustrates why short-time resolution matters. Its published attack/decay/release endpoint 2.37842 under quartic scaling corresponds to approximately 32 seconds, not a recommended Infinity maximum. No Vital code was copied.
- [Spire official manual](https://static.reveal-sound.com/downloads/manuals/Spire_Manual_ENG.pdf): fine movement and separate octave/note/fine pitch controls.

- [Phase Plant / Kilohearts basic usage](https://kilohearts.com/docs/basic_usage) and [interface overview](https://kilohearts.com/docs/phase_plant): vertical movement, Shift fine adjustment, double-click reset, numeric context editing and linked envelope graph/controls. Its separation of generators, effects and modulators supports keeping Infinity's primary sound path obvious.

Commercial plugin binaries were not available for direct physical gesture measurements or listening comparisons. Pixel travel, detune laws and response exponents here are Infinity design decisions tested locally, not claims of exact Serum/Spire/Diva equivalence. The one-second main amp limit is the owner's requirement, not a competitor norm.

## Evidence

![Audited parameter response curves](RESPONSE_CURVES.png)

The exported parameter audit records every host parameter, including inactive compatibility controls and repeated FX slots. Automated mathematical coverage is not a claim that a human listened to every combination. All **33 distinct native regressions passed** across the full run and 15 final rechecks. The initial run retained obsolete property/coordinate assertions from the previous UI; these were replaced with checks of actual parameter motion, rendered ring position, the current window limits and the centred logo. One pad test could not launch during a simultaneous test-binary relink; it passed when rerun after the build. No relinking occurred during final rechecks.

- [Validation results](VALIDATION.json), [host compatibility](PARAMETER_COMPATIBILITY.json), [complete parameter CSV](PARAMETER_AUDIT.csv), [compressed audit](PARAMETER_AUDIT.json.gz).
- [Full run](Native-FullRun.txt), [final rechecks](Native-Final-Rechecks.txt), [original FX verification](Native-FX-Verification.txt), [binary/source provenance](BUILD_PROVENANCE.json).
- [Main](images/Main.png), [compact](images/Compact.png), [sampler](images/Sampler.png), [populated FX rack](images/FX-Rack.png), [gate](images/Gate.png).
- [Advanced pages](images/Engine-Pages.png), [control details](images/Controls.png), [preset effects](images/Preset-FX.png), [all 56 raw capture fingerprints](SCREENSHOT_MANIFEST.json).

The VST3 and standalone binaries are verified **Linux builds**, held locally. This does not certify Windows/FL Studio operation. Physical Windows DPI, unbounded pointer capture and final host behavior remain release checks; no updated Windows installer or public release has been delivered.

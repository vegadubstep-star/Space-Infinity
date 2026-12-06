# Infinity — 100 existing-control refinements

6 December 2026. Development source only; installer and public release remain held.

This is one focused refinement pass: 40 individual control-response policies, 40 contextual parameter explanations and 20 layout/filter-editor changes. It adds no synthesis engine, host parameter or preset. Response curves change **front-panel travel and entry**, not saved values, automation normalization or sound-processing algorithms. Existing sounds are not revoiced. The purpose is to make subtle sound shaping more deliberate and easier to understand.

## Implemented changes

| # | Area | Change |
|---|---|---|
| 1 | `chorusDelay` response | Precise short chorus delay; native milliseconds. |
| 2 | `delayTime` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 3 | `echoTimeL` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 4 | `echoTimeR` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 5 | `gateDelay` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 6 | `gateFade` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 7 | `scopeWindow` response | Seconds-based timing with expanded short-time travel and explicit time units. |
| 8 | `gateLow` response | Logarithmic crossover tuning with Hz/kHz entry. |
| 9 | `gateHigh` response | Logarithmic crossover tuning with Hz/kHz entry. |
| 10 | `compXLow` response | Logarithmic crossover tuning with Hz/kHz entry. |
| 11 | `compXHigh` response | Logarithmic crossover tuning with Hz/kHz entry. |
| 12 | `grainDensity` response | Logarithmic grains-per-second density: retain fine control over sparse textures. |
| 13 | `osc1WTSpread` response | Expanded low wavetable-spread travel for subtle differences between unison voices. |
| 14 | `osc2WTSpread` response | Expanded low wavetable-spread travel for subtle differences between unison voices. |
| 15 | `osc1Range` response | Expanded low-spread travel for tight unison before wide settings. |
| 16 | `osc2Range` response | Expanded low-spread travel for tight unison before wide settings. |
| 17 | `osc1WarpAmount` response | Quadratic response makes subtle colour and modulation easier to set. |
| 18 | `osc2WarpAmount` response | Quadratic response makes subtle colour and modulation easier to set. |
| 19 | `oscMelt` response | Quadratic response makes subtle colour and modulation easier to set. |
| 20 | `soundLife` response | Quadratic response makes subtle colour and modulation easier to set. |
| 21 | `labWarmth` response | Quadratic response makes subtle colour and modulation easier to set. |
| 22 | `labMovement` response | Quadratic response makes subtle colour and modulation easier to set. |
| 23 | `labVariation` response | Quadratic response makes subtle colour and modulation easier to set. |
| 24 | `analogueCharacter` response | Quadratic response makes subtle colour and modulation easier to set. |
| 25 | `sampleCloudMix` response | Quadratic response makes subtle colour and modulation easier to set. |
| 26 | `sampleSmear` response | Quadratic response makes subtle colour and modulation easier to set. |
| 27 | `sampleDarken` response | Quadratic response makes subtle colour and modulation easier to set. |
| 28 | `grainSpray` response | Quadratic response makes subtle colour and modulation easier to set. |
| 29 | `grainSpread` response | Quadratic response makes subtle colour and modulation easier to set. |
| 30 | `filterVelocity` response | Quadratic response makes subtle colour and modulation easier to set. |
| 31 | `pitchEnvVelocity` response | Quadratic response makes subtle colour and modulation easier to set. |
| 32 | `ampVelocity` response | Quadratic response makes subtle colour and modulation easier to set. |
| 33 | `chorusDepth` response | Quadratic response makes subtle colour and modulation easier to set. |
| 34 | `flangerDepth` response | Quadratic response makes subtle colour and modulation easier to set. |
| 35 | `phaserDepth` response | Quadratic response makes subtle colour and modulation easier to set. |
| 36 | `compAmount` response | Quadratic response makes subtle colour and modulation easier to set. |
| 37 | `dimensionWidth` response | Quadratic response makes subtle colour and modulation easier to set. |
| 38 | `dimensionTone` response | Quadratic response makes subtle colour and modulation easier to set. |
| 39 | `osc1WarpSpread` response | Quadratic response makes subtle colour and modulation easier to set. |
| 40 | `osc2WarpSpread` response | Quadratic response makes subtle colour and modulation easier to set. |
| 41 | `cutoff` guidance | Brightness and filter tuning. Lower it for a darker sound; use Filter Amount for note-shaped sweeps and LEVEL MATCH to compare brightness at a steadier level. |
| 42 | `attack` guidance | Time for the amp to open. Start around 1–3 ms for punch with fewer clicks; use Shift for very tight timing. |
| 43 | `release` guidance | Time for the note to fade after key release. A few milliseconds avoids abrupt cuts; long releases use more overlapping voices. |
| 44 | `filterAttack` guidance | Time for the filter envelope to reach its peak. Short values make acid and pluck attacks immediate; Amount sets the sweep depth. |
| 45 | `filterDecay` guidance | Time for the filter envelope to fall to Sustain. Shorter settings tighten bass and acid; longer settings open the note for longer. |
| 46 | `filterRelease` guidance | Time for the filter envelope to return after note-off. The amp must remain audible for this tail to be heard. |
| 47 | `labWarmth` guidance | Adds circuit saturation, body and subtle noise through the existing analogue model. Enable Analogue Lab and compare at equal output level. |
| 48 | `labMovement` guidance | Adds slow drift and thermal movement. Enable Analogue Lab; low settings give life without obvious pitch wobble. |
| 49 | `labVariation` guidance | Adds differences between voices and filter responses. Enable Analogue Lab; keep low for a tight bass or focused lead. |
| 50 | `osc1WarpAmount` guidance | Strength of oscillator A warp. Select a warp mode first; FM adds harmonics quickly, so begin with a small amount. |
| 51 | `osc2WarpAmount` guidance | Strength of oscillator B warp. Select a warp mode first; use small amounts for a contrasting upper layer. |
| 52 | `osc1Range` guidance | Maximum unison pitch span in cents for oscillator A. Detune scales this range; tune small ranges for a tighter lead. |
| 53 | `osc2Range` guidance | Maximum unison pitch span in cents for oscillator B. Detune scales this range; keep bass spreads restrained. |
| 54 | `osc1Rand` guidance | Random starting phase for A voices. High values vary attacks; low values give more repeatable transients when phase retriggers. |
| 55 | `osc2Rand` guidance | Random starting phase for B voices. Use a different setting from A for a less uniform layered attack. |
| 56 | `osc1Phase` guidance | Starting phase for A when phase retriggers. Combined with Random, this shapes the attack rather than the note pitch. |
| 57 | `osc2Phase` guidance | Starting phase for B when phase retriggers. Small phase changes can alter how the two layers reinforce each other. |
| 58 | `wavetableScan` guidance | Position through oscillator A wavetable frames. A single-frame table stays unchanged; use a multi-frame table for evolving tone. |
| 59 | `osc2WTPos` guidance | Position through oscillator B wavetable frames when independent wavetable position is enabled. |
| 60 | `filterVelocity` guidance | Extra filter opening from note velocity. Gives acid accents and expressive plucks; Amount and base Cutoff still shape the result. |
| 61 | `ampVelocity` guidance | How strongly note velocity changes loudness. Lower it for even organ-style notes; raise it for expressive piano and plucks. |
| 62 | `pitchEnvVelocity` guidance | How strongly velocity changes pitch-envelope depth. Use a small Pitch Amount for accented attacks without obvious pitch sweeps. |
| 63 | `gateLow` guidance | Lower frequency split. With Bass only, process below this crossover; Full range ignores the split. |
| 64 | `gateHigh` guidance | Upper frequency split. Sets the upper edge of Mid band and the start of High band; Full range ignores it. |
| 65 | `compXLow` guidance | Low-to-mid compressor crossover. In Multiband mode, choose where bass dynamics become midrange dynamics. |
| 66 | `compXHigh` guidance | Mid-to-high compressor crossover. In Multiband mode, separates presence and air from the main body. |
| 67 | `chorusDepth` guidance | Pitch movement inside the classic chorus. Start low for width without seasickness; use Dimension mode for a steadier alternative. |
| 68 | `chorusDelay` guidance | Base chorus delay in milliseconds. Short times sound closer and comb-like; longer times give a more separated layer. |
| 69 | `flangerDepth` guidance | Depth of the flanger sweep. Begin low and raise Dry/Wet gradually; Feedback controls the resonant intensity. |
| 70 | `phaserDepth` guidance | Width of the phaser sweep around its centre frequency. Low values give subtle motion without changing the whole tone. |
| 71 | `distDrive` guidance | Amount of nonlinear drive. HOT RANGE adds stronger saturation; trim OUTPUT GAIN after setting character. |
| 72 | `distMix` guidance | Blend distortion with the clean signal. Lower values retain the transient and bass body while adding upper harmonics. |
| 73 | `distInput` guidance | Gain before the distortion stage. Raise it for quieter filtered acid sounds, then use OUTPUT GAIN to balance the finished level. |
| 74 | `distFrequency` guidance | Frequency of the distortion filter when its position is Pre or Post. FOLLOW CUTOFF links this frequency to the main filter. |
| 75 | `distQ` guidance | Focus of the distortion filter. High values emphasise a narrow band and can sound much louder near resonance. |
| 76 | `dimensionWidth` guidance | Stereo width of the Dimension chorus. Compare in mono and keep a bass foundation centred. |
| 77 | `dimensionTone` guidance | Brightness of the Dimension return. Turn down for a softer blend behind the dry attack. |
| 78 | `echoTimeL` guidance | Left delay time when tempo sync is off. In sync mode the note division determines timing; use Offset for variations. |
| 79 | `echoTimeR` guidance | Right delay time when unlinked and tempo sync is off. Link uses the left timing; synced timing follows its note division. |
| 80 | `levelMatch` guidance | Compensates filter-related loudness changes while opening a pluck into a lead. Leaves the master output control available for final level setting. |
| 81 | Readable filter response | Increase the main response display from 36 to 64 logical pixels, while keeping it shallower than the envelope plots. |
| 82 | Filter amplitude grid | Show restrained response guide lines in the medium-height display. |
| 83 | Filter frequency scale | Show 100 Hz, 1 kHz and 10 kHz positions on the main page. |
| 84 | Filter editor placement | Move EDIT into the display footer so it does not obscure the response curve. |
| 85 | Unclipped scale labels | Draw the frequency labels outside the response clipping region in a readable secondary colour. |
| 86 | Room for controls | Increase the logical canvas from 1280×840 to 1280×868 and derive desktop fitting, aspect and resize limits from that height. |
| 87 | Aligned source cards | Give both oscillator cards the same extra height; keep knob diameters and the lower control area intact. |
| 88 | Matched modulation graphs | Match both main LFO graph heights to the amp envelope, which also establishes the filter envelope graph height. |
| 89 | Filter accessible identity | Name, title and describe the response editor and its editing shortcuts. |
| 90 | Visible filter focus | Draw a subtle focus border and repaint on keyboard focus changes. |
| 91 | Focus when shaping | Give the filter graph keyboard focus when clicked, so Escape and arrow shortcuts reach it. |
| 92 | Disabled filter click guard | Prevent a disabled response graph from starting a drag. |
| 93 | Disabled and popup reset guard | Prevent disabled controls and popup double-clicks from resetting the filter tone. |
| 94 | Balanced disable lifecycle | End both cutoff and resonance host gestures if the response editor is disabled mid-drag. |
| 95 | Fractional drag coordinates | Use floating-point screen deltas rather than integer accumulated mouse travel. |
| 96 | Continuous Shift precision | Apply fine movement incrementally so changing Shift during a drag does not jump the tone. |
| 97 | Continuous axis locks | Consume movement while an axis is locked, avoiding accumulated travel when Alt or Ctrl is released. |
| 98 | Automation-aware graph editing | Rebase each increment on the current cutoff and resonance so external edits are preserved until further movement. |
| 99 | Range-derived cutoff travel | Derive the logarithmic cutoff span and limits from the actual parameter rather than hard-coded numbers. |
| 100 | Physical resonance limits | Apply the real resonance range to graph movement, avoiding dead travel above the 0.95 maximum. |

## Analogue character with the existing instrument

Enable the analogue engine and Analogue Lab. Start with a little **Warmth**, then low **Movement** and **Variation**. These map onto existing saturation, body, drift and voice differences. Add gentle pre-filter drive and keep oscillator random phase for less uniform attacks. Use restrained unison and light Dimension chorus on the upper layer, with a stable centred sub. Compare at the same loudness. More noise, pitch drift or drive is not automatically more convincing.

## Verification

All 19 selected native regressions passed in 170.48 seconds. Linux VST3 and standalone builds succeeded. All 10,532 host parameter records are unchanged; the audit confirms exactly 40 front-panel response changes. Original SpaceStack DSP/helper fingerprints remain intact. All 53 native captures were regenerated from the final smoke binary. The existing Studio Workflow regression now checks every new runtime response policy, time conversion, sync readout preservation, filter fine dragging, cancellation, automation rebasing and disabled editing. It retains the complete 10,532-parameter monotonic/inverse checks and five-scale knob interaction checks. Native captures cover regular, compact and sampler layouts. Linux verification does not establish physical Windows/FL Studio behaviour.

Native views: [Main](images/Main.png), [compact](images/Compact.png), [sampler with oscillator](images/Sampler.png).

Evidence: [validation](VALIDATION.json), [parameter compatibility](COMPATIBILITY.json), [native regressions](Native-Regressions.txt), [build log](Native-Build.txt), [capture manifest](SCREENSHOT_MANIFEST.json).

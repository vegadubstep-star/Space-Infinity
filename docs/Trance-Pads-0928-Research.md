# Original Infinity 0.9.28 trance pads — design intent
The 26 Pads-category states replace the existing factory voicings, retaining stable IDs and names for browsing/migration. The other 93 states are byte-for-byte preserved. All patches are original recipes, not imported commercial preset files or copyrighted musical passages.

## Research translated into patch design
- Adam Szabo, *How to Emulate the Super Saw*, 2010: independently detuned oscillators, subtle detune for pads, centre/side balance and varying phase (https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf). First Light, Convergence and Wide Horizon use different independently voiced saw stacks, tone and register, not copies.
- Gordon Reid, Sound On Sound, *Synthesizing Strings: PWM & String Sounds* (https://www.soundonsound.com/techniques/synthesizing-strings-pwm-string-sounds) and *Modulation* (https://www.soundonsound.com/techniques/modulation): slow modulation of pulse width and detuned sources can produce evolving ensembles. Analog Stratus and Polar Chorus use low-count PWM with distinct other layers; other pads use independent slow source/filter movement.
- Allan Morrow, *Trance Pads & Breakdown Insight* (https://allanmorrowstudios.com/trance-pads-breakdown-insight/) and *Creating & Layering Trance Pads* (https://www.youtube.com/watch?v=azwcq-qcwnA): functional separation of lower support and air, evolving layers and stereo depth. Each patch has its own combination, independent B-layer envelope and musical dynamics.
- MusicRadar, *How to create evolving ambient pads with oscillator stacking* (https://www.musicradar.com/how-to/how-to-create-evolving-ambient-pads-with-oscillator-stacking) and *6 ways to personalise your pad sound* (https://www.musicradar.com/tuition/tech/6-ways-to-personalise-your-pad-sound-618062): independent oscillator motion and source-first design, not only effects. Each pad has three slow, intentionally different rates and phase offsets, distinct wave/register combinations and editable macros.
- Sound On Sound, *5 Biggest Mixing Mistakes (And How To Avoid Them)* (https://www.soundonsound.com/techniques/5-biggest-mixing-mistakes-and-how-avoid-them): space should separate front/back, not overwhelm direct tone. Independent wet HP/LP, varied decay, pre-delay, filtered feedback, gentle ducking, correct stereo timing. The rack is the sole wet chain; no hidden legacy duplicates.

Native rendering and measurement determine technical safety and differentiation. Subjective mix/song suitability still needs Daniel's ears in his DAW. The qualification is explicitly 48 kHz/512 samples with eight overlapping MIDI notes, not unlimited polyphony, 128-sample latency or other systems.
- Paul White, Sound On Sound, *Using Effects With Keyboards* (https://www.soundonsound.com/techniques/using-effects-keyboards): different attack times for layers and chorus before reverb suit ensemble pads. The B oscillator attacks separately, and conventional ensemble chains put chorus before the hall/plate.
- Sound On Sound, *Reverb: First Principles* (https://www.soundonsound.com/techniques/reverb-first-principles): audition the mono sum rather than assuming broad stereo translates.
- MusicRadar, *Trance gate* (https://www.musicradar.com/news/overused-production-technique-trance-gate): the rhythmic sustained texture provides a contrasting functional pad rather than another slowly swept saw. Eighth Light uses a smoothed pattern with nonzero floors and protected low frequencies.

## Correction from Daniel's listening feedback
The original WAVs sounded too similar and metallic. Measured actual wet preview
median L/R correlation was 0.911, with First Light nominal stereo-side RMS 16.3 dB
below mid and Wide Horizon 16.9 dB below. A direct-Gin revision switches Pad
states from the older centre-anchored Ensemble geometry to neutral equal-power
Gin distribution, uses near-full phase randomization (not coherent centre
pairs), turns off common Signature, Body Density and the post-voice fixed
low-mid scoop/air shelf, and preserves analogue ZDF and Melt options.
PWM uses the existing Infinity warp path; it is not misrepresented as a
direct-stack render. Oscillator ratios, wave blends, register, filter responses
and attack/decay profiles are deliberately varied. Subsequent actual native
wet preview median correlation was 0.433 (dry 0.515); First Light wet side/mid
was -3.1 dB, Wide Horizon -0.8 dB. These are measured differences, not subjective
approval. All 52 preliminary native 48 kHz/512-sample overlapping eight-note
stress cases passed; the previous native "premium signature" expectation
must be updated for intentionally clean Pad states only, not the safety checks.
Actual individual gain calibration follows the subsequent native dry/wet and
phrase peak measurements, before the final requalification.

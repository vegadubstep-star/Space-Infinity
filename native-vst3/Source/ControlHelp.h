#pragma once
#include <JuceHeader.h>

// Musical explanations shared by compact controls and their expanded editors.
// These describe real parameter behaviour; no extra controls or DSP are added.
namespace controlhelp {
inline juce::String forParameter(const juce::String& id){
    if(id=="cutoff")return "Brightness and filter tuning. Lower it for a darker sound; use Filter Amount for note-shaped sweeps and LEVEL MATCH to compare brightness at a steadier level.";
    if(id=="attack")return "Time for the amp to open. Start around 1–3 ms for punch with fewer clicks; use Shift for very tight timing.";
    if(id=="release")return "Time for the note to fade after key release. A few milliseconds avoids abrupt cuts; long releases use more overlapping voices.";
    if(id=="filterAttack")return "Time for the filter envelope to reach its peak. Short values make acid and pluck attacks immediate; Amount sets the sweep depth.";
    if(id=="filterDecay")return "Time for the filter envelope to fall to Sustain. Shorter settings tighten bass and acid; longer settings open the note for longer.";
    if(id=="filterRelease")return "Time for the filter envelope to return after note-off. The amp must remain audible for this tail to be heard.";
    if(id=="labWarmth")return "Adds circuit saturation, body and subtle noise through the existing analogue model. Enable Analogue Lab and compare at equal output level.";
    if(id=="labMovement")return "Adds slow drift and thermal movement. Enable Analogue Lab; low settings give life without obvious pitch wobble.";
    if(id=="labVariation")return "Adds differences between voices and filter responses. Enable Analogue Lab; keep low for a tight bass or focused lead.";
    if(id=="osc1WarpAmount")return "Strength of oscillator A warp. Select a warp mode first; FM adds harmonics quickly, so begin with a small amount.";
    if(id=="osc2WarpAmount")return "Strength of oscillator B warp. Select a warp mode first; use small amounts for a contrasting upper layer.";
    if(id=="osc1Range")return "Maximum unison pitch span in cents for oscillator A. Detune scales this range; tune small ranges for a tighter lead.";
    if(id=="osc2Range")return "Maximum unison pitch span in cents for oscillator B. Detune scales this range; keep bass spreads restrained.";
    if(id=="osc1Rand")return "Random starting phase for A voices. High values vary attacks; low values give more repeatable transients when phase retriggers.";
    if(id=="osc2Rand")return "Random starting phase for B voices. Use a different setting from A for a less uniform layered attack.";
    if(id=="osc1Phase")return "Starting phase for A when phase retriggers. Combined with Random, this shapes the attack rather than the note pitch.";
    if(id=="osc2Phase")return "Starting phase for B when phase retriggers. Small phase changes can alter how the two layers reinforce each other.";
    if(id=="wavetableScan")return "Position through oscillator A wavetable frames. A single-frame table stays unchanged; use a multi-frame table for evolving tone.";
    if(id=="osc2WTPos")return "Position through oscillator B wavetable frames when independent wavetable position is enabled.";
    if(id=="filterVelocity")return "Extra filter opening from note velocity. Gives acid accents and expressive plucks; Amount and base Cutoff still shape the result.";
    if(id=="ampVelocity")return "How strongly note velocity changes loudness. Lower it for even organ-style notes; raise it for expressive piano and plucks.";
    if(id=="pitchEnvVelocity")return "How strongly velocity changes pitch-envelope depth. Use a small Pitch Amount for accented attacks without obvious pitch sweeps.";
    if(id=="gateLow")return "Lower frequency split. With Bass only, process below this crossover; Full range ignores the split.";
    if(id=="gateHigh")return "Upper frequency split. Sets the upper edge of Mid band and the start of High band; Full range ignores it.";
    if(id=="compXLow")return "Low-to-mid compressor crossover. In Multiband mode, choose where bass dynamics become midrange dynamics.";
    if(id=="compXHigh")return "Mid-to-high compressor crossover. In Multiband mode, separates presence and air from the main body.";
    if(id=="chorusDepth")return "Pitch movement inside the classic chorus. Start low for width without seasickness; use Dimension mode for a steadier alternative.";
    if(id=="chorusDelay")return "Base chorus delay in milliseconds. Short times sound closer and comb-like; longer times give a more separated layer.";
    if(id=="flangerDepth")return "Depth of the flanger sweep. Begin low and raise Dry/Wet gradually; Feedback controls the resonant intensity.";
    if(id=="phaserDepth")return "Width of the phaser sweep around its centre frequency. Low values give subtle motion without changing the whole tone.";
    if(id=="distDrive")return "Amount of nonlinear drive. HOT RANGE adds stronger saturation; trim OUTPUT GAIN after setting character.";
    if(id=="distMix")return "Blend distortion with the clean signal. Lower values retain the transient and bass body while adding upper harmonics.";
    if(id=="distInput")return "Gain before the distortion stage. Raise it for quieter filtered acid sounds, then use OUTPUT GAIN to balance the finished level.";
    if(id=="distFrequency")return "Frequency of the distortion filter when its position is Pre or Post. FOLLOW CUTOFF links this frequency to the main filter.";
    if(id=="distQ")return "Focus of the distortion filter. High values emphasise a narrow band and can sound much louder near resonance.";
    if(id=="dimensionWidth")return "Stereo width of the Dimension chorus. Compare in mono and keep a bass foundation centred.";
    if(id=="dimensionTone")return "Brightness of the Dimension return. Turn down for a softer blend behind the dry attack.";
    if(id=="echoTimeL")return "Left delay time when tempo sync is off. In sync mode the note division determines timing; use Offset for variations.";
    if(id=="echoTimeR")return "Right delay time when unlinked and tempo sync is off. Link uses the left timing; synced timing follows its note division.";
    if(id=="levelMatch")return "Compensates filter-related loudness changes while opening a pluck into a lead. Leaves the master output control available for final level setting.";

    if(id=="res")return "Emphasise the filter cutoff. High settings add a resonant peak; reduce oscillator gain if it gets too loud.";
    if(id=="drive")return "Saturation after the voices and filter. Start low for warmth, raise for stronger harmonics; compare at the same master level. Shift-drag for fine adjustment.";
    if(id=="filterInputDrive")return "Drive into the filter before resonance. Start low for body, raise for more bite. Acid Resonant uses drive inside its feedback circuit. Shift-drag for fine adjustment.";
    if(id=="analogueCharacter")return "Blend analogue colour into the sound. Use the Analogue engine mode to hear its full effect.";
    if(id=="glideTime")return "Time to glide between notes in Mono or Legato mode. Zero is instant. Works with oscillators and samples.";
    if(id=="oscMelt")return "Blend oscillator interaction and colour. Enable both oscillators, then compare low and high amounts.";
    if(id=="soundLife")return "Independent voice pitch wander and filter variation. Adds movement without amplitude fading.";
    if(id=="subLevel")return "Clean low-frequency weight. Enable SUB and choose its waveform; keep low bass centred for a stable mix.";
    if(id=="subPan")return "Position the sub in stereo. Centre keeps low bass equally present in both channels.";
    if(id=="noiseLevel")return "Blend noise into the note. White is bright; Dark is softer. Retrigger repeats the same noise burst.";
    if(id=="sampleStart")return "Start playback further into the sample to skip silence or soften the original transient.";
    if(id=="sampleEnd")return "Set the end of sample playback. With Loop on, this is the loop's turnaround point.";
    if(id=="sampleRoot")return "Original MIDI pitch of the recording. Set this correctly before tuning or transposing the sample.";
    if(id=="sampleLoopFade")return "Crossfade the loop join to reduce clicks. Enable Loop; longer fades soften the repeating seam.";
    if(id=="sampleSmear")return "Diffuse the sample into a smoother texture. Start low to retain attack and bass definition.";
    if(id=="sampleDarken")return "Soften the sample's high frequencies for a warmer blend with the oscillators.";
    if(id=="sampleCloudMix")return "Blend granular texture with ordinary playback. Zero preserves the original sample.";
    if(id=="grainPosition")return "Choose the region used by the grains. Freeze holds that region while the note continues.";
    if(id=="grainSize")return "Duration of each grain in milliseconds. Small grains add texture; long grains create smoother clouds.";
    if(id=="grainDensity")return "Grains per second. More overlapping grains make a smoother, denser layer.";
    if(id=="grainSpray")return "Scatter grain start positions around the selected region. Low values give a steadier choir or pad.";
    if(id=="grainSpread")return "Spread grains across stereo. Keep this modest when the sample provides the main bass weight.";
    if(id=="oscTransition")return "Amount of the per-note A/B handover. Enable both oscillators; 100% makes the complete journey.";
    if(id=="oscTransitionTime")return "Time for each note to move between oscillators. Short times emphasise the attack layer.";
    if(id=="oscTransitionCurve")return "Bend the A/B handover to favour the beginning or end of the transition.";
    if(id=="ampHold")return "Keep the amp at its peak after Attack, before Decay begins. Useful for a punchier opening.";
    if(id=="ampDecay")return "Time from the attack peak to Sustain. Low Sustain and short Decay give a pluck.";
    if(id=="ampSustain")return "Level held while the note stays pressed. Raise this to turn a pluck into a sustained lead.";
    if(id=="filterHold")return "Keep the filter envelope at its peak before Decay. Adds an open, punchy front to the note.";
    if(id=="filterSustain")return "Filter-envelope level held until note-off. Cutoff and Amount determine the resulting brightness.";
    if(id=="filterEnvAmount")return "Signed filter-envelope depth in octaves. Positive opens the filter; negative closes it.";
    if(id.endsWith("Detune"))return "Pitch spread between unison voices. Needs more than one voice; Blend sets centre versus outer voices.";
    if(id.endsWith("Blend"))return "Balance the centre voice against detuned outer voices. 75% gives equal voice levels; needs more than two voices.";
    if(id.endsWith("Gain"))return "Layer output gain in dB. Use this to balance layers before the effects and master output.";
    return {};
}
}

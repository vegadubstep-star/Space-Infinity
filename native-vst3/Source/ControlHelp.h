#pragma once
#include <JuceHeader.h>

// Musical explanations shared by compact controls and their expanded editors.
// These describe real parameter behaviour; no extra controls or DSP are added.
namespace controlhelp {
inline juce::String forParameter(const juce::String& id){
    if(id=="res")return "Emphasise the filter cutoff. High settings add a resonant peak; reduce oscillator gain if it gets too loud.";
    if(id=="drive")return "Add saturation to the filtered sound for extra harmonics. Compare at the same output level.";
    if(id=="filterInputDrive")return "Add saturation before the filter. Raise this for stronger acid sweeps; compare at the same output level.";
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

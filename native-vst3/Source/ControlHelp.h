#pragma once
#include <JuceHeader.h>

// Musical explanations shared by compact controls and their expanded editors.
// These describe real parameter behaviour; no extra controls or DSP are added.
namespace controlhelp {
inline juce::String forParameter(const juce::String& id){
    if(id=="gain")return "Sets the synth's final volume. Keep the meters below the red.";
    if(id=="compThreshold")return "Sets when compression starts. Lower it to squeeze more of the sound.";
    if(id=="compRatio")return "How firmly loud peaks are squeezed. Turn up for stronger compression.";
    if(id=="compAttack")return "How quickly compression catches a peak. Slower lets more of the attack through.";
    if(id=="compRelease")return "How quickly compression lets go. Short feels lively; long is smoother.";
    if(id=="echoMix")return "How much echo blends with the original sound.";
    if(id=="delayFeedback")return "How long the echoes keep repeating. High settings can build up.";
    if(id=="reverb")return "Adds room and space around the sound. Turn up for a more distant feel.";
    if(id=="reverbSize")return "Changes how big the space feels. Large settings suit lush pads.";
    if(id=="chorus")return "Blends in chorus for a wider, fuller sound.";
    if(id=="mix")return "Balances oscillator A and oscillator B. Left favours A; right favours B.";
    if(id=="osc1Width"||id=="osc2Width")return "Spreads the unison voices across the speakers. Use several voices to hear it.";
    if(id=="osc1Unison"||id=="osc2Unison")return "Adds voices for a thicker sound. More voices use more CPU.";
    if(id=="cutoff")return "Sets the filter brightness. Lower it for a darker sound.";
    if(id=="attack")return "How quickly a note fades in. Keep it short for punch; raise it for soft pads.";
    if(id=="release")return "How long a note fades after you let go. Long fades use more CPU when notes overlap.";
    if(id=="filterAttack")return "How quickly the filter sweep starts. Short is punchy; long opens gently.";
    if(id=="filterDecay")return "How quickly the filter settles after the attack. Short gives a tight pluck.";
    if(id=="filterRelease")return "How quickly the filter settles when you let go. The note must still be sounding to hear it.";
    if(id=="labWarmth")return "Adds warmth and grit. Turn on Analogue Lab first.";
    if(id=="labMovement")return "Adds slow, gentle movement. Turn on Analogue Lab first.";
    if(id=="labVariation")return "Makes each voice slightly different. Turn on Analogue Lab first.";
    if(id=="osc1WarpAmount")return "Changes oscillator A's tone. Choose a warp type first, then start with a small amount.";
    if(id=="osc2WarpAmount")return "Changes oscillator B's tone. Choose a warp type first, then start with a small amount.";
    if(id=="osc1Range")return "Sets how far A's voices can spread in pitch. Use Detune to control the spread.";
    if(id=="osc2Range")return "Sets how far B's voices can spread in pitch. Use Detune to control the spread.";
    if(id=="osc1Rand")return "Makes A start differently on each note. Lower it for a more repeatable attack.";
    if(id=="osc2Rand")return "Makes B start differently on each note. Lower it for a more repeatable attack.";
    if(id=="osc1Phase")return "Changes where A's wave starts when retriggered. This changes the attack, not the note.";
    if(id=="osc2Phase")return "Changes where B's wave starts when retriggered. This changes the attack, not the note.";
    if(id=="wavetableScan")return "Moves through A's wavetable sounds. A table with only one frame will not change.";
    if(id=="osc2WTPos")return "Moves through B's wavetable sounds. Turn on independent position first.";
    if(id=="filterVelocity")return "Makes softer notes darker. Turn it up for more expression; play notes at different strengths.";
    if(id=="ampVelocity")return "Makes softer notes quieter. Turn it down for even volume between notes.";
    if(id=="pitchEnvVelocity")return "Makes harder notes bend more. Set a pitch sweep first.";
    if(id=="gateLow")return "Chooses where the bass band ends. Choose a band to use the split.";
    if(id=="gateHigh")return "Chooses where the high band starts. Choose a band to use the split.";
    if(id=="compXLow")return "Chooses where the bass band ends in the multiband compressor.";
    if(id=="compXHigh")return "Chooses where the high band starts in the multiband compressor.";
    if(id=="chorusDepth")return "Adds more chorus movement. Keep it low for gentle width.";
    if(id=="chorusDelay")return "Changes the spacing of the chorus copies. Short is tighter; long is more separated.";
    if(id=="flangerDepth")return "Makes the flanger sweep wider. Start low for a gentle effect.";
    if(id=="phaserDepth")return "Makes the phaser sweep wider. Start low for gentle movement.";
    if(id=="distDrive")return "Adds distortion. Turn up for more grit, then balance Output Gain.";
    if(id=="distMix")return "Blends clean and distorted sound. Lower it to keep more of the original attack.";
    if(id=="distInput")return "Boosts the sound going into distortion. More gives a stronger effect.";
    if(id=="distFrequency")return "Sets the distortion filter brightness. Follow Cutoff links it to the main filter.";
    if(id=="distQ")return "Makes the distortion filter peak sharper. High settings can get loud.";
    if(id=="dimensionWidth")return "Spreads the Dimension chorus across the speakers. Lower it for a tighter sound.";
    if(id=="dimensionTone")return "Sets the Dimension chorus brightness. Lower it for a softer blend.";
    if(id=="echoTimeL")return "Sets the left echo timing. Turn Sync off to choose a time freely.";
    if(id=="echoTimeR")return "Sets the right echo timing. Turn Link and Sync off to choose a time freely.";
    if(id=="levelMatch")return "Helps keep the volume steadier as you open the filter.";

    if(id=="res")return "Adds a peak around the filter cutoff. Turn up for a sharper, more squelchy sound.";
    if(id=="drive")return "Adds warmth and grit after the filter. Turn down if the sound gets too rough.";
    if(id=="filterInputDrive")return "Pushes the filter harder for more body and bite.";
    if(id=="analogueCharacter")return "Adds analogue colour. Choose the Analogue engine for the full effect.";
    if(id=="glideTime")return "How long notes take to slide into each other. Choose Mono or Legato first.";
    if(id=="oscMelt")return "Blends the two oscillators together with extra colour. Turn both oscillators on first.";
    if(id=="soundLife")return "Adds gentle pitch and filter movement so held notes feel less static.";
    if(id=="subLevel")return "Adds low-end weight. Turn SUB on first.";
    if(id=="subPan")return "Moves the sub left or right. Centre is best for a solid bass foundation.";
    if(id=="noisePitch")return "Tunes clicks and knocks up or down. Choose an attack sound first.";
    if(id=="noiseLevel")return "Adds a breathy or gritty layer. Choose the noise type above.";
    if(id=="sampleStart")return "Moves the start of the sample. Use it to skip silence or find a stronger sound.";
    if(id=="sampleEnd")return "Chooses where the sample ends. Shorten it to remove an unwanted tail.";
    if(id=="sampleRoot")return "Sets the recording's original note so it plays at the right pitch.";
    if(id=="sampleLoopFade")return "Smooths the join when a sample loops. Turn Loop on first.";
    if(id=="sampleSmear")return "Smooths the sample into a softer texture. Low settings keep more attack.";
    if(id=="sampleDarken")return "Softens the sample's top end for a warmer sound.";
    if(id=="sampleCloudMix")return "Blends in the granular texture. Zero keeps ordinary sample playback.";
    if(id=="grainPosition")return "Chooses which part of the sample the grains use. Freeze holds that part.";
    if(id=="grainSize")return "Changes how long each grain lasts. Longer grains make smoother clouds.";
    if(id=="grainDensity")return "Adds more grains for a fuller, smoother texture. More can use extra CPU.";
    if(id=="grainSpray")return "Scatters the grains through the sample. Lower it for a steadier sound.";
    if(id=="grainSpread")return "Spreads grains across the speakers. Lower it for a tighter sound.";
    if(id=="oscTransition")return "Moves each note between A and B. Turn both oscillators on first.";
    if(id=="oscTransitionTime")return "How long each note takes to move from one oscillator to the other.";
    if(id=="oscTransitionCurve")return "Changes how the note moves between A and B: earlier or later.";
    if(id=="ampHold")return "Keeps the note at full volume after Attack, before it starts to fade.";
    if(id=="ampDecay")return "How quickly the note falls to Sustain. Short decay and low sustain make a pluck.";
    if(id=="ampSustain")return "The volume while you hold a note. Raise it for a sustained lead.";
    if(id=="filterHold")return "Keeps the filter sweep at its peak for longer.";
    if(id=="filterSustain")return "The filter sweep level while you hold a note. Amount sets how much this changes the tone.";
    if(id=="filterEnvAmount")return "How strongly the envelope moves the filter. Positive opens it; negative closes it.";
    if(id.endsWith("Detune"))return "Spreads unison voices in pitch for a fuller sound. Choose at least two voices first.";
    if(id.endsWith("Blend"))return "Balances the centre voice and wider voices. Choose at least three voices first.";
    if(id.endsWith("Gain"))return "Sets this layer's volume before the effects.";
    return {};
}
}

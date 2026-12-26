/* Extracted verbatim from gin_oscillators.h. Copyright (c) 2018 - 2026 Roland Rabien. BSD-3-Clause; see LICENSE. */
struct VoicedOscillatorParams
{
    int voices = 1;         ///< Number of voices (1-N for unison)
    float pan = 0.0f;       ///< Stereo pan position (-1.0 = left, 0.0 = center, 1.0 = right)
    float spread = 0.0f;    ///< Stereo spread amount (0.0 = mono, 1.0 = full stereo)
    float detune = 0.0f;    ///< Detune amount between voices (in semitones or cents)
    float gain = 1.0f;      ///< Overall gain/volume (0.0 to 1.0+)
};

//==============================================================================
/**
    Stereo oscillator with multiple voices for unison/detuning effects.

    VoicedStereoOscillator is a template class that wraps any oscillator type (O)
    and adds multi-voice capabilities with stereo spread, detuning, and panning.
    This creates rich, thick unison sounds commonly used in synthesizers.

    Key Features:
    - Multiple voices (1 to N) for unison effects
    - Per-voice detuning with adjustable spread
    - Stereo panning and spread controls
    - Automatic gain compensation for multiple voices
    - Works with any oscillator type (template-based)

    The voices are evenly distributed across:
    - Pitch range: controlled by detune parameter
    - Stereo field: controlled by spread parameter
    - Base position: controlled by pan parameter

    Template Parameters:
    - O: Oscillator type (e.g., StereoOscillator, WTOscillator)
    - P: Parameter struct type that extends VoicedOscillatorParams

    Usage:
    @code
    // Typically used via derived classes like BLLTVoicedStereoOscillator
    // or WTVoicedStereoOscillator, but can be used directly:

    VoicedStereoOscillator<StereoOscillator, VoicedStereoOscillatorParams> osc;
    osc.setSampleRate(44100.0);
    osc.noteOn(); // Initialize all voices

    VoicedStereoOscillatorParams params;
    params.voices = 4;      // 4 voices for thick sound
    params.detune = 0.15f;  // Detune range in semitones
    params.spread = 0.7f;   // Stereo spread amount
    params.pan = 0.0f;      // Center pan
    params.gain = 1.0f;

    osc.process(60.0f, params, audioBuffer);
    @endcode

    @see VoicedOscillatorParams, BLLTVoicedStereoOscillator, WTVoicedStereoOscillator
*/
template<typename O, typename P>
class VoicedStereoOscillator
{
public:
    VoicedStereoOscillator() = default;

    void setSampleRate (double sr)
    {
        for (auto o : oscillators)
            o->setSampleRate (sr);
    }

    void noteOn (float phase = -1)
    {
        for (auto o : oscillators)
            o->noteOn (phase);
    }

    void noteOn (float phases[])
    {
        for (auto idx = 0; auto o : oscillators)
            o->noteOn (phases[idx++]);
    }

    void process (float note, const P& params, juce::AudioSampleBuffer& buffer)
    {
        buffer.clear();
        processAdding (note, params, buffer);
    }

    void processAdding (float note, const P& params, juce::AudioSampleBuffer& buffer)
    {
        typename O::Params p;
        params.init (p);

        if (params.voices == 1)
        {
            p.leftGain  = params.gain * (1.0f - params.pan);
            p.rightGain = params.gain * (1.0f + params.pan);

            oscillators[0]->processAdding (note, p, buffer);
        }
        else
        {
            float baseNote  = note - params.detune / 2;
            float noteDelta = params.detune / (params.voices - 1);

            float basePan = params.pan - params.spread;
            float panDelta = (params.spread * 2) / (params.voices - 1);

            for (int i = 0; i < params.voices; i++)
            {
                float pan = juce::jlimit (-1.0f, 1.0f, basePan + panDelta * i);

                p.leftGain  = params.gain * (1.0f - pan) / float (std::sqrt (params.voices));
                p.rightGain = params.gain * (1.0f + pan) / float (std::sqrt (params.voices));

                oscillators[i]->processAdding (baseNote + noteDelta * i, p, buffer);
            }
        }
    }

protected:
    juce::OwnedArray<O> oscillators;
};


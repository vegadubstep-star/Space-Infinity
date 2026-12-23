#pragma once
namespace infinity::tile22 {
// Immutable per-internal-frame continuation used after oscillator A/B.
// The original renderer initially writes/consumes it within one frame.
// Capturing envelopes here is mandatory before temporal note scheduling:
// v.env/subEnvelope/musicalTail may already represent a later frame.
struct NoteContinuation {
    float raw,rawSide,rawSub,bypass,bypassSide,foundation;
    float voiceGain1,voiceGain2,voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole;
    double voiceG;
    float envelope,subEnvelope;
    bool musicalTailActive;
};
}

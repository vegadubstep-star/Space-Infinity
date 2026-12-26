#pragma once
namespace infinity {
// Existing linear de-click ramp. Move only the new synth signal upstream of
// the circuit in the native HQ experiment. Old output tail is already voiced;
// never run it through the freshly reset note circuit or fade the new twice.
struct VoiceOnsetFade {
    static float gain(int remaining,int length) noexcept {
        return 1.f-float(remaining)/float(length);
    }
    static void beforeCircuit(float& left,float& right,int remaining,int length,bool upstream) noexcept {
        if(upstream&&remaining>0){
            const float t=gain(remaining,length);
            left*=t;right*=t;
        }
    }
    static void finish(float& left,float& right,float tailL,float tailR,int& remaining,int length,bool upstream) noexcept {
        if(remaining>0){
            const float t=gain(remaining,length);
            const float newGain=upstream?1.f:t;
            left=left*newGain+tailL*(1-t);
            right=right*newGain+tailR*(1-t);
            --remaining;
        }
    }
};
}


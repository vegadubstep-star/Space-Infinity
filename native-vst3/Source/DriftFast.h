#pragma once
#include "AnalogueCircuit.h"
#include "SignatureVoicing.h"
namespace infinity {
struct DriftControls {
    float extensionA,extensionB,soundLife,character;
    float wander,thermal,voiceSpread,wanderScale,thermalScale,pitchScale;
    bool upgraded;
    bool signatureOnly()const noexcept {
        return extensionA==0&&extensionB==0&&soundLife==0&&character==0&&wander==0&&thermal==0&&voiceSpread==0;
    }
    std::array<double,2> ratios(const std::array<float,2>& drift,const std::array<float,2>& board,
                const VoiceCalibration& c,float signature,bool neutral) const noexcept {
        // In neutral base-drift mode every term of the original fine-pitch
        // exponent is exactly ±0. Real signature wander and all RNG/state
        // progression remain. Other independent drift sources keep old formula.
        if(neutral)return signature>0?std::array<double,2>{signatureDrift(signature,drift[0],c.tuneA),signatureDrift(signature,drift[1],c.tuneB)}:std::array<double,2>{1.,1.};
        const double a=finePitchRatio(double(drift[0])*extensionA/1200.0+soundLife*(3.5*drift[0]+2*c.tuneA)/1200.0+double(character)*(double(drift[0])*2.5+(upgraded?c.tuneA*2:0))/1200+(double(drift[0])*wander*wanderScale+board[0]*thermal*thermalScale+c.tuneA*voiceSpread*pitchScale)/1200)*(signature>0?signatureDrift(signature,drift[0],c.tuneA):1.);
        const double b=finePitchRatio(double(drift[1])*extensionB/1200.0+soundLife*(3.5*drift[1]+2*c.tuneB)/1200.0+double(character)*(double(drift[1])*2.5+(upgraded?c.tuneB*2:0))/1200+(double(drift[1])*wander*wanderScale+(board[0]*.8+board[1]*.2)*thermal*thermalScale+c.tuneB*voiceSpread*pitchScale)/1200)*(signature>0?signatureDrift(signature,drift[1],c.tuneB):1.);
        return {a,b};
    }
};
}

#pragma once
#include <algorithm>
#include <cmath>
namespace infinity {
// Compare filter transfer, not output loudness: note velocity, envelope and FX
// tails must not teach the follower to turn subsequent notes down.
class FilterLevelMatch {
    double input=0,output=0,reference=0,gain=1,energyStep=0,gainStep=0;
    int learned=0,learnSamples=1;bool enabled=false;
public:
    void prepare(double sr){energyStep=1-std::exp(-1/(sr*.04));gainStep=1-std::exp(-1/(sr*.04));learnSamples=int(sr*.25);reset();}
    void reset(){input=output=reference=0;gain=1;learned=0;enabled=false;}
    float process(bool on,double before,double after){
        if(on&&!enabled){input=output=reference=0;learned=0;gain=1;}enabled=on;
        input+=energyStep*(before-input);output+=energyStep*(after-output);
        double desired=1;
        if(on&&input>1e-10&&output>1e-12){
            const double transfer=std::sqrt(output/input);
            if(learned<learnSamples){reference+= (transfer-reference)/double(++learned);}
            else desired=std::clamp(reference/transfer,.25,1.0);
        }
        gain+=gainStep*(desired-gain);return float(gain);
    }
};
}
namespace infinity {
// Optional, temporary FX comparison trim. Learn once from active input; freeze
// afterwards so changing note length or a reverb tail cannot cause gain pumping.
class EffectLevelMatch {
    double before=0,after=0,gain=1,target=1,step=0;int learned=0,required=1;bool wasOn=false;
public:
    void prepare(double sr){step=1-std::exp(-1/(sr*.04));required=int(sr*.5);before=after=0;gain=target=1;learned=0;wasOn=false;}
    void learn(bool on,double input,double output,int samples){
        if(on&&!wasOn){before=after=0;learned=0;}wasOn=on;
        if(on&&learned<required&&input>1e-9){before+=input*samples;after+=output*samples;learned+=samples;}
        target=on&&after>1e-12?std::clamp(std::sqrt(before/after),.25,2.0):1;
    }
    bool isUnity()const{return target==1&&float(gain)==1;}
    float next(){gain+=step*(target-gain);return float(gain);}
};
}

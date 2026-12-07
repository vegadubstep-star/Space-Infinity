#pragma once
#include <algorithm>
#include <cmath>

namespace infinity {
// A unity-bypass soft drive with a logarithmic input range. Full-scale peaks
// remain bounded; additional harmonics do not require an abrupt gain jump.
struct MusicalDrive {
    float amount=0,gain=1,normalisation=1,wet=0,rangeDb=20;
    void configure(float value,float maximumDb=20) noexcept {
        value=std::isfinite(value)?std::clamp(value,0.f,1.f):0;
        maximumDb=std::isfinite(maximumDb)?std::clamp(maximumDb,0.f,36.f):20;
        if(value==amount&&maximumDb==rangeDb)return;amount=value;rangeDb=maximumDb;
        if(value==0){gain=normalisation=1;wet=0;return;}
        gain=std::exp2(maximumDb/6.020599913f*value);
        normalisation=1/std::tanh(gain);wet=std::sqrt(value);
    }
    float process(float input)const noexcept {
        if(amount==0)return input;
        return input+wet*(std::tanh(input*gain)*normalisation-input);
    }
};

// Exact argument memoisation: moving controls still calculate every distinct
// coefficient. Held notes reuse precisely the same libm results, with no rate
// reduction, quantisation or reduced oversampling.
struct VoiceFilterCoefficients {
    float previousFrequency=-1,onePole=0;
    double previousRate=0,g=0,acidG=0;
    int previousMode=-1;bool previousStereo=false;
    bool update(float frequency,double sampleRate,int mode,bool stereo) noexcept {
        if(frequency==previousFrequency&&sampleRate==previousRate&&mode==previousMode&&stereo==previousStereo)return false;
        previousFrequency=frequency;previousRate=sampleRate;previousMode=mode;previousStereo=stereo;
        constexpr double pi=3.14159265358979323846;
        g=mode>=1&&mode<=5?std::tan(pi*frequency/sampleRate):0;
        onePole=mode<5&&(!stereo||mode==0)?1.f-std::exp(float(-2*pi*frequency/sampleRate)):0;
        acidG=mode==6?std::tan(pi*frequency/(sampleRate*1.15)):0;
        return true;
    }
};
}

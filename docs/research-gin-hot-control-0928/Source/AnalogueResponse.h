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

// Held coefficients are memoised exactly. Signature voices additionally use a
// fixed exact anchor for very small continuous changes. No cutoff quantisation,
// control-rate stepping or accumulated approximation drift.
struct VoiceFilterCoefficients {
    float previousFrequency=-1,onePole=0;
    double previousRate=0,g=0,acidG=0;
    int previousMode=-1;bool previousStereo=false,previousContinuous=false;
    double anchorFrequency=0,anchorG=0,anchorAcidG=0,anchorOnePole=0,anglePerHz=0;
    static double tanSmall(double x) noexcept {
        const double x2=x*x;return x*(1+x2*(1./3.+x2*(2./15.)));
    }
    static double expm1Small(double x) noexcept {
        return x*(1+x*(.5+x*(1./6.+x/24.)));
    }
    static double tanAdd(double a,double d) noexcept {
        const double t=tanSmall(d);return (a+t)/(1-a*t);
    }
    bool update(float frequency,double sampleRate,int mode,bool stereo,bool continuous=false) noexcept {
        const bool sameContext=sampleRate==previousRate&&mode==previousMode&&stereo==previousStereo&&continuous==previousContinuous;
        if(frequency==previousFrequency&&sameContext)return false;
        previousFrequency=frequency;previousRate=sampleRate;previousMode=mode;previousStereo=stereo;previousContinuous=continuous;
        constexpr double pi=3.14159265358979323846;
        const bool svf=mode>=1&&mode<=5, pole=mode<5&&(!stereo||mode==0),acid=mode==6;
        if(!continuous){
            // Preserve the original coefficients and floating-point order for
            // existing projects and Digital mode.
            g=svf?std::tan(pi*frequency/sampleRate):0;
            onePole=pole?1.f-std::exp(float(-2*pi*frequency/sampleRate)):0;
            acidG=acid?std::tan(pi*frequency/(sampleRate*1.15)):0;
            return true;
        }
        if(!sameContext)anglePerHz=pi/sampleRate;
        const double delta=(double(frequency)-anchorFrequency)*anglePerHz;
        if(!sameContext||std::abs(delta)>.002){
            const double angle=pi*double(frequency)/sampleRate;
            anchorFrequency=frequency;
            anchorG=g=svf?std::tan(angle):0;
            anchorOnePole=pole?-std::expm1(-2*angle):0;onePole=float(anchorOnePole);
            anchorAcidG=acidG=acid?std::tan(angle/1.15):0;
        }else{
            g=svf?tanAdd(anchorG,delta):0;
            onePole=pole?float(anchorOnePole-(1-anchorOnePole)*expm1Small(-2*delta)):0;
            acidG=acid?tanAdd(anchorAcidG,delta/1.15):0;
        }
        return true;
    }
};
}


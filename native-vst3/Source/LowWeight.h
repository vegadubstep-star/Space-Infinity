#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace infinity {
class LowWeight {
public:
    void prepare(double sampleRate,float amount){
        rate=sampleRate;
        const auto shelf=juce::dsp::IIR::ArrayCoefficients<double>::makeLowShelf(
            rate,130.0,0.7071067812,juce::Decibels::decibelsToGain(5.5));
        const double a0=shelf[3];
        coefficients={shelf[0]/a0,shelf[1]/a0,shelf[2]/a0,shelf[4]/a0,shelf[5]/a0};
        dcStep=1-std::exp(-juce::MathConstants<double>::twoPi*18.0/rate);
        for(size_t i=0;i<sine.size();++i)
            sine[i]=float(std::sin(juce::MathConstants<double>::twoPi*double(i)/double(tableSize)));
        z1=z2=dc=0;
        amountRamp.reset(rate,.025);
        amountRamp.setCurrentAndTargetValue(amount);
    }

    void setTarget(float amount,bool originalSample){
        if(originalSample)amountRamp.setCurrentAndTargetValue(0);
        else amountRamp.setTargetValue(amount);
        if(!amountRamp.isSmoothing()&&amountRamp.getCurrentValue()==0)
            z1=z2=dc=0;
    }
    float nextAmount(){return amountRamp.getNextValue();}

    float addFoundation(double pitch,double& phase,float oscillatorLevel,float existingOctaveSub,float amount) const {
        const double hz=pitch*.5;
        const double increment=hz/rate;
        if(increment<=0||increment>=.5)return 0.f;
        phase+=increment;
        if(phase>=1)phase-=1;
        return foundationAtPhase(pitch,phase,oscillatorLevel,existingOctaveSub,amount);
    }

    float foundationAtPhase(double pitch,double phase,float oscillatorLevel,float existingOctaveSub,float amount) const {
        const double hz=pitch*.5;
        if(hz<=0||hz/rate>=.5)return 0;
        const float band=juce::jlimit(0.f,1.f,float((hz-17.0)/15.0))
                        *juce::jlimit(0.f,1.f,float((175.0-hz)/60.0));
        const double x=phase*tableSize;
        const auto index=static_cast<size_t>(x);
        const float sample=sine[index]+float(x-index)*(sine[index+1]-sine[index]);
        const float available=1.f-juce::jlimit(0.f,1.f,existingOctaveSub*2.f);
        return .27f*amount*band*available*oscillatorLevel*sample;
    }

    float processCentre(float input,float amount){
        const auto [b0,b1,b2,a1,a2]=coefficients;
        const double shelf=b0*input+z1;
        z1=b1*input-a1*shelf+z2;
        z2=b2*input-a2*shelf;
        const double difference=shelf-input;
        // Remove infrasonic energy from the added signal without filtering the dry signal.
        dc+=dcStep*(difference-dc);
        return input+float(amount*(difference-dc));
    }

private:
    static constexpr size_t tableSize=512;
    std::array<float,tableSize+1> sine{};
    std::array<double,5> coefficients{};
    double rate=48000,dcStep=0,z1=0,z2=0,dc=0;
    juce::SmoothedValue<float> amountRamp;
};
}

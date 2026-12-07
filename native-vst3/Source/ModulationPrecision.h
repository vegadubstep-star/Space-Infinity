#pragma once
#include <JuceHeader.h>
namespace modulationui {
inline bool frequency(const juce::String& name){return name.containsIgnoreCase("cutoff")||name.containsIgnoreCase("freq")||name.endsWithIgnoreCase(" Hz")||name.endsWithIgnoreCase("fHz");}
// Full signed travel. Cutoff needs finer physical motion because a normalised
// amount spans thousands of Hz. Host values and saved amounts remain unchanged.
inline int pixels(const juce::String& name){return frequency(name)?3200:1000;}
inline float lowAmountScale(const juce::String& name,float amount){return frequency(name)?juce::jlimit(.08f,1.f,std::abs(amount)*5):1.f;}
inline float delta(float verticalPixels,const juce::String& name,bool fine,float amount=1){return verticalPixels*2.f*lowAmountScale(name,amount)/(float(pixels(name))*(fine?10.f:1.f));}
inline float startingDepth(juce::RangedAudioParameter& parameter){
 if(!frequency(parameter.getName(160)))return .25f;
 const auto range=parameter.getNormalisableRange();const float base=parameter.convertFrom0to1(parameter.getValue());
 const float destination=juce::jlimit(range.start,range.end,base<=range.end/1.5f?base*1.5f:base/1.5f);
 return juce::jlimit(-.05f,.05f,parameter.convertTo0to1(destination)-parameter.getValue());
}
}

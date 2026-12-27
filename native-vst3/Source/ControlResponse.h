#pragma once
#include <JuceHeader.h>
#include <cmath>
#include "ControlText.h"

// UI travel only. Host ranges, preset values and modulation normalisation are unchanged.
namespace controlresponse {
enum class Curve { linear, frequency, time, gentle, detune, amplitude, bipolar, feedback, ratio, stepped };
struct Profile {
    Curve curve=Curve::linear;
    int pixels=240;
    double timePower=4, detunePower=2.2;
    bool milliseconds=false, pan=false;
    juce::String name()const {
        switch(curve){case Curve::frequency:return "logarithmic frequency";case Curve::time:return timePower==5?"quintic glide time":"fine envelope time";
        case Curve::gentle:return "quadratic intensity";case Curve::detune:return "fine low-range detune";
        case Curve::amplitude:return "squared amplitude / dB readout";case Curve::bipolar:return "centred signed linear";
        case Curve::feedback:return "feedback limit precision";case Curve::ratio:return "logarithmic ratio / Q";case Curve::stepped:return "discrete steps";default:return "linear";}
    }
};
// Deliberate front-panel travel for existing controls; never changes host ranges.
struct RefinementPolicy {const char* id;Curve curve;bool milliseconds;};
inline constexpr RefinementPolicy refinementPolicies[]{
    {"chorusDelay",Curve::time,true},
    {"delayTime",Curve::time,false},
    {"echoTimeL",Curve::time,false},
    {"echoTimeR",Curve::time,false},
    {"gateDelay",Curve::time,false},
    {"gateFade",Curve::time,false},
    {"scopeWindow",Curve::time,false},
    {"gateLow",Curve::frequency,false},
    {"gateHigh",Curve::frequency,false},
    {"compXLow",Curve::frequency,false},
    {"compXHigh",Curve::frequency,false},
    {"grainDensity",Curve::ratio,false},
    {"osc1WTSpread",Curve::gentle,false},
    {"osc2WTSpread",Curve::gentle,false},
    {"osc1Range",Curve::detune,false},
    {"osc2Range",Curve::detune,false},
    {"osc1Spread",Curve::detune,false},
    {"osc2Spread",Curve::detune,false},
    {"filter2Res",Curve::gentle,false},
    {"gateFilterRes",Curve::gentle,false},
    {"osc1WarpAmount",Curve::gentle,false},
    {"osc2WarpAmount",Curve::gentle,false},
    {"oscMelt",Curve::gentle,false},
    {"soundLife",Curve::gentle,false},
    {"labWarmth",Curve::gentle,false},
    {"labMovement",Curve::gentle,false},
    {"labVariation",Curve::gentle,false},
    {"analogueCharacter",Curve::gentle,false},
    {"sampleCloudMix",Curve::gentle,false},
    {"sampleSmear",Curve::gentle,false},
    {"sampleDarken",Curve::gentle,false},
    {"grainSpray",Curve::gentle,false},
    {"grainSpread",Curve::gentle,false},
    {"filterVelocity",Curve::gentle,false},
    {"pitchEnvVelocity",Curve::gentle,false},
    {"ampVelocity",Curve::gentle,false},
    {"chorusDepth",Curve::gentle,false},
    {"flangerDepth",Curve::gentle,false},
    {"phaserDepth",Curve::gentle,false},
    {"compAmount",Curve::gentle,false},
    {"dimensionWidth",Curve::gentle,false},
    {"dimensionTone",Curve::gentle,false},
    {"osc1WarpSpread",Curve::gentle,false},
    {"osc2WarpSpread",Curve::gentle,false},
};
inline bool milliseconds(const juce::String& id,const juce::String& label={}) {
    const juce::StringArray ids{"compAttack","compRelease","gateAttack","gateRelease","pumpAttack","pumpRelease","irPredelay","irAttack","flangerDelay","grainSize","sampleLoopFade"};
    return ids.contains(id)||label.containsIgnoreCase(" ms")||id.endsWith("Smooth")||(id.startsWith("S")&&id.endsWith("_attack"))||(id.startsWith("S")&&id.endsWith("_predelay"));
}
inline bool seconds(const juce::String& id,const juce::String& label={}) {
    const juce::StringArray ids{"attack","release","echoLengthL","echoLengthR","ampHold","ampDecay","filterAttack","filterHold","filterDecay","filterRelease","pitchEnvAttack","pitchEnvDecay","glideTime","oscTransitionTime","irDecay"};
    return ids.contains(id)||label.endsWithIgnoreCase(" secs")||label.endsWithIgnoreCase(" seconds")||label.endsWith(" s")
        ||(id.startsWith("lfo")&&(id.endsWith("Delay")||id.endsWith("Rise")));
}
inline Profile baseProfile(juce::String id,const juce::String& label,double lo,double hi,bool discrete=false) {
    if(id.startsWith("SS_"))id=id.substring(3);
    Profile p;
    if(discrete){p.curve=Curve::stepped;p.pixels=240;return p;}
    for(const auto& rule:refinementPolicies)if(id==rule.id){p.curve=rule.curve;p.pixels=350;p.milliseconds=rule.milliseconds;return p;}
    if(milliseconds(id,label)||seconds(id,label)){p.curve=Curve::time;p.pixels=350;p.milliseconds=milliseconds(id,label);p.timePower=id=="glideTime"?5:
        (id=="release"||id=="filterRelease")?3.5:
        (id=="ampDecay"||id=="filterDecay")?3.8:4;return p;}
    if(id=="gain"||id=="subLevel"||id=="noiseLevel"){p.curve=Curve::amplitude;return p;}
    if(id.endsWithIgnoreCase("pan")||label.containsIgnoreCase(" pan")){p.curve=Curve::bipolar;p.pan=true;p.pixels=280;return p;}
    if(id.endsWith("Detune")||id=="detune"||label.containsIgnoreCase("detune")){p.curve=Curve::detune;p.pixels=350;return p;}
    if(id=="res"||id=="filterInputDrive"||id=="drive"||id=="distDrive"||label.containsIgnoreCase("resonance")||label.endsWithIgnoreCase(" drive")||id.endsWith("_fRes")){p.curve=Curve::gentle;p.pixels=350;return p;}
    const bool frequency=id.endsWithIgnoreCase("cutoff")||id=="lforate"||id.endsWith("Speed")||id.endsWith("Freq")||id.endsWith("Frequency")||id.endsWith("Rate")||id=="concertPitch"||id.endsWith("_cut")||id.endsWith("_irHP")||id.endsWith("_irLP")||id.endsWith("_irBassEdge")||id.endsWith("_irTopEdge")||id.endsWith("_irWetHP")||id.endsWith("_irWetLP")||id.endsWith("Hz")||id.endsWith("_fHz")||id.endsWith("_rate")||id.endsWith("_fRate")||label.containsIgnoreCase(" hz")||label.containsIgnoreCase(" freq")||label.endsWithIgnoreCase(" cutoff")||(id.endsWith("Tone")&&hi>=1000);
    if(frequency&&lo>=0&&hi>lo){p.curve=Curve::frequency;p.pixels=350;return p;}
    if((label.containsIgnoreCase(" ratio")||label.endsWith(" Q")||id=="compRatio")&&lo>0&&hi>lo){p.curve=Curve::ratio;p.pixels=350;return p;}
    if(id.containsIgnoreCase("feedback")||label.containsIgnoreCase("feedback")){p.curve=Curve::feedback;p.pixels=350;return p;}
    if(lo<0&&hi>0&&std::abs(lo+hi)<.001){p.curve=Curve::bipolar;p.pixels=350;return p;}
    if(id.contains("Tune")||id.contains("Depth")||id.contains("depth")||id.contains("modDepth")||id.contains("Mix")||id.contains("mix"))p.pixels=300;
    return p;
}
// Slower physical travel where a small adjustment changes the sound most.
inline Profile profile(juce::String id,const juce::String& label,double lo,double hi,bool discrete=false){
    auto p=baseProfile(id,label,lo,hi,discrete);
    switch(p.curve){case Curve::frequency:case Curve::ratio:p.pixels=450;break;
        case Curve::time:p.pixels=520;break;
        case Curve::detune:p.pixels=580;break;
        case Curve::gentle:case Curve::feedback:p.pixels=420;break;
        case Curve::bipolar:p.pixels=360;break;
        case Curve::amplitude:p.pixels=360;break;
        default:break;}
    return p;
}
inline double precisionStepScale(const Profile& p){return 350.0/juce::jmax(350,p.pixels);}
inline double fromPosition(const Profile& p,double position,double lo,double hi) {
    if(!std::isfinite(position)||hi<=lo)return lo;
    const double t=juce::jlimit(0.0,1.0,position);
    if(t==0)return lo;if(t==1)return hi;
    if((p.curve==Curve::frequency||p.curve==Curve::ratio)&&lo>0)return lo*std::pow(hi/lo,t);
    if(p.curve==Curve::frequency&&lo==0){const double c=hi<100?.01:20;return c*(std::pow(1+hi/c,t)-1);}
    if(p.curve==Curve::feedback){if(lo<0&&hi>0){const double x=2*t-1,v=std::copysign(1-std::pow(1-std::abs(x),2),x);return v*(v<0?-lo:hi);}return lo+(hi-lo)*(1-(1-t)*(1-t));}
    if(p.curve==Curve::stepped)return std::round(lo+(hi-lo)*t);
    double x=t;
    if(p.curve==Curve::time)x=std::pow(t,p.timePower);
    else if(p.curve==Curve::gentle||p.curve==Curve::amplitude)x=t*t;
    else if(p.curve==Curve::detune)x=std::pow(t,p.detunePower);
    return lo+(hi-lo)*x;
}
inline double toPosition(const Profile& p,double value,double lo,double hi) {
    if(hi<=lo||!std::isfinite(value))return 0;
    const double v=juce::jlimit(lo,hi,value);
    if(v==lo)return 0;if(v==hi)return 1;
    if((p.curve==Curve::frequency||p.curve==Curve::ratio)&&lo>0)return std::log(v/lo)/std::log(hi/lo);
    if(p.curve==Curve::frequency&&lo==0){const double c=hi<100?.01:20;return std::log1p(v/c)/std::log1p(hi/c);}
    if(p.curve==Curve::feedback){if(lo<0&&hi>0){const double x=v/(v<0?-lo:hi);return .5+.5*std::copysign(1-std::sqrt(1-std::abs(x)),x);}return 1-std::sqrt(1-(v-lo)/(hi-lo));}
    double x=(v-lo)/(hi-lo);
    if(p.curve==Curve::time)x=std::pow(x,1/p.timePower);
    else if(p.curve==Curve::gentle||p.curve==Curve::amplitude)x=std::sqrt(x);
    else if(p.curve==Curve::detune)x=std::pow(x,1/p.detunePower);
    return x;
}
inline juce::String timeText(double seconds) {
    if(!std::isfinite(seconds)||seconds<0)seconds=0;
    if(seconds>0&&seconds<.0001)return juce::String(seconds*1.e6,1)+controltext::utf8(" \xc2\xb5s");
    if(seconds>=.9995&&seconds<1)return "1.000 s";
    if(seconds<1){const double ms=seconds*1000;return juce::String(ms,ms<10?2:ms<100?1:0)+" ms";}
    return juce::String(seconds,3)+" s";
}
inline double secondsFromText(const juce::String& text,double displayedSeconds) {
    return controltext::seconds(text,displayedSeconds).value_or(displayedSeconds);
}
inline juce::String amplitudeText(double gain) {return gain<=0?controltext::utf8("\xe2\x88\x92inf dB"):juce::String(std::abs(20*std::log10(gain))<.005?0:20*std::log10(gain),2)+" dB";}
inline double amplitudeFromText(const juce::String& text) {if(text.containsIgnoreCase("inf")||text.containsIgnoreCase("mute"))return 0;if(text.containsChar('%'))return text.getDoubleValue()/100;return std::pow(10.0,text.getDoubleValue()/20);}
}


#pragma once
#include <JuceHeader.h>
#include "ModulationPrecision.h"

// Presentation and gesture geometry only. This code is shared by the synth
// knobs, sampler, envelopes, LFO editors, rhythm controls and embedded FX.
namespace modulationui {
struct Affordance {
    juce::Rectangle<float> track;
    juce::Rectangle<int> badge;
    float radius=0;
};
inline Affordance affordance(juce::Slider& slider,float rotaryRadius=-1.f){
    Affordance result;
    const auto bounds=slider.getLookAndFeel().getSliderLayout(slider).sliderBounds
        .getIntersection(slider.getLocalBounds());
    result.track=bounds.toFloat();
    auto inside=bounds.reduced(1);
    // Keep the affordance in the track, never over the numeric entry box.
    if(inside.getWidth()>=28&&inside.getHeight()>=24){
        auto top=inside.removeFromTop(14);
        result.badge=top.removeFromRight(juce::jmin(64,top.getWidth()));
    }
    if(slider.isRotary()){
        const float fit=juce::jmin(result.track.getWidth(),result.track.getHeight())*.43f;
        result.radius=rotaryRadius>=0?juce::jmin(rotaryRadius,fit):fit;
    }
    return result;
}
inline bool depthHit(const Affordance& a,juce::Point<float> position){
    if(!a.track.contains(position))return false;
    if(a.badge.contains(position.roundToInt()))return true;
    if(a.radius>=8.f&&std::abs(position.getDistanceFrom(a.track.getCentre())-a.radius)<=4.f)return true;
    // Short sliders use their coloured top edge as the depth handle.
    return a.radius<8.f&&a.badge.isEmpty()&&a.track.contains(position)&&position.y<a.track.getY()+4.f;
}
inline juce::String sourceTag(const juce::String& description){
    if(description=="INFINITY:ENV:0")return "ENV";
    const auto n=description.fromLastOccurrenceOf(":",false,false).getIntValue()+1;
    if(description.startsWith("INFINITY:LFO:"))return "L"+juce::String(n);
    if(description.startsWith("INFINITY:MACRO:"))return "M"+juce::String(n);
    if(description.startsWith("INFINITY:PERFORMANCE:"))return "P"+juce::String(n);
    return {};
}
inline juce::String depthTag(const juce::String& id){
    if(id.startsWith("ampFlexDepth"))return "ENV";
    const auto tag=[&](const char* prefix,const char* label){
        return juce::String(label)+juce::String(id.substring(juce::String(prefix).length()).getIntValue()+1);
    };
    if(id.startsWith("lfoFlexDepth"))return tag("lfoFlexDepth","L");
    if(id.startsWith("freeMacroDepth"))return tag("freeMacroDepth","M");
    if(id.startsWith("performanceFlexDepth"))return tag("performanceFlexDepth","P");
    return {};
}
inline void paintDepth(juce::Graphics& g,const Affordance& a,float amount,const juce::String& tag,
                       const juce::Font& font,bool dragging,bool hasRangeArc=false,bool showBadge=true){
    const auto ink=juce::Colour(0xff76ceff);
    // Synth controls may additionally show the actual parameter-range arc.
    // Keep that arc legible while making the entire ring a grab target.
    g.setColour(ink.withAlpha(amount==0.f?.42f:hasRangeArc?.48f:.92f));
    if(a.radius>=8.f)g.drawEllipse(a.track.getCentreX()-a.radius,a.track.getCentreY()-a.radius,a.radius*2,a.radius*2,1.5f);
    else if(!a.track.isEmpty())g.drawRoundedRectangle(a.track.reduced(.6f),2.f,1.3f);
    if(showBadge&&!a.badge.isEmpty()){
        g.setColour(juce::Colour(0xf5101920));g.fillRoundedRectangle(a.badge.toFloat(),3.f);
        g.setColour(ink);g.drawRoundedRectangle(a.badge.toFloat().reduced(.5f),3.f,.8f);
        g.setFont(font);
        const auto value=juce::String(amount>0?"+":"")+juce::String(amount*100.f,dragging?1:0)+"%";
        g.drawFittedText((a.badge.getWidth()>=48?tag+" ":juce::String{})+value,a.badge.reduced(2,0),juce::Justification::centred,1,.72f);
    }
}
inline void paintDropHighlight(juce::Graphics& g,const juce::Component& component){
    g.setColour(juce::Colour(0xff76ceff));g.drawRoundedRectangle(component.getLocalBounds().toFloat().reduced(1.f),4.f,2.f);
}
inline float wheelDepthDelta(const juce::MouseWheelDetails& wheel,const juce::String& name,bool fine,float amount){
    if(!std::isfinite(wheel.deltaY))return 0;
    return delta(100.f*juce::jlimit(-1.f,1.f,wheel.deltaY)*(wheel.isReversed?-1.f:1.f),name,fine,amount);
}
}

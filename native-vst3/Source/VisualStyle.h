#pragma once
#include <JuceHeader.h>

// Presentation only. No audio parameters or engine state belong in this file.
namespace instrument {
inline constexpr juce::uint32 chassis=0xff15171a, panel=0xff202328, well=0xff101215;
inline constexpr juce::uint32 edge=0xff34383d, blue=0xff18a9e6, dimBlue=0xff0876a5;
inline constexpr juce::uint32 text=0xffc5c9ce, secondary=0xff879099, amber=0xffc6a044;
inline constexpr juce::uint32 grid=0xff283038, clip=0xffe67b64;
inline juce::Colour colour(juce::uint32 value){return juce::Colour(value);}
juce::Typeface::Ptr bodyTypeface();
juce::Typeface::Ptr headingTypeface();
juce::Typeface::Ptr digitalTypeface();
inline juce::Font body(float size=11){return juce::Font(juce::FontOptions(bodyTypeface()).withHeight(juce::jmax(11.5f,size)));}
inline juce::Font digital(float size=10){return juce::Font(juce::FontOptions(digitalTypeface()).withHeight(size));}
inline juce::Font heading(float size=12){return juce::Font(juce::FontOptions(headingTypeface()).withHeight(size).withKerningFactor(.035f));}
inline void engraved(juce::Graphics& g,const juce::String& text,juce::Rectangle<int> r,float size=12,bool active=true){g.setFont(heading(size));g.setColour(juce::Colour(0xaa05080a));g.drawText(text,r.translated(0,-1),juce::Justification::centredLeft);g.setColour(colour(active?instrument::text:instrument::secondary));g.drawText(text,r,juce::Justification::centredLeft);}
inline float knobRadius(const juce::Slider& slider,float width,float height){
    return bool(slider.getProperties()["hardwarePrimary"])?juce::jlimit(16.f,20.f,juce::jmin(width,height)*.5f-3.f):16.f;
}
}

#pragma once
#include <JuceHeader.h>

// Presentation only. No audio parameters or engine state belong in this file.
namespace instrument {
inline constexpr juce::uint32 chassis=0xff141318, panel=0xff232229, well=0xff0c0b10;
inline constexpr juce::uint32 edge=0xff423a47, pink=0xffff4f9d, dimPink=0xff9e315f, blush=0xffffc0dc;
// Existing presentation names stay source compatible across the native panels.
inline constexpr juce::uint32 blue=pink, dimBlue=dimPink;
inline constexpr juce::uint32 text=0xffdbd6df, secondary=0xffa39aa8, amber=0xffc6a044;
inline constexpr juce::uint32 grid=0xff342c38, clip=0xffe67b64;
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

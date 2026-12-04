#pragma once
#include <JuceHeader.h>
#include "SpaceStackFx.h"
#include "InstrumentFonts.h"

// Presentation only. No audio parameters or engine state belong in this file.
namespace instrument {
inline constexpr juce::uint32 chassis=0xff11161b, panel=0xff292c30, well=0xff080c12;
inline constexpr juce::uint32 edge=0xff424a52, pink=0xff65c8ff, dimPink=0xff24628b, blush=0xffb4e6ff;
// Existing presentation names stay source compatible across the native panels.
inline constexpr juce::uint32 blue=pink, dimBlue=dimPink;
inline constexpr juce::uint32 text=0xffe4e7ea, secondary=0xffb7c4cf, amber=0xffc6a044;
inline constexpr juce::uint32 grid=0xff303338, clip=0xffe67b64;
inline juce::Colour colour(juce::uint32 value){return juce::Colour(value);}
juce::Typeface::Ptr bodyTypeface();
juce::Typeface::Ptr headingTypeface();
juce::Typeface::Ptr digitalTypeface();
inline juce::Font body(float size=11){return instrumentfonts::font(juce::jmax(10.f,size),.012f);}
inline juce::Font digital(float size=10){return instrumentfonts::font(size,0,false,true);}
inline juce::Font heading(float size=12){return instrumentfonts::font(size,.065f,true);}
inline void engraved(juce::Graphics& g,const juce::String& text,juce::Rectangle<int> r,float size=12,bool active=true){g.setFont(heading(size));g.setColour(juce::Colour(0xaa05080a));g.drawText(text,r.translated(0,-1),juce::Justification::centredLeft);g.setColour(colour(active?instrument::text:instrument::secondary));g.drawText(text,r,juce::Justification::centredLeft);}
inline float knobRadius(const juce::Slider& slider,float width,float height){
    // Leave room for the source renderer's skirt and scale marks; the soft shadow is clipped by the cell.
    // This radius is also used by ModSlider's modulation hit testing.
    const float available=juce::jmax(0.f,(juce::jmin(width,height)-4.f)/2.35f);
    return juce::jmin(available,bool(slider.getProperties()["hardwarePrimary"])?26.f:20.f);
}
}

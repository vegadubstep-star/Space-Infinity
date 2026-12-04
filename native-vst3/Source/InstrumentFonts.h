#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
namespace instrumentfonts {
juce::Typeface::Ptr body();
juce::Typeface::Ptr heading();
juce::Typeface::Ptr mono();
inline juce::Font font(float height,float tracking=.02f,bool bold=false,bool numbers=false){return juce::Font(juce::FontOptions(numbers?mono():bold?heading():body()).withHeight(height)).withExtraKerningFactor(tracking);}
inline juce::Typeface::Ptr forFont(const juce::Font& font){const auto name=font.getTypefaceName();return name.containsIgnoreCase("Plex")?mono():name.containsIgnoreCase("Condensed")||font.isBold()?heading():body();}
}

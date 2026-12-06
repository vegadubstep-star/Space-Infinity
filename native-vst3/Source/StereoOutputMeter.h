#pragma once
#include "HardwareTheme.h"

// Display-only ballistics; channel peaks are measured after the final output stage.
class StereoOutputMeter final : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void()> onReset;
    StereoOutputMeter(){setName("Master stereo output meters");setMouseCursor(juce::MouseCursor::PointingHandCursor);setTooltip("Left / right final output peaks, -60 to 0 dBFS. White marks hold peaks briefly. Red indicators latch at 0 dBFS; click to reset.");}
    void pushPeaks(std::array<float,2> peaks){
        for(size_t ch=0;ch<2;++ch){const float peak=std::isfinite(peaks[ch])?juce::jmax(0.f,peaks[ch]):0.f;
            levels[ch]=juce::jmax(peak,levels[ch]*.88f);
            if(peak>=held[ch]){held[ch]=peak;holdTicks[ch]=16;}else if(holdTicks[ch]>0)--holdTicks[ch];else held[ch]*=.94f;
            clipped[ch]=clipped[ch]||peak>=1.f;
        }repaint();
    }
    void resetPeaks(){held=levels;holdTicks={};clipped={};repaint();}
    std::array<float,2> displayedPeaks()const{return levels;}
    std::array<float,2> heldPeaks()const{return held;}
    std::array<bool,2> clippedChannels()const{return clipped;}
    void mouseDown(const juce::MouseEvent&)override{resetPeaks();if(onReset)onReset();}
    void paint(juce::Graphics& g)override{
        HardwareTheme::display(g,getLocalBounds().toFloat());
        auto rows=getLocalBounds().reduced(4,3);const int height=(rows.getHeight()-3)/2;
        for(size_t ch=0;ch<2;++ch){auto row=rows.removeFromTop(height);rows.removeFromTop(3);
            g.setFont(instrument::heading(9));g.setColour(instrument::colour(instrument::text));g.drawText(ch==0?"L":"R",row.removeFromLeft(13),juce::Justification::centredLeft);
            const auto clip=row.removeFromRight(7).toFloat();row.removeFromRight(4);const auto bar=row.toFloat();
            const auto position=[](float peak){return juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(peak,-60.f)+60.f)/60.f);};
            const float amount=position(levels[ch]);
            for(int segment=0;segment<30;++segment){const float start=float(segment)/30,stop=float(segment+1)/30;
                const auto colour=segment>=29?juce::Colour(0xffff6b6b):segment>=27?juce::Colour(0xffe8bc69):HardwareTheme::activeLight();
                g.setColour(start<amount?colour:colour.withAlpha(.13f));g.fillRect(bar.getX()+bar.getWidth()*start,bar.getY(),juce::jmax(.5f,bar.getWidth()*(stop-start)-1),bar.getHeight());
            }
            if(held[ch]>.00001f){g.setColour(juce::Colour(0xffe7f1f5));const float x=bar.getX()+juce::jlimit(0.f,bar.getWidth()-1,position(held[ch])*bar.getWidth());g.fillRect(x,bar.getY(),1.f,bar.getHeight());}
            g.setColour(clipped[ch]?juce::Colour(0xffff6b6b):juce::Colour(0xff47292c));g.fillRoundedRectangle(clip,1);
        }
    }
private:
    std::array<float,2> levels{},held{};std::array<int,2> holdTicks{};std::array<bool,2> clipped{};
};

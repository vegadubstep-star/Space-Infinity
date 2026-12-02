#include "HardwareTheme.h"
#include <Artwork.h>
const juce::Image& HardwareTheme::knob(bool){
    static const auto silver=[] {
        auto image=juce::ImageCache::getFromMemory(Artwork::KnobSilver_png,Artwork::KnobSilver_pngSize).createCopy();
        {juce::Image::BitmapData pixels(image,juce::Image::BitmapData::readWrite);for(int y=0;y<pixels.height;++y)for(int x=0;x<pixels.width;++x){auto c=pixels.getPixelColour(x,y);if(c.getAlpha())pixels.setPixelColour(x,y,c.withSaturation(0));}}
        juce::Graphics g(image);const juce::Rectangle<float> face{117,117,278,278};juce::ColourGradient satin(juce::Colour(0xffdde5eb),150,125,juce::Colour(0xff48525d),350,395,false);satin.addColour(.27,juce::Colour(0xffbcc7d0));satin.addColour(.58,juce::Colour(0xff8a98a5));g.setGradientFill(satin);g.fillEllipse(face);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x58f5fbff),178,151,juce::Colour(0x00f5fbff),345,325,true));g.fillEllipse(face);
        for(int i=0;i<24;++i){const float radius=14+float(i)*5.1f;g.setColour(juce::Colour(i%2?0x08ffffff:0x10101a23));g.drawEllipse(juce::Rectangle<float>(radius*2,radius*2).withCentre({256,256}),1);}
        g.setColour(juce::Colour(0x80424d58));g.drawEllipse(face.expanded(2),3);juce::Path edge;edge.addCentredArc(256,256,141,141,0,-1.55f,.28f,true);g.setColour(juce::Colour(0xcceef5fa));g.strokePath(edge,juce::PathStrokeType(3));juce::Path lower;lower.addCentredArc(256,256,141,141,0,1.6f,3.2f,true);g.setColour(juce::Colour(0xaa222c36));g.strokePath(lower,juce::PathStrokeType(3));return image;
    }();return silver;
}
const juce::Image& HardwareTheme::grain(){static const auto image=juce::ImageCache::getFromMemory(Artwork::BrushedGrain_png,Artwork::BrushedGrain_pngSize);return image;}

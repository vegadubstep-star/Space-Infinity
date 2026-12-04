#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ControlGeometry.h"
struct LogoArtwork {
    juce::Image shadow,metal,light;
    static juce::Image fromSvg(const juce::String& svg){
        juce::Image image(juce::Image::ARGB,1350,275,true,juce::SoftwareImageType{});
        if(auto xml=juce::XmlDocument::parse(svg))if(auto drawable=juce::Drawable::createFromSVG(*xml)){juce::Graphics g(image);drawable->drawWithin(g,image.getBounds().toFloat(),juce::RectanglePlacement::centred,1);}
        return image;
    }
    explicit LogoArtwork(const juce::Image& master,bool preserveColour=false){
        if(!master.isValid())return;
        if(preserveColour){
            juce::Rectangle<int> ink;juce::Image::BitmapData pixels(master,juce::Image::BitmapData::readOnly);
            for(int y=0;y<pixels.height;++y)for(int x=0;x<pixels.width;++x)if(pixels.getPixelColour(x,y).getAlpha()>12)ink=ink.getUnion({x,y,1,1});
            if(ink.isEmpty())return;
            const auto source=master.getClippedImage(ink.expanded(4).getIntersection(master.getBounds()));
            metal=juce::Image(juce::Image::ARGB,1000,232,true,juce::SoftwareImageType{});shadow=metal.createCopy();light=metal.createCopy();
            {juce::Graphics g(metal);g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);g.drawImageWithin(source,8,4,984,224,juce::RectanglePlacement::centred,false);}
            {juce::Graphics g(shadow);g.setColour(juce::Colour(0x70000000));g.drawImageAt(metal,0,0,true);}
            {juce::Graphics g(light);g.setColour(juce::Colour(0x22ffffff));g.drawImageAt(metal,0,0,true);}
            return;
        }
        const auto accent=[](juce::Colour c){return c.getBlue()>64&&float(c.getBlue())>float(c.getRed())*1.25f&&float(c.getBlue())>float(c.getGreen())*1.4f;};
        const auto coverage=[](juce::Colour c){return juce::jlimit(0.f,1.f,(c.getBrightness()-.12f)/.76f)*c.getFloatAlpha();};
        juce::Rectangle<int> ink;
        {juce::Image::BitmapData source(master,juce::Image::BitmapData::readOnly);for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)if(coverage(source.getPixelColour(x,y))>.5f)ink=ink.getUnion({x,y,1,1});}
        if(ink.isEmpty())return;ink=ink.expanded(1).getIntersection(master.getBounds());
        juce::Image letters(juce::Image::ARGB,ink.getWidth(),ink.getHeight(),true,juce::SoftwareImageType{}),violet(juce::Image::ARGB,ink.getWidth(),ink.getHeight(),true,juce::SoftwareImageType{});
        {juce::Image::BitmapData source(master,juce::Image::BitmapData::readOnly),body(letters,juce::Image::BitmapData::writeOnly),colour(violet,juce::Image::BitmapData::writeOnly);for(int y=0;y<ink.getHeight();++y)for(int x=0;x<ink.getWidth();++x){const auto c=source.getPixelColour(x+ink.getX(),y+ink.getY());if(accent(c))colour.setPixelColour(x,y,juce::Colours::white.withAlpha(coverage(c)));else body.setPixelColour(x,y,juce::Colours::white.withAlpha(coverage(c)));}}
        constexpr int w=1000,h=232;shadow=juce::Image(juce::Image::ARGB,w,h,true,juce::SoftwareImageType{});metal=juce::Image(juce::Image::ARGB,w,h,true,juce::SoftwareImageType{});light=juce::Image(juce::Image::ARGB,w,h,true,juce::SoftwareImageType{});
        const auto draw=[&](juce::Image& target,const juce::Image& mask,juce::FillType fill){juce::Graphics g(target);g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);g.setFillType(fill);g.drawImageWithin(mask,0,0,w,h,juce::RectanglePlacement::xLeft|juce::RectanglePlacement::yMid,true);};
        draw(shadow,letters,juce::FillType(juce::Colour(0x88080b0c)));draw(shadow,violet,juce::FillType(juce::Colour(0x88080b0c)));juce::ColourGradient platinum(juce::Colour(0xfffff5fb),0,0,juce::Colour(0xff81878f),0,h,false);platinum.addColour(.38,juce::Colour(0xffdce1e7));platinum.addColour(.49,juce::Colour(0xffaab1b9));platinum.addColour(.52,juce::Colour(0xfffff5fc));draw(metal,letters,juce::FillType(platinum));draw(metal,violet,juce::FillType(juce::Colour(0xff76ceff)));
        juce::ColourGradient glow(juce::Colour(infinityui::signalColour),0,0,juce::Colour(0xff49809e),w,0,false);glow.addColour(.74,juce::Colour(0xffd9eaff));draw(light,letters,juce::FillType(glow));
    }
};

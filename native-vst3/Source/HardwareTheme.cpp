#include "HardwareTheme.h"
#include <Artwork.h>
namespace instrumentfonts {
juce::Typeface::Ptr body(){static const auto face=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowRegular_ttf,Artwork::BarlowRegular_ttfSize);return face;}
juce::Typeface::Ptr heading(){static const auto face=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowCondensedSemiBold_ttf,Artwork::BarlowCondensedSemiBold_ttfSize);return face;}
juce::Typeface::Ptr mono(){static const auto face=juce::Typeface::createSystemTypefaceFor(Artwork::IBMPlexMonoRegular_ttf,Artwork::IBMPlexMonoRegular_ttfSize);return face;}
}

void HardwareTheme::drawKnob(juce::Graphics& g,juce::Point<float> c,float radius,bool silver){
    const auto body=juce::Rectangle<float>(radius*1.83f,radius*1.83f).withCentre(c);
    // The cylindrical skirt extends below the softly domed crown.
    g.setColour(juce::Colour(0xff08090a));g.fillEllipse(body.expanded(.4f).translated(0,1.7f));
    juce::ColourGradient rim(juce::Colour(silver?0xffc1c7cb:0xff4b525a),body.getX(),body.getY(),juce::Colour(silver?0xff414a54:0xff080c11),body.getRight(),body.getBottom(),false);rim.addColour(.48,juce::Colour(silver?0xff707b84:0xff202830));g.setGradientFill(rim);g.fillEllipse(body);
    const auto face=body.reduced(silver?2.8f:1.6f).translated(0,-.4f);
    if(silver){
        // A cached smooth reflection map avoids seams between antialiased wedges.
        static const auto reflection=[] {juce::Image image(juce::Image::RGB,256,256,false,juce::SoftwareImageType{});juce::Image::BitmapData pixels(image,juce::Image::BitmapData::writeOnly);for(int y=0;y<256;++y)for(int x=0;x<256;++x){const double dx=(x-127.5)/128,dy=(y-127.5)/128,a=std::atan2(dy,dx),r=std::sqrt(dx*dx+dy*dy);const int v=juce::jlimit(95,230,int(174+33*std::cos(2*a+.8)+10*std::cos(4*a-.4)-15*r-8*dy));pixels.setPixelColour(x,y,juce::Colour::fromRGB(juce::uint8(v),juce::uint8(v+3),juce::uint8(v+6)));}return image;}();
        {juce::Graphics::ScopedSaveState clip(g);juce::Path disc;disc.addEllipse(face);g.reduceClipRegion(disc);g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);g.drawImage(reflection,face);}
        g.setColour(juce::Colour(0xff626c75));g.drawEllipse(face,.65f);g.setColour(juce::Colour(0x65ffffff));g.drawEllipse(face.reduced(1),.5f);
    }else{
        juce::ColourGradient dome(juce::Colour(0xff595d62),c.x-radius*.35f,c.y-radius*.6f,juce::Colour(0xff16181a),c.x+radius*.4f,c.y+radius*.75f,false);dome.addColour(.38f,juce::Colour(0xff363a3f));dome.addColour(.7f,juce::Colour(0xff25282b));g.setGradientFill(dome);g.fillEllipse(face);
        g.setColour(juce::Colour(0xff0f1112));g.drawEllipse(face,.7f);g.setColour(juce::Colour(0x18585f67));g.drawEllipse(face.reduced(.8f),.45f);
    }
    juce::Path light;light.addCentredArc(c.x,c.y,body.getWidth()*.5f-.3f,body.getHeight()*.5f-.3f,0,-1.35f,.5f,true);g.setColour(juce::Colour(silver?0xb0fff4fa:0x80848c96));g.strokePath(light,juce::PathStrokeType(.65f));
    if(silver){juce::Path reflection;reflection.addCentredArc(c.x,c.y,face.getWidth()*.43f,face.getHeight()*.43f,0,-.9f,.2f,true);g.setColour(juce::Colour(0x75ffffff));g.strokePath(reflection,juce::PathStrokeType(.55f));}
}
const juce::Image& HardwareTheme::grain(){
    static const auto image=[] {juce::Image result(juce::Image::RGB,192,192,false,juce::SoftwareImageType{});juce::Random random(614273);juce::Image::BitmapData pixels(result,juce::Image::BitmapData::writeOnly);for(int y=0;y<192;++y)for(int x=0;x<192;++x){const auto v=juce::uint8(115+random.nextInt(26));pixels.setPixelColour(x,y,juce::Colour(v,v,v));}return result;}();return image;
}
namespace instrument {
juce::Typeface::Ptr bodyTypeface(){static auto type=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowCondensedRegular_ttf,Artwork::BarlowCondensedRegular_ttfSize);return type;}
juce::Typeface::Ptr headingTypeface(){static auto type=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowCondensedSemiBold_ttf,Artwork::BarlowCondensedSemiBold_ttfSize);return type;}
juce::Typeface::Ptr digitalTypeface(){static auto type=juce::Typeface::createSystemTypefaceFor(Artwork::IBMPlexMonoRegular_ttf,Artwork::IBMPlexMonoRegular_ttfSize);return type;}
}
juce::Typeface::Ptr HardwareTheme::getTypefaceForFont(const juce::Font& font){
    return instrumentfonts::forFont(font);
}

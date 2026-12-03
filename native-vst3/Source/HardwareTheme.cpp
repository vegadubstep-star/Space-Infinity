#include "HardwareTheme.h"
#include <Artwork.h>
void HardwareTheme::drawKnob(juce::Graphics& g,juce::Point<float> centre,float radius,float alpha){
    // Draw the crown at device resolution. A 512-pixel grip bitmap reduced to
    // a 28-pixel face turns its fine ridges into a noisy, soft-looking fringe.
    juce::Graphics::ScopedSaveState save(g);g.beginTransparencyLayer(alpha);
    const auto body=juce::Rectangle<float>(radius*1.82f,radius*1.82f).withCentre(centre);
    juce::ColourGradient bevel(juce::Colour(0xffb6c7d0),body.getX(),body.getY(),juce::Colour(0xff25323c),body.getRight(),body.getBottom(),false);
    bevel.addColour(.28,juce::Colour(0xff708693));bevel.addColour(.51,juce::Colour(0xff273b48));bevel.addColour(.76,juce::Colour(0xff839ca9));g.setGradientFill(bevel);g.fillEllipse(body);
    g.setColour(juce::Colour(0xff121b23));g.drawEllipse(body,.9f);
    const auto face=body.reduced(1.25f);
    juce::ColourGradient satin(juce::Colour(0xff899fac),face.getX(),face.getY(),juce::Colour(0xff23333e),face.getRight(),face.getBottom(),false);
    satin.addColour(.32,juce::Colour(0xff6e8797));satin.addColour(.58,juce::Colour(0xff425c6c));g.setGradientFill(satin);g.fillEllipse(face);
    // Broad machining marks remain legible at 100%, without stippling the rim.
    {juce::Graphics::ScopedSaveState clip(g);juce::Path disc;disc.addEllipse(face.reduced(.8f));g.reduceClipRegion(disc);for(int i=-2;i<=2;++i){const float y=centre.y+i*4.f;g.setColour(juce::Colour(0x06ffffff));g.drawHorizontalLine(juce::roundToInt(y),face.getX(),face.getRight());}}
    juce::Path highlight;highlight.addCentredArc(centre.x,centre.y,face.getWidth()*.5f,face.getHeight()*.5f,0,-1.5f,.35f,true);g.setColour(juce::Colour(0x9acde5ee));g.strokePath(highlight,juce::PathStrokeType(.85f));
    juce::Path shade;shade.addCentredArc(centre.x,centre.y,face.getWidth()*.5f,face.getHeight()*.5f,0,1.55f,3.1f,true);g.setColour(juce::Colour(0x99121f28));g.strokePath(shade,juce::PathStrokeType(.8f));g.endTransparencyLayer();
}
const juce::Image& HardwareTheme::grain(){static const auto image=juce::ImageCache::getFromMemory(Artwork::BrushedGrain_png,Artwork::BrushedGrain_pngSize);return image;}

juce::Typeface::Ptr HardwareTheme::getTypefaceForFont(const juce::Font& font){
    static auto regular=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowRegular_ttf,Artwork::BarlowRegular_ttfSize);
    static auto semibold=juce::Typeface::createSystemTypefaceFor(Artwork::BarlowSemiBold_ttf,Artwork::BarlowSemiBold_ttfSize);
    return font.isBold()?semibold:regular;
}

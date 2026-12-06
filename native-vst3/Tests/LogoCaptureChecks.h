#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
namespace logochecks {
struct Coverage {int expected=0,matching=0;juce::Rectangle<int> ink;};
inline juce::Rectangle<int> lowerStrokes(int width,int height){
    // Current central wordmark, in the 1280x868 design canvas. Map through
    // the editor's letterboxing before comparing native and component pixels.
    const float scale=std::min(width/1280.f,height/868.f);
    return juce::Rectangle<float>{544,40,192,26}.transformedBy(
        juce::AffineTransform::scale(scale).translated((width-1280*scale)*.5f,(height-868*scale)*.5f))
        .getSmallestIntegerContainer().getIntersection({0,0,width,height});
}
inline Coverage coverage(const juce::Image& reference,const juce::Image& actual){
    Coverage result;if(!reference.isValid()||!actual.isValid()||reference.getBounds()!=actual.getBounds())return result;
    const auto region=lowerStrokes(reference.getWidth(),reference.getHeight());
    juce::Image::BitmapData expected(reference,juce::Image::BitmapData::readOnly),pixels(actual,juce::Image::BitmapData::readOnly);
    for(int y=region.getY();y<region.getBottom();++y)for(int x=region.getX();x<region.getRight();++x){
        const auto a=expected.getPixelColour(x,y),background=expected.getPixelColour(std::min(reference.getWidth()-1,region.getRight()+8),y);
        if(int(a.getGreen())-int(background.getGreen())<=35)continue;
        ++result.expected;result.ink=result.ink.getUnion({x,y,1,1});bool found=false;
        // Native DPI rasterisation can place an antialiased edge on the next
        // pixel. Accept one pixel of alignment, never a blank background tap.
        for(int dy=-1;dy<=1&&!found;++dy)for(int dx=-1;dx<=1&&!found;++dx){
            const int px=std::clamp(x+dx,region.getX(),region.getRight()-1),py=std::clamp(y+dy,region.getY(),region.getBottom()-1);
            const auto b=pixels.getPixelColour(px,py),actualBackground=pixels.getPixelColour(std::min(actual.getWidth()-1,region.getRight()+8),py);
            // Window capture softens the tiny metal edges: reference contrast
            // 35 can rasterise below 25 natively. Ten still excludes background.
            if(int(b.getGreen())-int(actualBackground.getGreen())<=10)continue;
            found=std::abs(int(a.getRed())-int(b.getRed()))<55&&std::abs(int(a.getGreen())-int(b.getGreen()))<55&&std::abs(int(a.getBlue())-int(b.getBlue()))<55;
        }
        if(found)++result.matching;
    }
    return result;
}
}

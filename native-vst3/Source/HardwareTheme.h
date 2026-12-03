#pragma once
#include "PopupScope.h"
#include "ControlGeometry.h"
#include <JuceHeader.h>
#include <cmath>

// Original HiDPI material artwork. Studio lighting stays fixed to the chassis
// while engraved pointers and value rings follow each parameter.
class HardwareTheme : public juce::LookAndFeel_V4 {
public:
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& font) override;
    HardwareTheme() {
        const auto ink=juce::Colour(0xffdce4eb), dark=juce::Colour(0xff10171d);
        setColour(juce::Label::textColourId,ink);
        setColour(juce::Slider::textBoxTextColourId,ink);
        setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        setColour(juce::ComboBox::textColourId,ink);
        setColour(juce::ComboBox::backgroundColourId,dark);
        setColour(juce::ComboBox::outlineColourId,juce::Colours::transparentBlack);
        setColour(juce::PopupMenu::backgroundColourId,juce::Colour(0xff1c242c));
        setColour(juce::PopupMenu::textColourId,ink);
        setColour(juce::PopupMenu::highlightedBackgroundColourId,juce::Colour(0xff29434d));
        setColour(juce::TextButton::textColourOffId,ink);
        setColour(juce::TextButton::textColourOnId,juce::Colour(0xffc8fbff));
        setColour(juce::TextEditor::backgroundColourId,dark);
        setColour(juce::TextEditor::textColourId,ink);
        setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff1b1d1c));
    }

    static juce::Colour activeLight(){return juce::Colour(infinityui::signalColour);}
    static void signalGradient(juce::Graphics& g,juce::Rectangle<float> area,float alpha=1){juce::ColourGradient light(activeLight().withMultipliedAlpha(alpha),area.getX(),area.getY(),juce::Colour(0xff00bfff).withMultipliedAlpha(alpha),area.getRight(),area.getBottom(),false);light.addColour(.48,juce::Colour(0xffa5faff).withMultipliedAlpha(alpha));g.setGradientFill(light);}
    static void texture(juce::Graphics& g,juce::Rectangle<float> r,float alpha=.055f) {
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(r.toNearestInt());
        g.setTiledImageFill(grain(),0,0,alpha);
        g.fillRect(r);
    }

    static void screw(juce::Graphics& g,float x,float y,float radius=3.8f) {
        auto r=juce::Rectangle<float>(radius*2,radius*2).withCentre({x,y});
        g.setColour(juce::Colour(0x99000000));g.fillEllipse(r.expanded(1).translated(0,1));
        juce::ColourGradient metal(juce::Colour(0xffa29c8c),x-radius,y-radius,
            juce::Colour(0xff252624),x+radius,y+radius,false);
        metal.addColour(.48,juce::Colour(0xff66675f));
        g.setGradientFill(metal);g.fillEllipse(r);
        g.setColour(juce::Colour(0xff121512));g.drawEllipse(r,.6f);
        g.drawLine(x-radius*.56f,y+radius*.35f,x+radius*.56f,y-radius*.35f,1.4f);
        g.setColour(juce::Colour(0x508b8d7e));
        g.drawLine(x-radius*.5f,y+radius*.35f+1,x+radius*.5f,y-radius*.35f+1,.5f);
    }

    static void cyanMetal(juce::Graphics& g,juce::Rectangle<float> r,float radius=3){
        juce::Graphics::ScopedSaveState save(g);juce::Path clip;clip.addRoundedRectangle(r,radius);g.reduceClipRegion(clip);
        juce::ColourGradient anodised(juce::Colour(0xff0b2934),r.getX(),r.getY(),juce::Colour(0xff0a2836),r.getRight(),r.getBottom(),false);
        anodised.addColour(.08,juce::Colour(0xff286375));anodised.addColour(.22,juce::Colour(0xff1c5263));anodised.addColour(.53,juce::Colour(0xff173a49));anodised.addColour(.85,juce::Colour(0xff172b37));g.setGradientFill(anodised);g.fillRect(r);texture(g,r,.04f);
        juce::ColourGradient sheen(juce::Colour(0x14e4fdff),r.getX()+r.getWidth()*.12f,r.getY(),juce::Colours::transparentWhite,r.getX()+r.getWidth()*.60f,r.getBottom(),false);g.setGradientFill(sheen);g.fillRect(r);
        g.setColour(juce::Colour(0x7060adbb));g.drawRoundedRectangle(r.reduced(.5f),radius,.7f);g.setColour(juce::Colour(0x88b5f4ff));g.drawHorizontalLine(int(r.getY()+1),r.getX()+3,r.getRight()-3);
    }
    static void panelMetal(juce::Graphics& g,juce::Rectangle<float> r,float radius=3){
        juce::ColourGradient finish(juce::Colour(0xff2b3239),r.getX(),r.getY(),juce::Colour(0xff1c232a),r.getX()+r.getWidth()*.35f,r.getBottom(),false);finish.addColour(.38,juce::Colour(0xff242b32));g.setGradientFill(finish);g.fillRoundedRectangle(r,radius);texture(g,r,.018f);
        g.setColour(juce::Colour(0x447b8792));g.drawHorizontalLine(int(r.getY()+.8f),r.getX()+3,r.getRight()-3);g.setColour(juce::Colour(0x900a0e12));g.drawRoundedRectangle(r.reduced(.5f),radius,.65f);
    }
    static void module(juce::Graphics& g,juce::Rectangle<float> r,bool =false){
        g.setColour(juce::Colour(0x78000000));g.fillRoundedRectangle(r.translated(0,2),4);g.setColour(juce::Colour(0xff10161b));g.fillRoundedRectangle(r,4);panelMetal(g,r.reduced(1));
        g.setColour(juce::Colour(0x28495763));g.drawRoundedRectangle(r.reduced(.5f),4,.7f);
    }
    static void logoRecess(juce::Graphics& g,juce::Rectangle<float> r){
        juce::Graphics::ScopedSaveState state(g);g.setColour(juce::Colour(0x90000000));g.fillRoundedRectangle(r.expanded(1).translated(0,1),4);
        juce::ColourGradient edge(juce::Colour(0xff080f14),r.getX(),r.getY(),juce::Colour(0xff8babb5),r.getRight(),r.getBottom(),false);edge.addColour(.48,juce::Colour(0xff20343d));g.setGradientFill(edge);g.fillRoundedRectangle(r,4);
        const auto face=r.reduced(1.5f);g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d171e),face.getX(),face.getY(),juce::Colour(0xff26333b),face.getX(),face.getBottom(),false));g.fillRoundedRectangle(face,3);texture(g,face,.035f);
        g.setColour(juce::Colour(0xa9000000));g.drawRoundedRectangle(face.reduced(.5f),3,1.2f);g.setColour(juce::Colour(0x70374e5c));g.drawHorizontalLine(int(face.getBottom()-1),face.getX()+4,face.getRight()-4);
        // The badge is recessed; chassis screws stay on the outer frame.
    }
    static void display(juce::Graphics& g,juce::Rectangle<float> r){
        auto bezel=r.expanded(2);
        g.setColour(juce::Colour(0x99000000));g.fillRoundedRectangle(bezel.translated(0,2),4);
        juce::ColourGradient rim(juce::Colour(0xff47535e),bezel.getX(),bezel.getY(),juce::Colour(0xff111019),bezel.getRight(),bezel.getBottom(),false);
        rim.addColour(.2,juce::Colour(0xff212a32));g.setGradientFill(rim);g.fillRoundedRectangle(bezel,4);
        g.setColour(juce::Colour(0xff03050a));g.fillRoundedRectangle(bezel.reduced(1.2f),3);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0b141c),0,r.getY(),juce::Colour(0xff060c12),0,r.getBottom(),false));g.fillRect(r);
        juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(r.toNearestInt());
        juce::ColourGradient reflection(juce::Colour(0x0fd8e3f4),r.getX(),r.getY(),juce::Colours::transparentWhite,r.getCentreX(),r.getBottom(),false);
        reflection.addColour(.30,juce::Colour(0x06ffffff));reflection.addColour(.40,juce::Colours::transparentWhite);g.setGradientFill(reflection);g.fillRect(r);
        g.setColour(juce::Colour(0x1675a3b4));g.drawHorizontalLine(int(r.getY()),r.getX(),r.getRight());
    }

    static void chassis(juce::Graphics& g,juce::Rectangle<int> area) {
        auto r=area.toFloat();
        g.fillAll(juce::Colour(0xff101210));
        for(const float x:{0.0f,r.getWidth()-23}) {
            const auto wood=juce::Rectangle<float>(x,1,23,r.getHeight()-2);
            juce::ColourGradient finish(juce::Colour(0xff140f11),x,0,juce::Colour(0xff68452e),x+23,0,false);
            finish.addColour(.16,juce::Colour(0xff4f3228));finish.addColour(.75,juce::Colour(0xff281c1b));
            g.setGradientFill(finish);g.fillRoundedRectangle(wood,4);
            juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(wood.toNearestInt());
            // Long, irregular longitudinal pores, rather than evenly spaced stripes.
            for(int i=0;i<36;++i) {
                juce::Path pore;const float base=x+float(i)*.71f;
                for(int y=0;y<int(r.getHeight());y+=8) {
                    const float px=base+.55f*std::sin(float(y)*.021f+float(i)*1.7f)
                        +.3f*std::sin(float(y)*.074f+float(i)*.8f);
                    if(y==0)pore.startNewSubPath(px,0);else pore.lineTo(px,float(y));
                }
                g.setColour(juce::Colour(i%3?0x38200d05:0x327d4b28));
                g.strokePath(pore,juce::PathStrokeType(i%4?.5f:1.1f));
            }
            texture(g,wood,.13f);
        }
        auto face=r.reduced(22,4);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4c4b43),0,0,juce::Colour(0xff151916),0,r.getBottom(),false));
        g.fillRoundedRectangle(face,4);
        face=face.reduced(2);
        g.setColour(juce::Colour(0xff111219));g.fillRoundedRectangle(face,3);
        texture(g,face);
        auto header=juce::Rectangle<float>(25,8,r.getWidth()-50,68);
        cyanMetal(g,header);
        g.setColour(juce::Colour(0xff68818e));g.drawHorizontalLine(9,28,r.getWidth()-28);
        g.setColour(juce::Colour(0xff100e0b));g.drawHorizontalLine(80,25,r.getWidth()-25);
        g.setColour(juce::Colour(0xff33434d));g.drawHorizontalLine(81,25,r.getWidth()-25);
        for(const float x:{32.0f,r.getWidth()-33})for(const float y:{18.0f,r.getHeight()-18})screw(g,x,y);
        // Folded steel rail behind the mode switches.
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff29424b),0,84,juce::Colour(0xff18272f),0,114,false));
        g.fillRect(25,84,area.getWidth()-50,30);texture(g,{25,84,r.getWidth()-50,30});
        g.setColour(juce::Colour(0xff090c09));g.drawHorizontalLine(114,25,r.getWidth()-25);
    }

    void drawRotarySlider(juce::Graphics& g,int x,int y,int width,int height,float pos,float start,float end,juce::Slider& slider) override {
        const auto bounds=juce::Rectangle<float>(float(x),float(y),float(width),float(height));const auto c=bounds.getCentre();
        const float r=infinityui::rotaryRadius;if(bounds.getWidth()<20||bounds.getHeight()<20)return;
        juce::Graphics::ScopedSaveState save(g);const float alpha=slider.isEnabled()?1.0f:.32f;g.setOpacity(alpha);
        const auto radial=[c](float a,float radius){return c.getPointOnCircumference(radius,a);};const float angle=start+pos*(end-start);
        for(int i=0;i<=12;++i){const float a=start+(end-start)*float(i)/12;const auto a1=radial(a,r*1.06f),a2=radial(a,r*(i%3?1.12f:1.17f));g.setColour(juce::Colour(i%3?0xff3c4853:0xff6c7e8b));g.drawLine({a1,a2},i%3?.45f:.7f);}
        for(int i=4;i>0;--i){g.setColour(juce::Colours::black.withAlpha(.045f));g.fillEllipse(juce::Rectangle<float>(r*2.04f+i*.7f,r*2.04f+i*.7f).withCentre(c.translated(.4f,1.5f+i*.28f)));}
        const auto socket=juce::Rectangle<float>(r*2.04f,r*2.04f).withCentre(c);g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0a0c11),socket.getX(),socket.getY(),juce::Colour(0xff59616d),socket.getRight(),socket.getBottom(),false));g.fillEllipse(socket);g.setColour(juce::Colour(0xff111018));g.fillEllipse(socket.reduced(.8f));
        drawKnob(g,c,r,alpha);
        juce::Path track;track.addCentredArc(c.x,c.y,r*.99f,r*.99f,0,start,end,true);g.setColour(juce::Colour(0xff151823));g.strokePath(track,juce::PathStrokeType(1.4f));
        if(pos>.001f){juce::Path arc;arc.addCentredArc(c.x,c.y,r*.99f,r*.99f,0,start,angle,true);const bool focus=slider.isMouseOverOrDragging();g.setColour(focus?activeLight().withAlpha(.85f):juce::Colour(0xff829eae).withAlpha(.62f));g.strokePath(arc,juce::PathStrokeType(focus?1.45f:1.0f));}
        const auto& props=slider.getProperties();if(props.contains("modDepth")){const float last=start+juce::jlimit(0.0f,1.0f,props.contains("modEnd")?float(double(props["modEnd"])):pos+float(double(props["modDepth"]))*.5f)*(end-start);juce::Path arc;arc.addCentredArc(c.x,c.y,r*1.13f,r*1.13f,0,std::min(start+(props.contains("modStart")?float(double(props["modStart"])):pos)*(end-start),last),std::max(start+(props.contains("modStart")?float(double(props["modStart"])):pos)*(end-start),last),true);g.setColour(juce::Colour(juce::uint32(juce::int64(props["modColour"]))));g.strokePath(arc,juce::PathStrokeType(2));const auto handle=radial(-juce::MathConstants<float>::pi*.25f,r*1.13f);g.setColour(juce::Colour(0xff100a19));g.fillEllipse(handle.x-3.5f,handle.y-3.5f,7,7);g.setColour(juce::Colour(juce::uint32(juce::int64(props["modColour"]))));g.drawEllipse(handle.x-2.8f,handle.y-2.8f,5.6f,5.6f,1.1f);}
        const auto p1=radial(angle,r*.28f),p2=radial(angle,r*.66f);g.setColour(juce::Colour(0xaa14081e));g.drawLine({p1.translated(.5f,.7f),p2.translated(.5f,.7f)},2.2f);g.setColour(juce::Colour(slider.isMouseOverOrDragging()?0xff90f5ff:0xffe4edf2));g.drawLine({p1,p2},1.3f);

    }

    juce::Slider::SliderLayout getSliderLayout(juce::Slider& slider) override {
        if(slider.getName()=="Pitch Wheel"){
            juce::Slider::SliderLayout layout;
            layout.sliderBounds=slider.getLocalBounds().reduced(6,3);
            return layout;
        }
        return juce::LookAndFeel_V4::getSliderLayout(slider);
    }

    void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float minimum,float maximum,
        juce::Slider::SliderStyle style,juce::Slider& slider) override {
        const bool vertical=style==juce::Slider::LinearVertical;
        if(style!=juce::Slider::LinearHorizontal&&!vertical) {
            LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,minimum,maximum,style,slider);return;
        }
        if(vertical&&slider.getName()=="Pitch Wheel"){
            auto r=juce::Rectangle<float>(float(x+w/2-18),float(y),36,float(h));g.setColour(juce::Colour(0xff09070e));g.fillRoundedRectangle(r.expanded(3,1),4);juce::ColourGradient drum(juce::Colour(0xff173e4b),r.getX(),r.getY(),juce::Colour(0xff173e4b),r.getX(),r.getBottom(),false);drum.addColour(.5,juce::Colour(0xffa4e3ed));g.setGradientFill(drum);g.fillRoundedRectangle(r,4);g.setColour(juce::Colour(0xff11313d));for(int line=0;line<13;++line){const float yy=r.getY()+2+(r.getHeight()-4)*line/12;g.drawHorizontalLine(int(yy),r.getX()+2,r.getRight()-2);}g.setColour(juce::Colour(0xff16edff));g.fillRoundedRectangle(r.getX()+2,juce::jlimit(r.getY(),r.getBottom()-3,pos-1.5f),r.getWidth()-4,3,1);g.setColour(juce::Colour(0xff79dbe9));g.drawRoundedRectangle(r,4,1);return;
        }
        const float cx=float(x)+float(w)*.5f,cy=float(y)+float(h)*.5f;
        for(int i=0;i<=10;++i) {
            const float t=float(i)/10;
            g.setColour(juce::Colour(i%5?0xff465562:0xff8da1ae));
            if(vertical) {
                const float yy=float(y+h)-float(h)*t;
                g.drawHorizontalLine(int(yy),cx-11,cx-5);g.drawHorizontalLine(int(yy),cx+5,cx+11);
            } else {
                const float xx=float(x)+float(w)*t;
                g.drawVerticalLine(int(xx),cy+5,cy+(i%5?7.0f:9.0f));
            }
        }
        auto slot=vertical?juce::Rectangle<float>(cx-2.5f,float(y)-1,5,float(h)+2)
            :juce::Rectangle<float>(float(x)-1,cy-2.5f,float(w)+2,5);
        g.setColour(juce::Colour(0xff080f15));g.fillRoundedRectangle(slot,2.5f);
        g.setColour(juce::Colour(0xff3e5362));g.drawRoundedRectangle(slot,2.5f,.6f);
        auto cap=vertical?juce::Rectangle<float>(24,12).withCentre({cx,pos})
            :juce::Rectangle<float>(12,21).withCentre({pos,cy});
        g.setColour(juce::Colour(0x88000000));g.fillRoundedRectangle(cap.expanded(1).translated(1,2),2);
        juce::ColourGradient plastic(juce::Colour(0xff7a8d9c),0,cap.getY(),juce::Colour(0xff18232d),0,cap.getBottom(),false);
        plastic.addColour(.45,juce::Colour(0xff405563));plastic.addColour(.52,juce::Colour(0xff253844));
        g.setGradientFill(plastic);g.fillRoundedRectangle(cap,1.8f);
        g.setColour(juce::Colour(0xff0c1720));g.drawRoundedRectangle(cap,1.8f,.8f);
        g.setColour(juce::Colour(0xff16edff));
        if(vertical)g.fillRect(cap.reduced(3,0).withY(pos-.8f).withHeight(1.6f));
        else g.fillRect(cap.reduced(0,3).withX(pos-.8f).withWidth(1.6f));
    }

    static void switchBody(juce::Graphics& g,juce::Rectangle<float> r,bool down,bool lit=false) {
        g.setColour(juce::Colour(0x90000000));g.fillRoundedRectangle(r.translated(.6f,1.6f),3);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff73777c),r.getX(),r.getY(),juce::Colour(0xff101113),r.getRight(),r.getBottom(),false));g.fillRoundedRectangle(r,3);
        auto face=r.reduced(1.2f);if(down)face=face.translated(.2f,.65f);
        juce::ColourGradient finish(juce::Colour(down?0xff222427:lit?0xff3e454b:0xff414449),face.getX(),face.getY(),juce::Colour(0xff1d1f22),face.getRight(),face.getBottom(),false);finish.addColour(.22,juce::Colour(down?0xff272a2e:0xff36393e));finish.addColour(.78,juce::Colour(0xff292c30));g.setGradientFill(finish);g.fillRoundedRectangle(face,2);
        texture(g,face,.055f);g.setColour(juce::Colour(lit?0xff81ddec:0xff8b9096).withAlpha(down?.2f:.55f));g.drawHorizontalLine(int(face.getY()),face.getX()+2,face.getRight()-2);g.setColour(juce::Colour(0xb0050208));g.drawHorizontalLine(int(face.getBottom()-1),face.getX()+1,face.getRight()-1);
    }

    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool hover,bool down) override {
        const bool lit=b.getToggleState();switchBody(g,b.getLocalBounds().toFloat(),down,lit);
        if(lit) {
            g.setColour(juce::Colour(0x4455d5eb));g.fillRoundedRectangle(4,float(b.getHeight()-5),float(b.getWidth()-8),3,1);
            g.setColour(juce::Colour(0xff16edff));g.fillRoundedRectangle(5,float(b.getHeight()-4),float(b.getWidth()-10),1.5f,.7f);
        } else if(hover) {g.setColour(juce::Colour(0x0cfff3d0));g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(2),2);}
    }

    void drawToggleButton(juce::Graphics& g,juce::ToggleButton& b,bool hover,bool down) override {
        const float cy=float(b.getHeight())*.5f;
        switchBody(g,{1,cy-6,19,12},down);
        const float xx=b.getToggleState()?12.0f:3.0f;
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffafbec6),xx,cy-4,juce::Colour(0xff202e37),xx,cy+4,false));
        g.fillRoundedRectangle(xx,cy-4,6,8,1);
        const bool compact=b.getWidth()<70;const auto lamp=juce::Rectangle<float>(3,3).withCentre({compact?20.0f:25.0f,cy});
        if(b.getToggleState()){for(int halo=4;halo>0;--halo){g.setColour(juce::Colour(0xff16edff).withAlpha(.035f*float(5-halo)));g.fillEllipse(lamp.expanded(float(halo)));}}
        g.setColour(juce::Colour(b.getToggleState()?0xff16edff:0xff223943));g.fillEllipse(lamp);if(b.getToggleState()){g.setColour(juce::Colour(0xffeffffb));g.fillEllipse(lamp.reduced(.8f).translated(-.25f,-.25f));}
        g.setColour(juce::Colour(hover?0xffedf9ff:0xffb8c7d1));g.setFont(juce::Font(juce::FontOptions(compact?9.5f:11.0f)));
        const int textX=compact?23:31;g.drawText(b.getButtonText(),textX,0,b.getWidth()-textX,b.getHeight(),juce::Justification::centredLeft,true);
    }

    void drawComboBox(juce::Graphics& g,int w,int h,bool down,int,int,int,int,juce::ComboBox& box) override {
        auto r=box.getLocalBounds().toFloat().reduced(.5f);
        const bool program=box.getTextWhenNothingSelected()=="Select a sound";
        g.setColour(juce::Colour(0xff141618));g.fillRoundedRectangle(r,program?4.0f:2.0f);
        g.setColour(juce::Colour(program?0xff90959b:0xff646a71));g.drawRoundedRectangle(r,program?4.0f:2.0f,.75f);
        r=r.reduced(1.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(down?0xff10160f:0xff2c2f33),0,r.getY(),juce::Colour(0xff191b1e),0,r.getBottom(),false));
        g.fillRoundedRectangle(r,2);
        juce::Path chevron;chevron.startNewSubPath(float(w)-17,float(h)*.5f-1.5f);
        chevron.lineTo(float(w)-13,float(h)*.5f+2);chevron.lineTo(float(w)-9,float(h)*.5f-1.5f);
        g.setColour(juce::Colour(0xff9eafbc));g.strokePath(chevron,juce::PathStrokeType(1));
    }

    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox& box,juce::Label& label) override {if(auto* host=popupHostFor(&box))host->dismissPopupsFor(&box);return juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu(box,label);}
    juce::Font getComboBoxFont(juce::ComboBox& box) override {return juce::Font(juce::FontOptions(box.getWidth()<60?10.0f:12.0f));}
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label)override{label.setBounds(3,1,juce::jmax(1,box.getWidth()-24),box.getHeight()-2);label.setFont(getComboBoxFont(box));}
    juce::Font getTextButtonFont(juce::TextButton&,int h) override {return juce::Font(juce::FontOptions(juce::jmin(11.5f,float(h)*.45f),juce::Font::bold));}

    juce::Label* createSliderTextBox(juce::Slider& slider) override {
        auto* label=LookAndFeel_V4::createSliderTextBox(slider);
        label->setColour(juce::Label::outlineColourId,juce::Colours::transparentBlack);
        label->setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);
        label->setColour(juce::Label::textColourId,juce::Colour(0xffdce4eb));
        label->setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff101a23));
        label->setColour(juce::TextEditor::outlineColourId,juce::Colour(0xff45b8ce));
        label->setFont(juce::Font(juce::FontOptions(11.0f)));
        return label;
    }

void drawTooltip(juce::Graphics& g,const juce::String& text,int width,int height) override {
        const auto r=juce::Rectangle<float>(0,0,float(width),float(height)).reduced(.5f);
        g.setColour(juce::Colour(0xff111c25));g.fillRoundedRectangle(r,4);g.setColour(juce::Colour(0xff436270));g.drawRoundedRectangle(r,4,.8f);
        juce::AttributedString copy;copy.setColour(juce::Colour(0xffdeebf3));copy.setFont(juce::Font(juce::FontOptions(12)));copy.append(text);juce::TextLayout layout;layout.createLayout(copy,float(width-16));layout.draw(g,r.reduced(8,5));
    }
    void drawScrollbar(juce::Graphics& g,juce::ScrollBar& bar,int x,int y,int width,int height,bool vertical,int thumbStart,int thumbSize,bool hover,bool dragging) override {
        auto track=juce::Rectangle<float>(float(x),float(y),float(width),float(height));
        g.setColour(juce::Colour(0xff0c1218));g.fillRoundedRectangle(track,3);
        auto thumb=vertical?juce::Rectangle<float>(float(x+2),float(thumbStart),float(width-4),float(thumbSize)):juce::Rectangle<float>(float(thumbStart),float(y+2),float(thumbSize),float(height-4));
        g.setColour(hover||dragging?activeLight().withAlpha(.7f):juce::Colour(0xff4d6c7b));g.fillRoundedRectangle(thumb,3);
    }
private:
    static void drawKnob(juce::Graphics&,juce::Point<float>,float,float);
    static const juce::Image& grain();
};

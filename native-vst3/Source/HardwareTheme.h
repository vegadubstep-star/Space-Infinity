#pragma once
#include "PopupScope.h"
#include "ControlGeometry.h"
#include "VisualStyle.h"
#include <cmath>

// One lighting/material system for every native page, module and popup.
// Static grain/typefaces are cached; these routines never touch the audio thread.
class HardwareTheme : public juce::LookAndFeel_V4 {
public:
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font&) override;
    HardwareTheme(){
        const auto ink=instrument::colour(instrument::text),dark=instrument::colour(instrument::well);
        for(int id:std::array<int,5>{juce::Label::textColourId,juce::Slider::textBoxTextColourId,juce::PopupMenu::textColourId,juce::TextButton::textColourOffId,juce::TextEditor::textColourId})setColour(id,ink);
        setColour(juce::Slider::textBoxBackgroundColourId,dark);setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        setColour(juce::ComboBox::textColourId,activeLight());setColour(juce::ComboBox::backgroundColourId,dark);setColour(juce::ComboBox::outlineColourId,instrument::colour(instrument::edge));
        setColour(juce::PopupMenu::backgroundColourId,instrument::colour(instrument::panel));setColour(juce::PopupMenu::highlightedBackgroundColourId,juce::Colour(0xff2b3e48));
        setColour(juce::TextEditor::highlightColourId,activeLight().withAlpha(.27f));setColour(juce::TextEditor::highlightedTextColourId,juce::Colour(0xffebf4ff));
        setColour(juce::CaretComponent::caretColourId,activeLight());
        setColour(juce::TextButton::textColourOnId,activeLight());setColour(juce::TextEditor::backgroundColourId,dark);setColour(juce::TextEditor::outlineColourId,instrument::colour(instrument::edge));setColour(juce::TextEditor::focusedOutlineColourId,activeLight());
        setColour(juce::ListBox::backgroundColourId,dark);setColour(juce::ListBox::outlineColourId,instrument::colour(instrument::edge));
        setColour(juce::TooltipWindow::backgroundColourId,juce::Colour(0xff151b22));setColour(juce::TooltipWindow::textColourId,juce::Colour(0xffedf5ff));setColour(juce::TooltipWindow::outlineColourId,juce::Colour(0xff73899c));
    }
    static juce::Colour activeLight(){return instrument::colour(instrument::pink);}
    static void signalGradient(juce::Graphics& g,juce::Rectangle<float> r,float alpha=1){
        juce::ColourGradient light(activeLight().withAlpha(alpha),r.getX(),r.getY(),instrument::colour(instrument::blush).withAlpha(alpha),r.getRight(),r.getBottom(),false);light.addColour(.56,juce::Colour(0xff9edcff).withAlpha(alpha));g.setGradientFill(light);
    }
    static void signalTrace(juce::Graphics& g,const juce::Path& path,juce::Rectangle<float> r,float width=1.8f){
        g.setColour(activeLight().withAlpha(.12f));g.strokePath(path,juce::PathStrokeType(width+3));signalGradient(g,r);g.strokePath(path,juce::PathStrokeType(width));
    }
    static void texture(juce::Graphics& g,juce::Rectangle<float> r,float alpha=.025f){
        SpaceStackFx::paintHardwareTexture(g,r,alpha);
    }
    static void screw(juce::Graphics& g,float x,float y,float radius=3.8f){
        auto r=juce::Rectangle<float>(radius*2,radius*2).withCentre({x,y});
        g.setColour(juce::Colour(0x95000000));g.fillEllipse(r.expanded(1).translated(0,1));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff62686e),r.getX(),r.getY(),juce::Colour(0xff14171b),r.getRight(),r.getBottom(),false));g.fillEllipse(r);
        g.setColour(juce::Colour(0xff0a0d10));g.drawEllipse(r,.7f);g.drawEllipse(r.reduced(1.1f),.45f);g.drawLine(x-radius*.55f,y+radius*.3f,x+radius*.55f,y-radius*.3f,1.2f);
        g.setColour(juce::Colour(0x346c747b));g.drawLine(x-radius*.5f,y+radius*.3f+.7f,x+radius*.5f,y-radius*.3f+.7f,.5f);
    }
    static void panelMetal(juce::Graphics& g,juce::Rectangle<float> r,float radius=1.5f,int variant=0){
        juce::ignoreUnused(radius,variant);SpaceStackFx::paintHardwarePanel(g,r);
    }
    static void cyanMetal(juce::Graphics& g,juce::Rectangle<float> r,float radius=1.5f){
        panelMetal(g,r,radius);g.setColour(activeLight().withAlpha(.1f));g.drawHorizontalLine(int(r.getY()+1),r.getX()+2,r.getRight()-2);
    }
    static void module(juce::Graphics& g,juce::Rectangle<float> r,bool=false,int variant=0){
        g.setColour(juce::Colour(0x26000000));g.fillRoundedRectangle(r.expanded(1).translated(0,2.5f),2);g.setColour(juce::Colour(0x85000000));g.fillRoundedRectangle(r.translated(0,1.5f),2);g.setColour(instrument::colour(instrument::well));g.fillRoundedRectangle(r,2);panelMetal(g,r.reduced(1),1.5f,variant);
        if(r.getHeight()>55){g.setColour(juce::Colour(0x35000000));g.drawHorizontalLine(int(r.getY()+29),r.getX()+2,r.getRight()-2);g.setColour(juce::Colour(0x18575e66));g.drawHorizontalLine(int(r.getY()+30),r.getX()+2,r.getRight()-2);}
    }
    static void logoRecess(juce::Graphics& g,juce::Rectangle<float> r){
        g.setColour(juce::Colour(0xff0c0e11));g.fillRoundedRectangle(r.expanded(.7f),1.5f);panelMetal(g,r,1.5f);
        g.setColour(juce::Colour(0xff464b51));g.drawHorizontalLine(int(r.getBottom()),r.getX()+1,r.getRight()-1);g.setColour(juce::Colour(0x90070708));g.drawRoundedRectangle(r.reduced(1.5f),1,.8f);g.setColour(activeLight().withAlpha(.12f));g.drawHorizontalLine(int(r.getY()+2),r.getX()+3,r.getRight()-3);
    }
    static void display(juce::Graphics& g,juce::Rectangle<float> r){
        SpaceStackFx::paintHardwareDisplay(g,r);
    }
    static void chassis(juce::Graphics& g,juce::Rectangle<int> area){
        const auto r=area.toFloat();g.setGradientFill(juce::ColourGradient(juce::Colour(0xff232629),0,0,instrument::colour(instrument::chassis),r.getWidth()*.7f,r.getHeight(),false));g.fillRect(r);
        // Rack cheeks are black anodised aluminium, with fixed top-left lighting.
        for(float x:{0.f,r.getWidth()-23})SpaceStackFx::paintHardwareCarbon(g,{x,0,23,r.getHeight()});
        const auto face=r.reduced(23,4);g.setColour(juce::Colour(0xff353a40));g.fillRoundedRectangle(face,2);g.setColour(instrument::colour(instrument::chassis));g.fillRoundedRectangle(face.reduced(1),1.5f);texture(g,face,.018f);
        panelMetal(g,{25,8,r.getWidth()-50,68});
        panelMetal(g,{25,84,r.getWidth()-50,30});
        g.setGradientFill(juce::ColourGradient(activeLight().withAlpha(.0f),25,0,activeLight().withAlpha(.22f),r.getWidth()*.5f,0,false));g.fillRect(27.f,77.f,r.getWidth()-54,1.f);

    }
    void drawRotarySlider(juce::Graphics& g,int x,int y,int width,int height,float pos,float start,float end,juce::Slider& slider) override {
        auto b=juce::Rectangle<float>(float(x),float(y),float(width),float(height));if(width<20||height<20)return;
        const auto c=b.getCentre();const float r=instrument::knobRadius(slider,b.getWidth(),b.getHeight()),angle=start+pos*(end-start),alpha=slider.isEnabled()?1.f:.32f;
        juce::Graphics::ScopedSaveState save(g);g.beginTransparencyLayer(alpha);
        const auto radial=[c](float a,float radius){return c.getPointOnCircumference(radius,a);};
        // Use the standalone's actual metal/grip/reflection renderer. The
        // existing modulation ring geometry and hit targets remain intact.
        const int d=juce::roundToInt(r/.353f);
        spaceStackSkin->drawRotarySlider(g,juce::roundToInt(c.x-d*.5f),juce::roundToInt(c.y-d*.5f),d,d,pos,start,end,slider);
        if(slider.hasKeyboardFocus(false)){
            g.setColour(activeLight().withAlpha(.65f));
            g.drawRoundedRectangle(b.reduced(1),3,.8f);
        }
        const auto& props=slider.getProperties();if(props.contains("modDepth")){
            const float first=start+float(props.contains("modStart")?double(props["modStart"]):pos)*(end-start);
            const float last=start+juce::jlimit(0.f,1.f,props.contains("modEnd")?float(double(props["modEnd"])):pos+float(double(props["modDepth"])*.5))*(end-start);
            juce::Path arc;arc.addCentredArc(c.x,c.y,r*1.13f,r*1.13f,0,std::min(first,last),std::max(first,last),true);g.setColour(juce::Colour(juce::uint32(juce::int64(props["modColour"]))));g.strokePath(arc,juce::PathStrokeType(1.7f));
            const auto handle=radial(-juce::MathConstants<float>::pi*.25f,r*1.13f);g.setColour(activeLight().withAlpha(.1f));g.fillEllipse(handle.x-5,handle.y-5,10,10);g.setColour(juce::Colour(0xff111214));g.fillEllipse(handle.x-3.5f,handle.y-3.5f,7,7);g.setColour(instrument::colour(instrument::blush));g.drawEllipse(handle.x-2.8f,handle.y-2.8f,5.6f,5.6f,1.f);
        }
        g.endTransparencyLayer();
    }
    juce::Slider::SliderLayout getSliderLayout(juce::Slider& slider) override {
        if(slider.getName()=="Pitch Wheel"){juce::Slider::SliderLayout layout;layout.sliderBounds=slider.getLocalBounds().reduced(6,3);return layout;}
        return juce::LookAndFeel_V4::getSliderLayout(slider);
    }
    void drawLinearSlider(juce::Graphics& g,int x,int y,int width,int height,float pos,float minimum,float maximum,juce::Slider::SliderStyle style,juce::Slider& slider) override {
        const bool vertical=style==juce::Slider::LinearVertical;
        if(style!=juce::Slider::LinearHorizontal&&!vertical){spaceStackSkin->drawLinearSlider(g,x,y,width,height,pos,minimum,maximum,style,slider);return;}
        if(vertical&&slider.getName()=="Pitch Wheel"){
            auto r=juce::Rectangle<float>(float(x+width/2-18),float(y),36,float(height));display(g,r.expanded(2,0));
            juce::ColourGradient rubber(juce::Colour(0xff151a20),r.getX(),r.getY(),juce::Colour(0xff151a20),r.getX(),r.getBottom(),false);rubber.addColour(.48,juce::Colour(0xff59636e));rubber.addColour(.55,juce::Colour(0xff3b4652));g.setGradientFill(rubber);g.fillRoundedRectangle(r,2);
            for(int line=0;line<13;++line){const auto yy=r.getY()+2+(r.getHeight()-4)*line/12;g.setColour(juce::Colour(0xff0e1217));g.drawHorizontalLine(int(yy),r.getX()+2,r.getRight()-2);}
            const auto marker=juce::Rectangle<float>(r.getX()+2,juce::jlimit(r.getY(),r.getBottom()-2,pos-1),r.getWidth()-4,2.f);g.setColour(activeLight().withAlpha(.16f));g.fillRect(marker.expanded(0,2));signalGradient(g,marker);g.fillRect(marker);return;
        }
        spaceStackSkin->drawLinearSlider(g,x,y,width,height,pos,minimum,maximum,style,slider);
    }

    static void switchBody(juce::Graphics& g,juce::Rectangle<float> r,bool down,bool lit=false){
        g.setColour(juce::Colour(0xff090c10));g.fillRoundedRectangle(r,1.5f);auto face=r.reduced(1.f).translated(0,down?.5f:0);
        g.setGradientFill(juce::ColourGradient(juce::Colour(down?0xff1a1e23:0xff363c44),face.getX(),face.getY(),juce::Colour(0xff191e25),face.getX(),face.getBottom(),false));g.fillRoundedRectangle(face,1.f);
        g.setColour(juce::Colour(lit?0xff397798:0xff625b68).withAlpha(down?.35f:.7f));g.drawHorizontalLine(int(face.getY()),face.getX()+1,face.getRight()-1);g.setColour(juce::Colour(0xff101419));g.drawHorizontalLine(int(face.getBottom()),face.getX(),face.getRight());
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down) override {
        spaceStackSkin->drawButtonBackground(g,button,juce::Colours::transparentBlack,hover,down);
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool hover,bool down)override{spaceStackSkin->drawButtonText(g,button,hover,down);}
    void drawToggleButton(juce::Graphics& g,juce::ToggleButton& button,bool hover,bool down) override {
        const float cy=button.getHeight()*.5f;switchBody(g,{1,cy-5.5f,18,11},down);const bool lit=button.getToggleState();const float xx=lit?11.f:3.f;
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff8c969f),xx,cy-3,juce::Colour(0xff36434f),xx,cy+3,false));g.fillRect(xx,cy-3,5.f,6.f);
        const bool compact=button.getWidth()<70;const auto lamp=juce::Rectangle<float>(2.5f,2.5f).withCentre({compact?20.f:25.f,cy});
        g.setColour(juce::Colour(0xff090a0b));g.fillEllipse(lamp.expanded(.8f));if(lit){g.setColour(activeLight().withAlpha(.09f));g.fillEllipse(lamp.expanded(3));g.setColour(activeLight().withAlpha(.23f));g.fillEllipse(lamp.expanded(1.4f));}g.setColour(lit?activeLight():juce::Colour(0xff343e44));g.fillEllipse(lamp);if(lit){g.setColour(juce::Colour(0xffe8f3ff));g.fillEllipse(lamp.reduced(.65f).translated(-.25f,-.25f));}
        g.setFont(instrument::body(compact?10.f:11.5f));g.setColour(instrument::colour(hover?instrument::text:instrument::secondary));const int textX=compact?23:31;g.drawText(button.getButtonText(),textX,0,button.getWidth()-textX,button.getHeight(),juce::Justification::centredLeft,true);
    }
    void drawComboBox(juce::Graphics& g,int width,int height,bool down,int,int,int,int,juce::ComboBox& box) override {
        spaceStackSkin->drawComboBox(g,width,height,down,0,0,0,0,box);
    }
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox& box,juce::Label& label) override {
        auto* host=popupHostFor(&box);
        if(host)host->dismissPopupsFor(&box);
        auto options=juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu(box,label);
        if(auto* owner=dynamic_cast<juce::Component*>(host))return options.withParentComponent(owner);
        return options;
    }
    juce::Font getComboBoxFont(juce::ComboBox& box) override {return instrument::digital(box.getWidth()<80?9.f:11.f);}
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label) override {label.setBounds(6,1,juce::jmax(1,box.getWidth()-27),box.getHeight()-2);label.setFont(getComboBoxFont(box));}
    juce::Font getLabelFont(juce::Label& label) override {if(auto* box=dynamic_cast<juce::ComboBox*>(label.getParentComponent()))return getComboBoxFont(*box);return label.getFont().isBold()?instrument::heading(label.getFont().getHeight()):instrument::body(label.getFont().getHeight());}
    juce::Font getPopupMenuFont() override {return instrument::body(13);}
    void drawTabButton(juce::TabBarButton& button,juce::Graphics& g,bool hover,bool down) override {drawButtonBackground(g,button,juce::Colours::transparentBlack,hover,down);g.setFont(instrument::heading(12));g.setColour(button.getToggleState()?activeLight():instrument::colour(instrument::text));g.drawText(button.getButtonText(),button.getLocalBounds().reduced(5),juce::Justification::centred);}
    juce::Font getTextButtonFont(juce::TextButton&,int height) override {return instrument::heading(juce::jmin(12.f,height*.48f));}
    juce::Label* createSliderTextBox(juce::Slider& slider) override {
        auto* label=spaceStackSkin->createSliderTextBox(slider);label->setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);label->setColour(juce::Label::outlineColourId,juce::Colours::transparentBlack);label->setColour(juce::Label::textColourId,juce::Colour(0xffedf3fa));return label;
    }
    void drawLabel(juce::Graphics& g,juce::Label& label) override {
        if(dynamic_cast<juce::Slider*>(label.getParentComponent())){
            if(label.isBeingEdited())return;
            g.setColour(juce::Colour(0xffedf3fa).withAlpha(label.isEnabled()?1.f:.38f));g.setFont(instrument::digital(juce::jmin(14.f,label.getHeight()*.78f)));g.drawFittedText(label.getText(),label.getLocalBounds().reduced(2,0),juce::Justification::centred,1,.75f);return;
        }
        LookAndFeel_V4::drawLabel(g,label);
    }
    void drawTooltip(juce::Graphics& g,const juce::String& text,int width,int height) override {
        const auto r=juce::Rectangle<float>(0,0,float(width),float(height)).reduced(.5f);g.setColour(instrument::colour(instrument::well));g.fillRoundedRectangle(r,2);g.setColour(instrument::colour(instrument::edge));g.drawRoundedRectangle(r,2,.8f);
        // Explicit Graphics text colour also works on Windows' native text
        // renderer, which can ignore a TextLayout run's colour in tooltips.
        g.setColour(juce::Colour(0xffedf5ff));g.setFont(instrument::body(13));g.drawFittedText(text,r.reduced(8,5).toNearestInt(),juce::Justification::centredLeft,juce::jmax(1,(height-10)/16),.95f);
    }
    void drawScrollbar(juce::Graphics& g,juce::ScrollBar&,int x,int y,int width,int height,bool vertical,int thumbStart,int thumbSize,bool hover,bool dragging) override {
        g.setColour(instrument::colour(instrument::well));g.fillRect(x,y,width,height);auto thumb=vertical?juce::Rectangle<float>(float(x+2),float(thumbStart),float(width-4),float(thumbSize)):juce::Rectangle<float>(float(thumbStart),float(y+2),float(thumbSize),float(height-4));g.setColour(hover||dragging?activeLight():juce::Colour(0xff596069));g.fillRoundedRectangle(thumb,1);
    }
private:
    std::unique_ptr<juce::LookAndFeel_V4> spaceStackSkin=SpaceStackFx::createHardwareSkin();
    static float switchActivity(juce::Button& button,bool active){
        auto& props=button.getProperties();const float target=active?1.f:0.f,current=float(double(props.getWithDefault("hardwareHover",0.0))),next=current+(target-current)*.35f;
        props.set("hardwareHover",double(std::abs(next-target)<.015f?target:next));
        if(std::abs(next-target)>.015f&&!bool(props["hardwareHoverPending"])){
            props.set("hardwareHoverPending",true);juce::Component::SafePointer<juce::Button> safe(&button);
            juce::Timer::callAfterDelay(16,[safe]{if(safe!=nullptr){safe->getProperties().set("hardwareHoverPending",false);if(safe->isShowing())safe->repaint();}});
        }
        return next;
    }
    static void drawKnob(juce::Graphics&,juce::Point<float>,float,bool);
    static const juce::Image& grain();
};

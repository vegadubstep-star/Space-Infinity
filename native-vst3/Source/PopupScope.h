#pragma once
#include <JuceHeader.h>
#include "InstrumentFonts.h"
struct PopupHost {
    virtual ~PopupHost()=default;
    virtual void dismissPopupsFor(juce::Component*)=0;
};
// The editor owns popup geometry; nested module hosts only help dismiss them.
inline PopupHost* popupHostFor(juce::Component* c){PopupHost* owner=nullptr;for(;c;c=c->getParentComponent())if(auto* host=dynamic_cast<PopupHost*>(c))owner=host;return owner;}

// An opaque, bounded surface prevents parent-page controls showing through a
// callout, and keeps large editors scrollable inside small host windows.
class PopupSurface final : public juce::Component {
    std::unique_ptr<juce::Component> body;juce::Viewport view;
    juce::Label title;juce::TextButton close{"CLOSE"};
public:
    PopupSurface(std::unique_ptr<juce::Component> content,int maxWidth,int maxHeight,std::function<void()> dismiss,juce::String panelTitle={}):body(std::move(content)){
        setName("Control panel surface");setOpaque(true);
        title.setText(panelTitle.isNotEmpty()?panelTitle:body->getName().isNotEmpty()?body->getName():"CONTROLS",juce::dontSendNotification);
        title.setFont(instrumentfonts::font(12,.065f,true));title.setColour(juce::Label::textColourId,juce::Colour(0xffe8edf1));addAndMakeVisible(title);addAndMakeVisible(close);close.setName("Close control panel");close.onClick=std::move(dismiss);
        addAndMakeVisible(view);view.setViewedComponent(body.get(),false);view.setScrollBarsShown(true,true);view.setScrollBarThickness(10);
        fitWithin(maxWidth,maxHeight);
    }
    juce::String panelName()const{return title.getText();}
    void fitWithin(int maxWidth,int maxHeight){
        // Leave room for the header, padding and a possible scrollbar.
        setSize(juce::jmin(body->getWidth()+28,juce::jmax(240,maxWidth)),
                juce::jmin(body->getHeight()+50,juce::jmax(180,maxHeight)));
    }
    ~PopupSurface()override{view.setViewedComponent(nullptr,false);}
    void resized()override{auto area=getLocalBounds().reduced(8);auto heading=area.removeFromTop(28);close.setBounds(heading.removeFromRight(68));title.setBounds(heading);area.removeFromTop(6);view.setBounds(area);}
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff202429));g.setColour(juce::Colour(0xff4a525c));g.drawRect(getLocalBounds(),1);g.setColour(juce::Colour(0xff38414a));g.drawHorizontalLine(37,8,float(getWidth()-8));}
};

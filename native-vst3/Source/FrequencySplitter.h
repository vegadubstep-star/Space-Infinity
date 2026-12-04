#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"

// The same crossover editor is used in the rack and the dedicated gate page.
class FrequencySplitter final : public juce::Component, private juce::Timer {
    SpaceInfinityProcessor& p;
    std::array<juce::TextButton,4> bands;
    juce::Label low,high;
    int dragging=-1;
    float value(const char* id)const{return p.state.getRawParameterValue(id)->load();}
    juce::Rectangle<float> plot()const{return getLocalBounds().reduced(9).withTrimmedTop(29).withTrimmedBottom(39).toFloat();}
    float xFor(float hz)const{auto r=plot();return r.getX()+r.getWidth()*std::log(juce::jlimit(20.f,20000.f,hz)/20.f)/std::log(1000.f);}
    float hzFor(float x)const{auto r=plot();return 20*std::pow(1000.f,juce::jlimit(0.f,1.f,(x-r.getX())/juce::jmax(1.f,r.getWidth())));}
    static juce::String frequency(float hz){return hz>=1000?juce::String(hz/1000,2)+" kHz":juce::String(hz,0)+" Hz";}
    void commit(int index,float hz){auto* a=p.state.getParameter(index==0?"gateLow":"gateHigh");hz=index==0?juce::jmin(hz,value("gateHigh")/1.25f):juce::jmax(hz,value("gateLow")*1.25f);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(juce::jlimit(a->getNormalisableRange().start,a->getNormalisableRange().end,hz)));a->endChangeGesture();refresh();}
    void select(int i){auto* a=p.state.getParameter("gateSplit");a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(float(i)));a->endChangeGesture();refresh();}
    void refresh(){const int selected=int(value("gateSplit"));for(int i=0;i<4;++i)bands[size_t(i)].setToggleState(selected==i,juce::dontSendNotification);low.setEnabled(selected==1||selected==2);high.setEnabled(selected==2||selected==3);if(!low.isBeingEdited())low.setText("LOW: "+frequency(value("gateLow")),juce::dontSendNotification);if(!high.isBeingEdited())high.setText("HIGH: "+frequency(value("gateHigh")),juce::dontSendNotification);repaint();}
    void timerCallback()override{if(isShowing())refresh();}
public:
    explicit FrequencySplitter(SpaceInfinityProcessor& processor):p(processor){
        setName("Gate and sidechain frequency splitter");const char* labels[]{"FULL","BASS","MID","HIGH"};for(int i=0;i<4;++i){auto& b=bands[size_t(i)];b.setButtonText(labels[i]);b.setClickingTogglesState(false);b.onClick=[this,i]{select(i);};addAndMakeVisible(b);}
        for(int i=0;i<2;++i){auto& label=i==0?low:high;label.setEditable(false,true,false);label.setJustificationType(juce::Justification::centred);label.setColour(juce::Label::backgroundColourId,juce::Colour(0xff1f272b));label.setColour(juce::Label::textColourId,juce::Colour(0xffd3efff));label.setTooltip("Double-click to type Hz or kHz, or drag the frequency strip above.");label.onTextChange=[this,i]{auto text=(i==0?low:high).getText().fromLastOccurrenceOf(":",false,false).trim();if(text.isEmpty())text=(i==0?low:high).getText();const float hz=float(text.getDoubleValue()*(text.containsIgnoreCase("k")?1000:1));if(hz>0)commit(i,hz);else refresh();};addAndMakeVisible(label);}low.setName("Bass crossover");high.setName("Treble crossover");
        refresh();startTimerHz(15);
    }
    void resized()override{auto r=getLocalBounds().reduced(8);auto top=r.removeFromTop(25);for(int i=0;i<4;++i)bands[size_t(i)].setBounds(top.getX()+i*top.getWidth()/4,top.getY(),top.getWidth()/4-3,23);auto bottom=r.removeFromBottom(26);low.setBounds(bottom.removeFromLeft(bottom.getWidth()/2).reduced(1));high.setBounds(bottom.reduced(1));}
    void paint(juce::Graphics& g)override{const auto r=plot();const int band=int(value("gateSplit"));const float a=xFor(value("gateLow")),b=xFor(value("gateHigh"));g.setColour(juce::Colour(0xff151b1e));g.fillRoundedRectangle(r,4);const float left=band==0||band==1?r.getX():band==2?a:b,right=band==0||band==3?r.getRight():band==1?a:b;g.setColour(juce::Colour(0x3576ceff));g.fillRect(juce::Rectangle<float>(left,r.getY(),juce::jmax(0.f,right-left),r.getHeight()));
        g.setFont(instrument::body(10));for(float hz:{100.f,1000.f,10000.f}){g.setColour(juce::Colour(0xff3d464b));g.drawVerticalLine(int(xFor(hz)),r.getY(),r.getBottom());}
        for(int i=0;i<2;++i){const bool active=i==0?(band==1||band==2):(band==2||band==3);g.setColour(juce::Colour(active?0xff76ceff:0xff5b626b));const float x=i==0?a:b;g.drawLine(x,r.getY()+1,x,r.getBottom()-1,2);g.fillRoundedRectangle(x-4,r.getCentreY()-9,8,18,3);}
        g.setColour(juce::Colour(0xffd5e3eb));const char* descriptions[]{"Whole signal affected","Only bass affected — highs pass through","Only mids affected — bass and highs pass through","Only highs affected — bass passes through"};g.drawFittedText(descriptions[band],r.toNearestInt().reduced(12,1),juce::Justification::centred,2);
    }
    void mouseDown(const juce::MouseEvent& e)override{const int band=int(value("gateSplit"));if(band==0||!plot().expanded(5).contains(e.position))return;dragging=band==1?0:band==3?1:(std::abs(e.x-xFor(value("gateLow")))<std::abs(e.x-xFor(value("gateHigh")))?0:1);p.state.getParameter(dragging==0?"gateLow":"gateHigh")->beginChangeGesture();mouseDrag(e);}
    void mouseDrag(const juce::MouseEvent& e)override{if(dragging<0)return;auto* a=p.state.getParameter(dragging==0?"gateLow":"gateHigh");const float hz=dragging==0?juce::jmin(hzFor(e.position.x),value("gateHigh")/1.25f):juce::jmax(hzFor(e.position.x),value("gateLow")*1.25f);a->setValueNotifyingHost(a->convertTo0to1(juce::jlimit(a->getNormalisableRange().start,a->getNormalisableRange().end,hz)));refresh();}
    void mouseUp(const juce::MouseEvent&)override{if(dragging>=0)p.state.getParameter(dragging==0?"gateLow":"gateHigh")->endChangeGesture();dragging=-1;}
    ~FrequencySplitter()override{if(dragging>=0)p.state.getParameter(dragging==0?"gateLow":"gateHigh")->endChangeGesture();}
};

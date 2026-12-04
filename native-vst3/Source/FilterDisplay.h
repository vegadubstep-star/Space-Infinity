#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"
#include "WorkflowControls.h"

namespace filterui {
class ResponsePlot final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit ResponsePlot(SpaceInfinityProcessor& p):processor(p){setTooltip("Drag horizontally for cutoff, vertically for resonance. Shift: fine; Alt: cutoff only; Ctrl: resonance only. Double-click resets both. Bright curve: sounding voice; faint curve: base setting.");setMouseCursor(juce::MouseCursor::DraggingHandCursor);startTimerHz(25);}
    ~ResponsePlot() override {endGesture();}
    void paint(juce::Graphics& g) override {
        auto bounds=getLocalBounds().toFloat();HardwareTheme::display(g,bounds);
        const auto plot=bounds.reduced(5,4);const bool large=getHeight()>90;
        g.saveState();g.reduceClipRegion(plot.toNearestInt());
        const auto xFor=[&](double hz){return plot.getX()+float(std::log(hz/20)/std::log(1000.0))*plot.getWidth();};
        for(double hz:{100.,1000.,10000.}){g.setColour(juce::Colour(0x25607d8c));g.drawVerticalLine(int(xFor(hz)),plot.getY(),plot.getBottom());if(large){g.setFont(instrument::body(10));g.drawText(hz==100?"100":hz==1000?"1k":"10k",int(xFor(hz))+3,int(plot.getBottom())-13,30,12,juce::Justification::centredLeft);}}
        infinity::CharacterFilter::Settings settings;settings.mode=processor.filterSelection();settings.cutoff=value("cutoff");settings.resonance=value("res");settings.vowel=value("filterVowel");settings.morph=value("filterMorph");settings.sampleRate=std::max(44100.0,processor.getSampleRate())*2;
        const auto draw=[&](bool live){
            auto s=settings;if(live){s.cutoff=processor.filterDisplayCutoff();s.resonance=processor.filterDisplayResonance();s.vowel=processor.filterDisplayVowel();s.morph=processor.filterDisplayMorph();}
            juce::Path curve;for(int i=0;i<=256;++i){const double hz=20*std::pow(1000.0,i/256.0),m=std::abs(infinity::CharacterFilter::response(hz,s));const float db=float(20*std::log10(std::max(1.e-6,m)));const float x=plot.getX()+plot.getWidth()*i/256.f,y=plot.getY()+(12-std::clamp(db,-48.f,12.f))/60*plot.getHeight();if(!i)curve.startNewSubPath(x,y);else curve.lineTo(x,y);}
            if(live){g.setGradientFill(juce::ColourGradient(juce::Colour(0xff76ceff),plot.getX(),0,juce::Colour(0xffceeeff),plot.getRight(),0,false));g.strokePath(curve,juce::PathStrokeType(1.7f));}
            else{g.setColour(juce::Colour(0x669ac0d4));g.strokePath(curve,juce::PathStrokeType(1));}
        };draw(false);draw(true);
        if(large){g.setColour(juce::Colour(0xffb5d5da));g.setFont(instrument::body(11));g.drawText(juce::String(processor.filterDisplayCutoff(),0)+" Hz   "+(settings.mode==5||settings.mode==6?"Circuit response (approx.)":"Filter response"),plot.toNearestInt().removeFromTop(17),juce::Justification::centredLeft);}
        g.restoreState();
    }
    void mouseDown(const juce::MouseEvent& e) override {if(e.mods.isPopupMenu())return;endGesture();cutoff=processor.state.getParameter("cutoff");res=processor.state.getParameter("res");startCutoff=value("cutoff");startRes=value("res");cutoff->beginChangeGesture();res->beginChangeGesture();}
    void mouseDrag(const juce::MouseEvent& e) override {apply(e);}
    void mouseUp(const juce::MouseEvent&) override {endGesture();}
    void mouseDoubleClick(const juce::MouseEvent&)override{endGesture();for(const auto* id:{"cutoff","res"}){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->getDefaultValue());a->endChangeGesture();}repaint();}
private:
    SpaceInfinityProcessor& processor;juce::RangedAudioParameter *cutoff=nullptr,*res=nullptr;
    float startCutoff=2500,startRes=.1f;
    float value(const char* id) const{return processor.state.getRawParameterValue(id)->load();}
    void timerCallback() override {if(isShowing())repaint();}
    void apply(const juce::MouseEvent& e){if(!cutoff)return;const auto b=getLocalBounds().reduced(5,4);const float fine=e.mods.isShiftDown()?.1f:1.f;const float hz=juce::jlimit(80.f,16000.f,startCutoff*std::pow(200.f,float(e.getDistanceFromDragStartX())/juce::jmax(1,b.getWidth())*fine));if(!e.mods.isCtrlDown())cutoff->setValueNotifyingHost(cutoff->convertTo0to1(hz));if(!e.mods.isAltDown())res->setValueNotifyingHost(res->convertTo0to1(juce::jlimit(0.f,1.f,startRes-float(e.getDistanceFromDragStartY())/juce::jmax(60,b.getHeight())*fine)));repaint();}
    void endGesture(){if(cutoff)cutoff->endChangeGesture();if(res)res->endChangeGesture();cutoff=res=nullptr;}
};
class Details final : public juce::Component {
public:
    explicit Details(SpaceInfinityProcessor& p):plot(p){setLookAndFeel(&theme);addAndMakeVisible(plot);const char* ids[]{"filterVowel","filterMorph"};const char* names[]{"VOWEL  A / E / I / O / U","MORPH  LP / BP / HP"};for(int i=0;i<2;++i){auto& k=knobs[size_t(i)];k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,80,18);k.initialiseModulation(p,ids[i]);k.textFromValueFunction=[i](double value){return juce::String(value*(i==0?1:100),i==0?2:0)+(i==0?"":" %");};k.valueFromTextFunction=[i](const juce::String& text){return text.getDoubleValue()/(i==0?1:100);};k.updateText();addAndMakeVisible(k);labels[size_t(i)].setText(names[i],juce::dontSendNotification);labels[size_t(i)].setJustificationType(juce::Justification::centred);addAndMakeVisible(labels[size_t(i)]);attachments[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],k);k.setEnabled(p.filterSelection()==(i==0?11:14));}help.setText("Cutoff shifts the formants / comb tuning. Resonance controls vowel focus / comb feedback. Drag an LFO or macro onto either active shape knob.",juce::dontSendNotification);help.setFont(instrument::body(12));addAndMakeVisible(help);setSize(460,340);}
    ~Details() override {setLookAndFeel(nullptr);}
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff232629));}
    void resized() override {plot.setBounds(10,10,getWidth()-20,175);for(int i=0;i<2;++i){labels[size_t(i)].setBounds(10+i*220,191,220,20);knobs[size_t(i)].setBounds(50+i*220,211,140,80);}help.setBounds(14,294,getWidth()-28,42);}
private:
    HardwareTheme theme;ResponsePlot plot;std::array<ModSlider,2> knobs;std::array<juce::Label,2> labels;juce::Label help;std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,2> attachments;
};
class FilterDisplay final : public juce::Component {
public:
    explicit FilterDisplay(SpaceInfinityProcessor& p,std::function<void(std::unique_ptr<juce::Component>,juce::Rectangle<int>)> open={}):processor(p),plot(p){setName("Main filter response");addAndMakeVisible(plot);addAndMakeVisible(expand);expand.setButtonText("EDIT");expand.setTooltip("Large response graph and formant / morph shape controls");expand.onClick=[this,open=std::move(open)]{if(open)open(std::make_unique<Details>(processor),expand.getBounds());};}
    void resized() override {plot.setBounds(getLocalBounds());expand.setBounds(getWidth()-43,2,41,18);}
private:SpaceInfinityProcessor& processor;ResponsePlot plot;juce::TextButton expand;
};
}

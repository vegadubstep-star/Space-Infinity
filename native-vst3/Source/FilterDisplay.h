#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"
#include "WorkflowControls.h"

namespace filterui {
class ResponsePlot final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit ResponsePlot(SpaceInfinityProcessor& p):processor(p){setTooltip("Drag horizontally for cutoff, vertically for resonance. Shift: fine; Alt: cutoff only; Ctrl: resonance only. Right-click for tone copy/paste and resets. Arrows tune cutoff/resonance.");setWantsKeyboardFocus(true);setMouseCursor(juce::MouseCursor::DraggingHandCursor);startTimerHz(25);}
    ~ResponsePlot() override {endGesture();}
    void paint(juce::Graphics& g) override {
        auto bounds=getLocalBounds().toFloat();HardwareTheme::display(g,bounds);
        const auto plot=graphBounds();const bool large=getHeight()>90;
        if(large){for(int db:{12,0,-12,-24,-36,-48}){const float y=plot.getY()+(12-db)/60.f*plot.getHeight();g.setColour(juce::Colour(db==0?0x805d8298:0x263e535f));g.drawHorizontalLine(juce::roundToInt(y),plot.getX(),plot.getRight());g.setFont(instrument::digital(9));g.setColour(instrument::colour(instrument::secondary));g.drawText(juce::String(db),juce::Rectangle<float>(2,y-5,23,10),juce::Justification::centredRight);}}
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
    void mouseMove(const juce::MouseEvent&)override{const auto names=SpaceInfinityProcessor::filterNames();setTooltip(names[juce::jlimit(0,names.size()-1,processor.filterSelection())]+" · base "+juce::String(value("cutoff"),0)+" Hz / resonance "+juce::String(value("res")*100,1)+"% · sounding voice "+juce::String(processor.filterDisplayCutoff(),0)+" Hz. Shift: fine; Alt: cutoff only; Ctrl: resonance only. Arrows adjust; Escape cancels; right-click: tone tools.");}
    void mouseDown(const juce::MouseEvent& e) override {if(e.mods.isPopupMenu()){endGesture();juce::PopupMenu menu;menu.addItem(1,"Copy filter tone");menu.addItem(2,"Paste filter tone",hasTone);menu.addSeparator();menu.addItem(3,"Reset cutoff");menu.addItem(4,"Reset resonance");menu.addItem(5,"Reset cutoff and resonance");juce::Component::SafePointer<ResponsePlot> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe](int action){if(safe&&action)safe->toneAction(action);});return;}endGesture();cutoff=processor.state.getParameter("cutoff");res=processor.state.getParameter("res");startCutoff=value("cutoff");startRes=value("res");cutoff->beginChangeGesture();res->beginChangeGesture();}
    void mouseDrag(const juce::MouseEvent& e) override {apply(e);}
    void mouseUp(const juce::MouseEvent&) override {endGesture();}
    void mouseDoubleClick(const juce::MouseEvent&)override{endGesture();for(const auto* id:{"cutoff","res"}){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->getDefaultValue());a->endChangeGesture();}repaint();}
    void toneAction(int action){const char* ids[]{"cutoff","res","filterVowel","filterMorph","filterMode","characterFilterMode"};if(action==1){for(int i=0;i<6;++i)tone[size_t(i)]=value(ids[i]);hasTone=true;}else if(action==2&&hasTone){for(int i=0;i<6;++i)write(ids[i],tone[size_t(i)]);}else if(action>=3&&action<=5){for(int i=0;i<2;++i)if(action==5||i==action-3){auto* a=processor.state.getParameter(ids[i]);write(ids[i],a->convertFrom0to1(a->getDefaultValue()));}}repaint();}
    bool keyPressed(const juce::KeyPress& key)override{const int code=key.getKeyCode();if(code==juce::KeyPress::escapeKey&&cutoff){cutoff->setValueNotifyingHost(cutoff->convertTo0to1(startCutoff));res->setValueNotifyingHost(res->convertTo0to1(startRes));endGesture();repaint();return true;}if(key.getModifiers().isCommandDown()){if(code=='C'){toneAction(1);return true;}if(code=='V'){toneAction(2);return true;}}if(code==juce::KeyPress::deleteKey){toneAction(5);return true;}const bool fine=key.getModifiers().isShiftDown();if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){write("cutoff",value("cutoff")*std::exp2((code==juce::KeyPress::leftKey?-1.f:1.f)/(fine?120.f:12.f)));repaint();return true;}if(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey){write("res",value("res")+(code==juce::KeyPress::downKey?-1.f:1.f)*(fine?.001f:.01f));repaint();return true;}return false;}
private:
    SpaceInfinityProcessor& processor;juce::RangedAudioParameter *cutoff=nullptr,*res=nullptr;
    float startCutoff=2500,startRes=.1f;
    inline static std::array<float,6> tone{};inline static bool hasTone=false;
    juce::Rectangle<float> graphBounds()const{auto r=getLocalBounds().toFloat().reduced(5,4);return getHeight()>90?r.withTrimmedLeft(24).withTrimmedBottom(15):r;}
    void write(const char* id,float v){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(v));a->endChangeGesture();}
    float value(const char* id) const{return processor.state.getRawParameterValue(id)->load();}
    void timerCallback() override {if(isShowing())repaint();}
    void apply(const juce::MouseEvent& e){if(!cutoff)return;const auto b=graphBounds().toNearestInt();const float fine=e.mods.isShiftDown()?.1f:1.f;const float hz=juce::jlimit(80.f,16000.f,startCutoff*std::pow(200.f,float(e.getDistanceFromDragStartX())/juce::jmax(1,b.getWidth())*fine));if(!e.mods.isCtrlDown())cutoff->setValueNotifyingHost(cutoff->convertTo0to1(hz));if(!e.mods.isAltDown())res->setValueNotifyingHost(res->convertTo0to1(juce::jlimit(0.f,1.f,startRes-float(e.getDistanceFromDragStartY())/juce::jmax(60,b.getHeight())*fine)));repaint();}
    void endGesture(){if(cutoff)cutoff->endChangeGesture();if(res)res->endChangeGesture();cutoff=res=nullptr;}
};
class Details final : public juce::Component,private juce::Timer {
public:
    explicit Details(SpaceInfinityProcessor& p):processor(p),plot(p){setLookAndFeel(&theme);addAndMakeVisible(plot);const char* ids[]{"filterVowel","filterMorph"};const char* names[]{"VOWEL  A / E / I / O / U","MORPH  LP / BP / HP"};for(int i=0;i<2;++i){auto& k=knobs[size_t(i)];k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,80,18);k.initialiseModulation(p,ids[i]);k.textFromValueFunction=[i](double value){return juce::String(value*(i==0?1:100),i==0?2:0)+(i==0?"":" %");};k.valueFromTextFunction=[i](const juce::String& text){return text.getDoubleValue()/(i==0?1:100);};k.updateText();addAndMakeVisible(k);labels[size_t(i)].setText(names[i],juce::dontSendNotification);labels[size_t(i)].setJustificationType(juce::Justification::centred);addAndMakeVisible(labels[size_t(i)]);attachments[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],k);k.setEnabled(p.filterSelection()==(i==0?11:14));}help.setText("Cutoff shifts the formants / comb tuning. Resonance controls vowel focus / comb feedback. Drag an LFO or macro onto either active shape knob.",juce::dontSendNotification);help.setFont(instrument::body(12));addAndMakeVisible(help);setSize(460,340);startTimerHz(10);}
    ~Details() override {stopTimer();setLookAndFeel(nullptr);}
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff232629));}
    void resized() override {plot.setBounds(10,10,getWidth()-20,175);for(int i=0;i<2;++i){labels[size_t(i)].setBounds(10+i*220,191,220,20);knobs[size_t(i)].setBounds(50+i*220,211,140,80);}help.setBounds(14,294,getWidth()-28,42);}
private:
    void timerCallback()override{knobs[0].setEnabled(processor.filterSelection()==11);knobs[1].setEnabled(processor.filterSelection()==14);}
    HardwareTheme theme;SpaceInfinityProcessor& processor;ResponsePlot plot;std::array<ModSlider,2> knobs;std::array<juce::Label,2> labels;juce::Label help;std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,2> attachments;
};
class FilterDisplay final : public juce::Component {
public:
    explicit FilterDisplay(SpaceInfinityProcessor& p,std::function<void(std::unique_ptr<juce::Component>,juce::Rectangle<int>)> open={}):processor(p),plot(p){setName("Main filter response");addAndMakeVisible(plot);addAndMakeVisible(expand);expand.setButtonText("EDIT");expand.setTooltip("Large response graph and formant / morph shape controls");expand.onClick=[this,open=std::move(open)]{if(open)open(std::make_unique<Details>(processor),expand.getBounds());};}
    void resized() override {plot.setBounds(getLocalBounds());expand.setBounds(getWidth()-43,2,41,18);}
private:SpaceInfinityProcessor& processor;ResponsePlot plot;juce::TextButton expand;
};
}

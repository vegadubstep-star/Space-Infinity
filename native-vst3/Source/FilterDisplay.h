#pragma once
#include "PluginProcessor.h"
#include "HardwareTheme.h"
#include "WorkflowControls.h"

namespace filterui {
class ResponsePlot final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit ResponsePlot(SpaceInfinityProcessor& p):processor(p){setName("Filter response editor");setTitle("Filter cutoff and resonance");setDescription("Drag to shape the filter. Shift gives fine adjustment; Alt locks resonance; Ctrl locks cutoff. Escape restores the starting tone.");setTooltip("Drag horizontally for cutoff, vertically for resonance. Shift: fine; Alt: cutoff only; Ctrl: resonance only. Right-click for tone copy/paste and resets. Arrows tune cutoff/resonance.");setWantsKeyboardFocus(true);setMouseCursor(juce::MouseCursor::DraggingHandCursor);startTimerHz(25);}
    ~ResponsePlot() override {endGesture();}
    void paint(juce::Graphics& g) override {
        auto bounds=getLocalBounds().toFloat();HardwareTheme::display(g,bounds);
        const auto plot=graphBounds();const bool large=getHeight()>90,labelled=getHeight()>=60;
        if(labelled){for(int db:{12,0,-12,-24,-36,-48}){const float y=plot.getY()+(12-db)/60.f*plot.getHeight();g.setColour(juce::Colour(db==0?0x805d8298:0x263e535f));g.drawHorizontalLine(juce::roundToInt(y),plot.getX(),plot.getRight());if(large){g.setFont(instrument::digital(9));g.setColour(instrument::colour(instrument::secondary));g.drawText(juce::String(db),juce::Rectangle<float>(2,y-5,23,10),juce::Justification::centredRight);}}}
        g.saveState();
        const auto xFor=[&](double hz){return plot.getX()+float(std::log(hz/20)/std::log(1000.0))*plot.getWidth();};
        for(double hz:{100.,1000.,10000.}){g.setColour(juce::Colour(0x25607d8c));g.drawVerticalLine(int(xFor(hz)),plot.getY(),plot.getBottom());if(labelled){g.setFont(instrument::digital(9));g.setColour(instrument::colour(instrument::secondary));g.drawText(hz==100?"100":hz==1000?"1k":"10k",int(xFor(hz))+(large?3:-30),large?int(plot.getBottom())-13:getHeight()-16,large?30:27,12,juce::Justification::centredLeft);}}
        g.reduceClipRegion(plot.toNearestInt());
        infinity::CharacterFilter::Settings settings;settings.mode=processor.filterSelection();settings.cutoff=value("cutoff");settings.resonance=value("res");settings.vowel=value("filterVowel");settings.morph=value("filterMorph");settings.sampleRate=std::max(44100.0,processor.getSampleRate())*SpaceInfinityProcessor::processingOversampling;
        settings.bassRetention=processor.refinedSoundEnabled()?.4:.25;
        const auto draw=[&](bool live){
            auto s=settings;if(live){s.cutoff=processor.filterDisplayCutoff();s.resonance=processor.filterDisplayResonance();s.vowel=processor.filterDisplayVowel();s.morph=processor.filterDisplayMorph();}
            juce::Path curve;for(int i=0;i<=256;++i){const double hz=20*std::pow(1000.0,i/256.0),m=std::abs(infinity::CharacterFilter::response(hz,s));const float db=float(20*std::log10(std::max(1.e-6,m)));const float x=plot.getX()+plot.getWidth()*i/256.f,y=plot.getY()+(12-std::clamp(db,-48.f,12.f))/60*plot.getHeight();if(!i)curve.startNewSubPath(x,y);else curve.lineTo(x,y);}
            if(live){g.setGradientFill(juce::ColourGradient(juce::Colour(0xff76ceff),plot.getX(),0,juce::Colour(0xffceeeff),plot.getRight(),0,false));g.strokePath(curve,juce::PathStrokeType(1.7f));}
            else{g.setColour(juce::Colour(0x669ac0d4));g.strokePath(curve,juce::PathStrokeType(1));}
        };draw(false);draw(true);
        if(large){g.setColour(juce::Colour(0xffb5d5da));g.setFont(instrument::body(11));g.drawText(juce::String(processor.filterDisplayCutoff(),0)+" Hz   "+(settings.mode==5||settings.mode==6?"Small-signal circuit response":"Filter response"),plot.toNearestInt().removeFromTop(17),juce::Justification::centredLeft);}
        g.restoreState();
        if(hasKeyboardFocus(false)){g.setColour(juce::Colour(0xff76ceff).withAlpha(.65f));g.drawRoundedRectangle(bounds.reduced(1),3,1);}
    }
    void mouseMove(const juce::MouseEvent&)override{const auto names=SpaceInfinityProcessor::filterNames();setTooltip(names[juce::jlimit(0,names.size()-1,processor.filterSelection())]+" · base "+juce::String(value("cutoff"),0)+" Hz / resonance "+juce::String(value("res")*100,1)+"% · sounding voice "+juce::String(processor.filterDisplayCutoff(),0)+" Hz. Shift: fine; Alt: cutoff only; Ctrl: resonance only. Arrows adjust; Escape cancels; right-click: tone tools.");}
    void mouseDown(const juce::MouseEvent& e) override {if(!isEnabled())return;if(getMouseClickGrabsKeyboardFocus())grabKeyboardFocus();if(e.mods.isPopupMenu()){endGesture();juce::PopupMenu menu;menu.addItem(1,"Copy filter tone");menu.addItem(2,"Paste filter tone",hasTone);menu.addSeparator();menu.addItem(3,"Reset cutoff");menu.addItem(4,"Reset resonance");menu.addItem(5,"Reset cutoff and resonance");juce::Component::SafePointer<ResponsePlot> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),[safe](int action){if(safe&&action)safe->toneAction(action);});return;}endGesture();cutoff=processor.state.getParameter("cutoff");res=processor.state.getParameter("res");startCutoff=value("cutoff");startRes=value("res");lastCutoff=startCutoff;lastRes=startRes;lastScreen=e.eventComponent->localPointToGlobal(e.position);cutoff->beginChangeGesture();res->beginChangeGesture();}
    void mouseDrag(const juce::MouseEvent& e) override {apply(e);}
    void mouseUp(const juce::MouseEvent&) override {endGesture();}
    void enablementChanged()override{if(!isEnabled())endGesture();repaint();}
    void focusGained(FocusChangeType)override{repaint();}
    void focusLost(FocusChangeType)override{repaint();}
    void mouseDoubleClick(const juce::MouseEvent& e)override{if(!isEnabled()||e.mods.isPopupMenu())return;endGesture();for(const auto* id:{"cutoff","res"}){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->getDefaultValue());a->endChangeGesture();}repaint();}
    void toneAction(int action){if(!isEnabled())return;endGesture();const char* ids[]{"cutoff","res","filterVowel","filterMorph","filterMode","characterFilterMode"};if(action==1){for(int i=0;i<6;++i)tone[size_t(i)]=value(ids[i]);hasTone=true;}else if(action==2&&hasTone){for(int i=0;i<6;++i)write(ids[i],tone[size_t(i)]);}else if(action>=3&&action<=5){for(int i=0;i<2;++i)if(action==5||i==action-3){auto* a=processor.state.getParameter(ids[i]);write(ids[i],a->convertFrom0to1(a->getDefaultValue()));}}repaint();}
    bool keyPressed(const juce::KeyPress& key)override{if(!isEnabled())return false;const int code=key.getKeyCode();if(code==juce::KeyPress::escapeKey&&cutoff){cutoff->setValueNotifyingHost(cutoff->convertTo0to1(startCutoff));res->setValueNotifyingHost(res->convertTo0to1(startRes));endGesture();repaint();return true;}if(cutoff)return false;if(key.getModifiers().isCommandDown()){if(code=='C'){toneAction(1);return true;}if(code=='V'){toneAction(2);return true;}}if(code==juce::KeyPress::deleteKey){toneAction(5);return true;}const bool fine=key.getModifiers().isShiftDown();if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){write("cutoff",value("cutoff")*std::exp2((code==juce::KeyPress::leftKey?-1.f:1.f)/(fine?120.f:12.f)));repaint();return true;}if(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey){write("res",value("res")+(code==juce::KeyPress::downKey?-1.f:1.f)*(fine?.001f:.01f));repaint();return true;}return false;}
private:
    SpaceInfinityProcessor& processor;juce::RangedAudioParameter *cutoff=nullptr,*res=nullptr;
    float startCutoff=2500,startRes=.1f,lastCutoff=2500,lastRes=.1f;juce::Point<float> lastScreen;
    inline static std::array<float,6> tone{};inline static bool hasTone=false;
    juce::Rectangle<float> graphBounds()const{auto r=getLocalBounds().toFloat().reduced(5,4);if(getHeight()>90)return r.withTrimmedLeft(24).withTrimmedBottom(15);return getHeight()>=60?r.withTrimmedBottom(18):r;}
    void write(const char* id,float v){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(v));a->endChangeGesture();}
    float value(const char* id) const{return processor.state.getRawParameterValue(id)->load();}
    void timerCallback() override {if(isShowing())repaint();}
    void apply(const juce::MouseEvent& e){
        if(!cutoff||!isEnabled())return;
        const auto screen=e.eventComponent->localPointToGlobal(e.position),delta=screen-lastScreen;lastScreen=screen;
        if(!std::isfinite(delta.x)||!std::isfinite(delta.y))return;
        // Rebase every increment on the current physical value. Modifier changes,
        // clamping and host automation never reapply the whole accumulated drag.
        lastCutoff=value("cutoff");lastRes=value("res");
        const auto bounds=graphBounds();const double fine=e.mods.isShiftDown()?.1:1.0;
        const auto& frequency=cutoff->getNormalisableRange();const auto& resonance=res->getNormalisableRange();
        const double octaves=std::log(double(frequency.end)/frequency.start);
        if(!e.mods.isCtrlDown()){
            const float hz=float(juce::jlimit(double(frequency.start),double(frequency.end),lastCutoff*std::exp(octaves*delta.x/juce::jmax(1.f,bounds.getWidth())*fine)));
            cutoff->setValueNotifyingHost(cutoff->convertTo0to1(hz));lastCutoff=hz;
        }
        if(!e.mods.isAltDown()){
            const float amount=juce::jlimit(resonance.start,resonance.end,lastRes-float(delta.y/juce::jmax(60.f,bounds.getHeight())*fine)*(resonance.end-resonance.start));
            res->setValueNotifyingHost(res->convertTo0to1(amount));lastRes=amount;
        }
        repaint();
    }
    void endGesture(){if(cutoff)cutoff->endChangeGesture();if(res)res->endChangeGesture();cutoff=res=nullptr;}
};
// One useful shape control, selected by filter type, instead of inactive knobs.
class ToneControl final : public juce::Component,private juce::Timer {
public:
    explicit ToneControl(SpaceInfinityProcessor& p):processor(p){setName("Filter shape and expression");addAndMakeVisible(knob);addAndMakeVisible(label);label.setJustificationType(juce::Justification::centred);label.setFont(instrument::body(9));knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,13);refresh();startTimerHz(15);}
    void refresh(){const int selected=processor.filterSelection(),mode=selected==11?1:selected==14?2:0;if(mode==current)return;current=mode;binding.reset();const char* id=mode==1?"filterVowel":mode==2?"filterMorph":"filterVelocity";knob.initialiseModulation(processor,id);binding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,knob);knob.setName(mode==1?"Filter Vowel":mode==2?"Filter Morph":"Filter Velocity");label.setText(mode==1?"VOWEL":mode==2?"LP / BP / HP":"VELOCITY",juce::dontSendNotification);knob.textFromValueFunction=[mode](double v){if(mode==1){const char* vowels[]{"A","E","I","O","U"};return juce::String(vowels[juce::jlimit(0,4,juce::roundToInt(v))])+" "+juce::String(v,2);}return juce::String(mode==2?v*100:v,mode==2?0:2)+(mode==2?"%":" oct");};knob.valueFromTextFunction=[mode](const juce::String& text){return text.retainCharacters("-+.0123456789").getDoubleValue()/(mode==2?100:1);};knob.setDoubleClickReturnValue(true,processor.state.getParameter(id)->convertFrom0to1(processor.state.getParameter(id)->getDefaultValue()));knob.updateText();}
    void resized()override{auto r=getLocalBounds();label.setBounds(r.removeFromTop(12));knob.setBounds(r);}
private:
    void timerCallback()override{refresh();}SpaceInfinityProcessor& processor;ModSlider knob;juce::Label label;int current=-1;std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> binding;
};
class Details final : public juce::Component {
public:
    explicit Details(SpaceInfinityProcessor& p):plot(p){
        setName("Filter response detail");setLookAndFeel(&theme);addAndMakeVisible(plot);
        addAndMakeVisible(mode);mode.addItemList({"Secondary off","High-pass 12 dB","Low-pass 12 dB","Band-pass 12 dB"},1);
        modeBinding=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"filter2Mode",mode);
        const char* ids[]{"filterKeyTrack","filter2Cutoff","filter2Res"};
        const char* names[]{"Key tracking (C4)","Secondary cutoff","Secondary resonance"};
        for(size_t i=0;i<controls.size();++i){
            auto& c=controls[i];c.setName(names[i]);c.initialiseModulation(p,ids[i]);c.setSliderStyle(juce::Slider::LinearHorizontal);
            c.setTextBoxStyle(juce::Slider::TextBoxRight,false,78,22);
            if(i==1)c.setTextValueSuffix(" Hz");
            else {c.textFromValueFunction=[](double v){return juce::String(v*100,0)+"%";};c.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};}
            labels[i].setText(names[i],juce::dontSendNotification);labels[i].setFont(instrument::body(12));
            addAndMakeVisible(labels[i]);addAndMakeVisible(c);
            bindings[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],c);
        }
        help.setText("The second filter processes the main routed signal after the first. Sources bypassing MAIN stay unfiltered. The graph displays the primary response.",juce::dontSendNotification);
        help.setFont(instrument::body(12));addAndMakeVisible(help);setSize(460,363);
    }
    ~Details()override{setLookAndFeel(nullptr);}
    void resized()override{
        plot.setBounds(10,10,getWidth()-20,191);
        mode.setBounds(10,207,getWidth()-20,25);
        for(size_t i=0;i<controls.size();++i){const int y=236+int(i)*27;labels[i].setBounds(12,y,142,24);controls[i].setBounds(156,y,getWidth()-168,24);}
        help.setBounds(14,320,getWidth()-28,38);
    }
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff232629));}
private:
    HardwareTheme theme;ResponsePlot plot;juce::Label help;juce::ComboBox mode;
    std::array<ModSlider,3> controls;std::array<juce::Label,3> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,3> bindings;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeBinding;
};
class FilterDisplay final : public juce::Component {
public:
    explicit FilterDisplay(SpaceInfinityProcessor& p,std::function<void(std::unique_ptr<juce::Component>,juce::Rectangle<int>)> open={}):processor(p),plot(p){setName("Main filter response");addAndMakeVisible(plot);addAndMakeVisible(expand);expand.setButtonText("EDIT");expand.setTooltip("Large response graph and formant / morph shape controls");expand.onClick=[this,open=std::move(open)]{if(open)open(std::make_unique<Details>(processor),expand.getBounds());};}
    void resized() override {plot.setBounds(getLocalBounds());expand.setBounds(getWidth()-43,getHeight()>=60?getHeight()-20:2,41,18);}
private:SpaceInfinityProcessor& processor;ResponsePlot plot;juce::TextButton expand;
};
}

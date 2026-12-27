#include "PluginEditor.h"
#include "ExtendedPanel.h"
#include "PresetPanel.h"
#include "EffectControls.h"
#include "StudioRack.h"
#include "SamplerDisplay.h"
#include <Artwork.h>
#include "LogoArtwork.h"
#include "SampleAssistPanel.h"
#include "ModulationInspector.h"
#include "KeyboardFocusPolicy.h"
#include <array>
#include <cmath>
#include <complex>
// Supply the same draggable sources where a modal panel prevents access to
// the main-page sources. Keep the panel's own controls and bindings intact.
class ModulationPopupContent final:public juce::Component,private juce::Timer {
    std::unique_ptr<juce::Component> body;
    std::array<ModSourceButton,11> sources;
    void timerCallback()override{
        const auto selected=getTopLevelComponent()->getProperties()["selectedModSource"].toString();
        for(auto& source:sources)source.setToggleState(selected==source.description,juce::dontSendNotification);
    }
public:
    static bool hasDestination(juce::Component& c){
        if(auto* slider=dynamic_cast<ModSlider*>(&c);slider&&slider->isModulationDestination())return true;
        for(auto* child:c.getChildren())if(hasDestination(*child))return true;
        return false;
    }
    explicit ModulationPopupContent(std::unique_ptr<juce::Component> content):body(std::move(content)){
        setName("Modulation source dock");
        const int width=juce::jmax(590,body->getWidth()),height=body->getHeight()+32;
        addAndMakeVisible(*body);
        for(int i=0;i<11;++i){
            auto& source=sources[size_t(i)];
            source.description=i<3?"INFINITY:LFO:"+juce::String(i):i==3?juce::String("INFINITY:ENV:0"):i<8?"INFINITY:MACRO:"+juce::String(i-4):"INFINITY:PERFORMANCE:"+juce::String(i-8);
            source.setButtonText(i<3?"LFO "+juce::String(i+1)+" +":i==3?juce::String("AMP ENV +"):i<8?"M"+juce::String(i-3)+" +":"P"+juce::String(i-7)+" +");
            source.onClick=[this,i]{getTopLevelComponent()->getProperties().set("selectedModSource",sources[size_t(i)].description);timerCallback();repaint();};
            addAndMakeVisible(source);
        }
        setSize(width,height);
        startTimerHz(10);
    }
    void resized()override{
        body->setTopLeftPosition((getWidth()-body->getWidth())/2,32);
        const int width=(getWidth()-12)/11;
        for(int i=0;i<11;++i)sources[size_t(i)].setBounds(6+i*width,3,width-3,26);
    }
};
class SamplePitchPanel final : public juce::Component {
    SpaceInfinityProcessor& p;
    juce::ToggleButton linked{"Apply pitch envelope and modulation to the sample"};
    std::array<ModSlider,5> controls;
    std::array<juce::Label,5> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,5> bindings;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkBinding;

public:
    explicit SamplePitchPanel(SpaceInfinityProcessor& processor):p(processor){
        setName("Sample pitch settings");
        setSize(436,136);
        addAndMakeVisible(linked);
        linked.setTooltip("Turn on to share the pitch sweep and pitch modulation with the sample. Fine tune, MIDI bend and glide work independently.");
        linkBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"samplePitchMod",linked);
        const char* ids[]{"sampleTune","pitchEnvAmount","pitchEnvAttack","pitchEnvDecay","pitchEnvVelocity"};
        const char* titles[]{"FINE","SWEEP","ATTACK","DECAY","VELOCITY"};
        for(size_t i=0;i<controls.size();++i){
            auto& knob=controls[i];
            knob.initialiseModulation(p,ids[i]);
            knob.setName("Sample pitch "+juce::String(titles[i]));
            knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,17);
            addAndMakeVisible(knob);
            addAndMakeVisible(labels[i]);
            labels[i].setText(titles[i],juce::dontSendNotification);
            labels[i].setJustificationType(juce::Justification::centred);
            bindings[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],knob);
            const auto* parameter=p.state.getParameter(ids[i]);
            knob.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));
            if(i==2||i==3)configureTimeKnob(knob);
            else if(i==4){
                knob.textFromValueFunction=[](double value){return juce::String(value*100,0)+"%";};
                knob.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};
            }else{
                const juce::String unit=i==0?" ct":" st";
                knob.textFromValueFunction=[unit](double value){return juce::String(value,1)+unit;};
                knob.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};
            }
            knob.updateText();
        }
    }
    void resized()override {
        auto area=getLocalBounds().reduced(9);
        linked.setBounds(area.removeFromTop(25));
        area.removeFromTop(6);
        for(size_t i=0;i<controls.size();++i){
            auto cell=area.removeFromLeft(area.getWidth()/int(controls.size()-i));
            labels[i].setBounds(cell.removeFromTop(16));
            controls[i].setBounds(cell.reduced(2,0));
        }
    }
};

class ModulationBadge final : public juce::Component, public juce::SettableTooltipClient {
public:
    ~ModulationBadge() override {if(dragging)dragging->endChangeGesture();}
    std::function<std::pair<juce::RangedAudioParameter*,juce::RangedAudioParameter*>(bool)> getRoute;
    std::function<juce::Colour()> sourceColour;
    std::function<void()> changed;
    void paint(juce::Graphics& g) override {
        const auto route=getRoute(false);
        if(!route.first)return;
        const float amount=route.first->convertFrom0to1(route.first->getValue());
        auto circle=getLocalBounds().toFloat().reduced(2);
        g.setColour(juce::Colour(0xff16181a));g.fillEllipse(circle);
        g.setColour(juce::Colour(0xff626c6b));g.drawEllipse(circle,1);
        auto colour=sourceColour();
        if(amount<0)colour=colour.brighter(.5f);
        g.setColour(colour);
        juce::Path arc;
        arc.addCentredArc(circle.getCentreX(),circle.getCentreY(),circle.getWidth()*.5f,circle.getHeight()*.5f,
            0.0f,-2.5f,-2.5f+5.0f*std::abs(amount),true);
        g.strokePath(arc,juce::PathStrokeType(2));
        g.drawText(amount<0?"-":"+",getLocalBounds(),juce::Justification::centred);
    }
    bool editing() const noexcept {return dragging!=nullptr;}
    void mouseDown(const juce::MouseEvent& event) override {
        const auto route=getRoute(true);
        if(!route.first)return;
        if(event.mods.isPopupMenu()){
            juce::PopupMenu menu;
            menu.addItem(1,"Invert amount");
            menu.addItem(2,"Set amount to zero");
            menu.addItem(3,"Remove assignment");
            const juce::Component::SafePointer<ModulationBadge> safe(this);
            menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(this),[safe,route](int action){
                if(safe==nullptr||action==0)return;
                auto* parameter=action==3?route.second:route.first;
                const float value=action==1?-route.first->convertFrom0to1(route.first->getValue()):0.0f;
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
                parameter->endChangeGesture();
                safe->changed();
            });
            return;
        }
        dragging=route.first;
        initial=dragging->convertFrom0to1(dragging->getValue());
        dragging->beginChangeGesture();
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
        if(!dragging)return;
        const float value=juce::jlimit(-1.0f,1.0f,initial+modulationui::delta(-float(event.getDistanceFromDragStartY()),getName(),event.mods.isShiftDown(),initial));
        dragging->setValueNotifyingHost(dragging->convertTo0to1(value));
        setTooltip("Modulation depth "+juce::String(value*100.0f,2)+"%");
        changed();
    }
    void mouseUp(const juce::MouseEvent&) override {
        if(dragging)dragging->endChangeGesture();
        dragging=nullptr;
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
private:
    juce::RangedAudioParameter* dragging=nullptr;
    float initial=0.0f;
};


namespace {
void showPercent(juce::Slider& slider,bool signedValue=false){
    slider.textFromValueFunction=[signedValue](double value){
        return juce::String(signedValue&&value>0.0?"+":"")+juce::String(value*100.0,0)+"%";
    };
    slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100.0;};
    slider.updateText();
}

class WarpPanel final : public juce::Component {
public:
    WarpPanel(SpaceInfinityProcessor& processor,int oscillator)
        : p(processor),isA(oscillator==1),modeBinding(*processor.state.getParameter("osc"+juce::String(oscillator)+"Warp"),mode,nullptr),
          amountBinding(processor.state,"osc"+juce::String(oscillator)+"WarpAmount",amount),
          envelopeBinding(processor.state,"osc"+juce::String(oscillator)+"WarpEnvelope",envelope),phaseBinding(processor.state,"osc"+juce::String(oscillator)+"PhaseReset",phaseReset),
          startPhaseBinding(processor.state,"osc"+juce::String(oscillator)+"Phase",startPhase){
        amount.initialiseModulation(processor,"osc"+juce::String(oscillator)+"WarpAmount");
        mode.addItemList({"Off",oscillator==1?"FM from B":"FM from A","Mirror","PWM","FM from Sub"},1);
        mode.setSelectedItemIndex(int(processor.state.getRawParameterValue("osc"+juce::String(oscillator)+"Warp")->load()),juce::dontSendNotification);
        amount.setTextBoxStyle(juce::Slider::TextBoxRight,false,48,22);
        amount.setTooltip("Warp amount. Double-click to reset.");
        amount.setDoubleClickReturnValue(true,0.0);
        showPercent(amount);
        addAndMakeVisible(mode);
        addAndMakeVisible(amount);
        envelope.addItemList({"No warp envelope","Amp envelope","Filter envelope"},1);envelope.setSelectedItemIndex(int(processor.state.getRawParameterValue("osc"+juce::String(oscillator)+"WarpEnvelope")->load()),juce::dontSendNotification);addAndMakeVisible(envelope);phaseReset.setButtonText("RETRIGGER PHASE");addAndMakeVisible(phaseReset);
        startPhase.setName("Oscillator start phase");
        startPhase.setTooltip("Start phase for retriggered notes. With retrigger off, Manual Unison uses this as its phase offset.");
        startPhase.setSliderStyle(juce::Slider::LinearHorizontal);
        startPhase.setTextBoxStyle(juce::Slider::TextBoxRight,false,56,22);
        startPhase.setDoubleClickReturnValue(true,0.0);
        addAndMakeVisible(startPhase);
        if(isA){
            capture.setName("Capture Oscillator A sample");
            capture.setTooltip("Turn the loaded sample into a playable wavetable on Oscillator A.");
            capture.onClick=[this]{
                const juce::Component::SafePointer<WarpPanel> safe(this);
                const auto result=p.captureWavetableFromSample();
                if(safe)safe->finishCapture(result);
            };
            captureFile.setName("Capture waveform from WAV");
            captureFile.setTooltip("Choose a WAV to capture as a playable oscillator wavetable.");
            captureFile.onClick=[this]{
                if(chooser)return;
                chooser=std::make_unique<juce::FileChooser>("Capture waveform from WAV",juce::File{},"*.wav");
                const juce::Component::SafePointer<WarpPanel> safe(this);
                chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
                    [safe](const juce::FileChooser& c){
                        if(!safe)return;
                        const auto selected=c.getResult();
                        safe->chooser.reset();
                        if(selected!=juce::File{}){
                            const auto result=safe->p.captureWavetableFromSample(selected);
                            if(safe)safe->finishCapture(result);
                        }
                    });
            };
            addAndMakeVisible(capture);
            addAndMakeVisible(captureFile);
            captureStatus.setFont(instrument::body(10));
            addAndMakeVisible(captureStatus);
        }
        const auto prefix="osc"+juce::String(oscillator);
        layerEnv.setTooltip("Shape this oscillator independently inside the common amp envelope. The master envelope still governs the note lifetime.");
        layerWarp.setTooltip("Use the oscillator's layer envelope to animate its FM, mirror or PWM amount, instead of the shared envelope choice above.");
        addAndMakeVisible(layerEnv);addAndMakeVisible(layerWarp);
        layerEnvBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,prefix+"LayerEnv",layerEnv);
        layerWarpBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,prefix+"WarpLayer",layerWarp);
        const char* suffixes[]{"LayerAttack","LayerDecay","LayerSustain","LayerRelease","DriftCents","WarpEnvDepth"};
        const char* names[]{"Layer attack","Layer decay","Layer sustain","Layer release","Voice drift","Warp envelope depth"};
        for(size_t i=0;i<layerControls.size();++i){
            auto& control=layerControls[i];const auto id=prefix+suffixes[i];control.setName(names[i]);control.initialiseModulation(p,id);
            control.setSliderStyle(juce::Slider::LinearHorizontal);control.setTextBoxStyle(juce::Slider::TextBoxRight,false,72,20);
            if(i==4)control.setTextValueSuffix(" ct");else if(i==2||i==5)showPercent(control);
            else control.setTextValueSuffix(" s");
            layerLabels[i].setText(names[i],juce::dontSendNotification);layerLabels[i].setFont(instrument::body(11));
            addAndMakeVisible(layerLabels[i]);addAndMakeVisible(control);
            layerBindings[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,id,control);
        }
        setName("Oscillator "+juce::String(oscillator)+" warp and layer settings");
        setSize(366,isA?465:397);
    }
    void resized() override {
        const int width=getWidth()-20;
        mode.setBounds(10,9,width,26);amount.setBounds(10,43,width,25);envelope.setBounds(10,78,width,25);
        phaseReset.setBounds(10,113,width,25);startPhase.setBounds(10,146,width,25);
        layerEnv.setBounds(10,178,width,24);layerWarp.setBounds(10,204,width,24);
        for(size_t i=0;i<layerControls.size();++i){
            const int y=232+int(i)*25;layerLabels[i].setBounds(11,y,126,23);layerControls[i].setBounds(138,y,width-128,23);
        }
        if(isA){
            capture.setBounds(10,387,168,26);
            captureFile.setBounds(186,387,170,26);
            captureStatus.setBounds(10,420,width,26);
        }
    }
private:
    void finishCapture(const juce::Result& result){
        if(result.failed()){
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Sample wavetable",result.getErrorMessage());
            return;
        }
        captureStatus.setText(juce::String(p.tableFrameCount())+" frames captured in Oscillator A",juce::dontSendNotification);
    }
    SpaceInfinityProcessor& p;
    const bool isA;
    juce::TextButton capture{"CAPTURE SAMPLE"},captureFile{"CAPTURE WAV..."};
    juce::Label captureStatus;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComboBox mode;
    ModSlider amount;
    juce::ComboBox envelope;juce::ToggleButton phaseReset;juce::Slider startPhase;
    juce::ComboBoxParameterAttachment modeBinding;
    juce::AudioProcessorValueTreeState::SliderAttachment amountBinding;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment envelopeBinding;
    juce::AudioProcessorValueTreeState::ButtonAttachment phaseBinding;
    juce::AudioProcessorValueTreeState::SliderAttachment startPhaseBinding;
    juce::ToggleButton layerEnv{"INDEPENDENT LAYER ENVELOPE"},layerWarp{"WARP FOLLOWS LAYER ENVELOPE"};
    std::array<ModSlider,6> layerControls;
    std::array<juce::Label,6> layerLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,6> layerBindings;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> layerEnvBinding,layerWarpBinding;
};
class EqPanel final : public juce::Component, private juce::Timer {
public:
    explicit EqPanel(SpaceInfinityProcessor& p):processor(p),enabled(p.state,"eqEnabled",power){
        setName("Seven-band EQ");
        addAndMakeVisible(power);
        for(int band=0;band<7;++band){
            modes[size_t(band)].addItemList({"Bell","Low shelf","High shelf","Low-pass","High-pass","Notch","Band-pass"},1);
            slopes[size_t(band)].addItemList({"12 dB/oct","24 dB/oct","36 dB/oct","48 dB/oct"},1);
            for(auto* box:{&modes[size_t(band)],&slopes[size_t(band)]})addAndMakeVisible(*box);
            bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,"eqMode"+juce::String(band),modes[size_t(band)]));
            bindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,"eqSlope"+juce::String(band),slopes[size_t(band)]));
        }
        for(int side=0;side<2;++side){auto& button=cuts[size_t(side)];addAndMakeVisible(button);button.setButtonText(side?"HIGH CUT":"BASS CUT");button.setName(side?"EQ high cut":"EQ bass cut");button.setTooltip("Steep 48 dB/oct cut. Click to enable, then adjust its outer-band cutoff frequency. Click again to return the band to flat.");button.onClick=[this,side]{const int band=side?6:0,mode=side?3:4;const bool was=int(processor.state.getRawParameterValue("eqMode"+juce::String(band))->load())==mode;const auto change=[&](const juce::String& id,float v){auto* p=processor.state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();};change("eqMode"+juce::String(band),was?0.f:float(mode));for(auto entry:{std::pair<const char*,float>{"Gain",0},{"Q",.70710678f}}){auto* p=parameter(band,entry.first);p->beginChangeGesture();set(band,entry.first,entry.second);p->endChangeGesture();}if(!was){change("eqSlope"+juce::String(band),3);auto* p=parameter(band,"Frequency");p->beginChangeGesture();set(band,"Frequency",side?16000.f:80.f);p->endChangeGesture();change("eqEnabled",1);}bandPicker.setSelectedId(band+1,juce::sendNotificationSync);refreshCuts();repaint();};}
        bandPicker.addItemList({"Band 1","Band 2","Band 3","Band 4","Band 5","Band 6","Band 7"},1);bandPicker.setSelectedId(1);bandPicker.onChange=[this]{bindBand(bandPicker.getSelectedId()-1);};addAndMakeVisible(bandPicker);
        for(auto& slider:bandValues){slider.setSliderStyle(juce::Slider::LinearHorizontal);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,66,22);addAndMakeVisible(slider);}bindBand(0);
        setSize(760,440);
        startTimerHz(24);
    }
    void resized() override {power.setBounds(12,4,120,24);cuts[0].setBounds(150,4,105,24);cuts[1].setBounds(263,4,105,24);bandPicker.setBounds(12,getHeight()-30,85,24);const int controlWidth=(getWidth()-112)/3;for(int i=0;i<3;++i)bandValues[size_t(i)].setBounds(105+i*controlWidth,getHeight()-30,controlWidth-5,24);const int width=(getWidth()-24)/7;
        for(int i=0;i<7;++i){modes[size_t(i)].setBounds(12+i*width,getHeight()-91,width-4,23);slopes[size_t(i)].setBounds(12+i*width,getHeight()-63,width-4,23);}}

    void paint(juce::Graphics& g) override{
        g.fillAll(juce::Colour(0xff232629));
        const auto area=graph();
        g.setColour(juce::Colour(0xff0e0f10));
        g.fillRect(area);
        g.setColour(juce::Colour(0xff303338));
        for(float f:{20,50,100,200,500,1000,2000,5000,10000,20000})
            g.drawVerticalLine(int(xAt(f)),area.getY(),area.getBottom());
        for(float db:{-18,-12,-6,0,6,12,18})
            g.drawHorizontalLine(int(yAt(db)),area.getX(),area.getRight());
        g.setFont(instrument::digital(8));g.setColour(instrument::colour(instrument::secondary));
        for(float db:{-18.f,-12.f,-6.f,0.f,6.f,12.f,18.f})g.drawText((db>0?"+":"")+juce::String(int(db)),juce::Rectangle<float>(area.getX()+3,yAt(db)-5,29,10),juce::Justification::centredLeft);
        for(float hz:{20.f,100.f,1000.f,10000.f,20000.f})g.drawText(hz<1000?juce::String(int(hz)):juce::String(int(hz/1000))+"k",juce::Rectangle<float>(juce::jlimit(area.getX()+3,area.getRight()-33,xAt(hz)-12),area.getBottom()-13,30,10),juce::Justification::centred);
        juce::Path curve;
        for(int x=0;x<=int(area.getWidth());++x){
            const double frequency=20.0*std::pow(1000.0,double(x)/area.getWidth());
            double magnitude=1.0;
            for(int band=0;band<7;++band){
                const int mode=int(processor.state.getRawParameterValue("eqMode"+juce::String(band))->load());
                const int count=(mode==3||mode==4)?int(processor.state.getRawParameterValue("eqSlope"+juce::String(band))->load())+1:1;
                const double sampleRate=processor.getSampleRate()>0?processor.getSampleRate()*2:96000;
                const auto z=std::polar(1.0,-juce::MathConstants<double>::twoPi*frequency/sampleRate);
                for(int stage=0;stage<count;++stage){const auto c=studio::eqCoefficients(sampleRate,value(band,"Frequency"),value(band,"Q"),value(band,"Gain"),mode,count,stage);
                    magnitude*=std::abs((double(c[0])+double(c[1])*z+double(c[2])*z*z)/(double(c[3])+double(c[4])*z+double(c[5])*z*z));}

            }
            const auto y=yAt(float(juce::jlimit(-18.0,18.0,20.0*std::log10(magnitude))));
            if(x==0)curve.startNewSubPath(area.getX(),y);else curve.lineTo(area.getX()+float(x),y);
        }
        g.setColour(juce::Colour(0xff76ceff));
        g.strokePath(curve,juce::PathStrokeType(1.6f));
        for(int band=0;band<7;++band){
            g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::body(10));g.drawText("BAND "+juce::String(band+1),12+band*(getWidth()-24)/7,getHeight()-111,(getWidth()-24)/7-4,18,juce::Justification::centred);
            const auto x=xAt(value(band,"Frequency")),y=yAt(value(band,"Gain"));
            g.setColour(juce::Colour(band==selected?0xff2d4553:0xff202f37));g.fillEllipse(x-9,y-9,18,18);
            g.setColour(HardwareTheme::activeLight().withAlpha(band==selected?1.f:.7f));g.drawEllipse(x-9,y-9,18,18,1.2f);
            g.setColour(instrument::colour(instrument::text));
            g.drawText(juce::String(band+1),int(x)-9,int(y)-9,18,18,juce::Justification::centred);
        }
        g.setColour(juce::Colour(0xff9aa0a8));

    }
    void mouseDown(const juce::MouseEvent& e) override{
        selected=bandAt(e.position);
        if(selected<0)return;
        bandPicker.setSelectedId(selected+1,juce::dontSendNotification);bindBand(selected);
        for(const auto* field:{"Frequency","Gain"})parameter(selected,field)->beginChangeGesture();
    }
    void mouseDrag(const juce::MouseEvent& e) override{
        if(selected<0)return;
        const auto area=graph();
        const float x=juce::jlimit(0.0f,1.0f,(e.position.x-area.getX())/area.getWidth());
        const float y=juce::jlimit(0.0f,1.0f,(e.position.y-area.getY())/area.getHeight());
        set(selected,"Frequency",20.0f*std::pow(1000.0f,x));
        set(selected,"Gain",18.0f-36.0f*y);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override{
        if(selected>=0)for(const auto* field:{"Frequency","Gain"})parameter(selected,field)->endChangeGesture();
        selected=-1;
    }
    void mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel) override{
        const int band=bandAt(e.position);
        if(band<0)return;
        auto* q=parameter(band,"Q");
        q->beginChangeGesture();
        set(band,"Q",juce::jlimit(0.2f,12.0f,value(band,"Q")*std::exp(wheel.deltaY)));
        q->endChangeGesture();
    }
private:
    SpaceInfinityProcessor& processor;
    juce::ToggleButton power{"EQ enabled"};std::array<juce::TextButton,2> cuts;
    void refreshCuts(){for(int side=0;side<2;++side)cuts[size_t(side)].setToggleState(int(processor.state.getRawParameterValue("eqMode"+juce::String(side?6:0))->load())==(side?3:4),juce::dontSendNotification);}
    juce::AudioProcessorValueTreeState::ButtonAttachment enabled;
    std::array<juce::ComboBox,7> modes,slopes;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> bindings;
    juce::ComboBox bandPicker;std::array<ModSlider,3> bandValues;std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,3> bandBindings;
    void bindBand(int band){if(band<0||band>6)return;const char* fields[]{"Frequency","Gain","Q"};for(int i=0;i<3;++i){auto& slider=bandValues[size_t(i)];bandBindings[size_t(i)].reset();const auto id=processor.eqId(band,fields[i]);slider.initialiseModulation(processor,id);slider.setName("EQ "+juce::String(band+1)+" "+fields[i]);bandBindings[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,slider);slider.setDoubleClickReturnValue(true,processor.state.getParameter(id)->convertFrom0to1(processor.state.getParameter(id)->getDefaultValue()));slider.textFromValueFunction=[i](double v){return juce::String(v,i==0?0:2)+(i==0?" Hz":i==1?" dB":" Q");};slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};slider.updateText();}}
    int selected=-1;
    void timerCallback() override {refreshCuts();repaint();}
    juce::Rectangle<float> graph() const {return getLocalBounds().toFloat().reduced(12).withTrimmedTop(23).withTrimmedBottom(107);}
    juce::RangedAudioParameter* parameter(int band,const char* field) const {return processor.state.getParameter(processor.eqId(band,field));}
    float value(int band,const char* field) const {auto* p=parameter(band,field);return p->convertFrom0to1(p->getValue());}
    void set(int band,const char* field,float v){auto* p=parameter(band,field);p->setValueNotifyingHost(p->convertTo0to1(v));}
    float xAt(float hz) const {return graph().getX()+graph().getWidth()*std::log(hz/20.0f)/std::log(1000.0f);}
    float yAt(float db) const {return graph().getY()+graph().getHeight()*(18.0f-db)/36.0f;}
    int bandAt(juce::Point<float> point) const{
        int result=-1;
        float best=15.0f;
        for(int band=0;band<7;++band){
            const auto distance=point.getDistanceFrom({xAt(value(band,"Frequency")),yAt(value(band,"Gain"))});
            if(distance<best){best=distance;result=band;}
        }
        return result;
    }
};

struct MainLayout {
    juce::Rectangle<int> oscillators[2], filter, macros, envelope, motion, performance, voice, noise, sub;
};
MainLayout mainLayout(int width,int height){
    const int margin=30,gap=8;
    const int total=width-margin*2;
    const int topHeight=338;
    const int oscillatorWidth=total/3;
    const int top=120;
    MainLayout result;
    result.oscillators[0]={margin,top,oscillatorWidth-gap,topHeight};
    result.oscillators[1]={margin+oscillatorWidth,top,oscillatorWidth-gap,topHeight};
    result.filter={margin+oscillatorWidth*2,top,total-oscillatorWidth*2,topHeight};
    const int lower=top+topHeight+gap;
    const int lowerHeight=height-80-lower;
    result.macros={margin,lower,total,lowerHeight};
    const int modulationWidth=(total-3*gap)/4;
    result.envelope={margin,lower,modulationWidth,lowerHeight-116};
    result.motion={result.envelope.getRight()+gap,lower,modulationWidth*2+gap,lowerHeight-116};
    const int stripY=result.macros.getBottom()-108;
    result.performance={margin,stripY,372,108};
    result.voice={result.performance.getRight()+gap,stripY,402,108};
    result.noise={result.voice.getRight()+gap,stripY,205,108};
    result.sub={result.noise.getRight()+gap,stripY,width-margin-result.noise.getRight()-gap,108};
    return result;
}
juce::Rectangle<int> effectRowBounds(int width,int height,int row){
    const int rowHeight=(height-216)/6;
    return {28,150+row*rowHeight,width-56,rowHeight-5};
}

void drawInset(juce::Graphics& g,juce::Rectangle<float> bounds){
    HardwareTheme::module(g,bounds);
}
}
SpaceInfinityEditor::SpaceInfinityEditor(SpaceInfinityProcessor& p):AudioProcessorEditor(&p),processor(p){
    setLookAndFeel(&hardwareLook);
    const LogoArtwork badge(juce::ImageCache::getFromMemory(Artwork::InfinityMetalBadge_png,Artwork::InfinityMetalBadge_pngSize),true);
    infinityLogo=badge.metal;logoShadow=badge.shadow;logoLight=badge.light;orbitalBrand=juce::ImageCache::getFromMemory(Artwork::OrbitalTranceBrand_png,Artwork::OrbitalTranceBrand_pngSize);

    setResizable(true,true);setResizeLimits(640,layoutHeight()/2,1920,layoutHeight()*3/2);getConstrainer()->setFixedAspectRatio(1280.0/layoutHeight());setSize(1280,layoutHeight());fitToScreen();
    title.setText("INFINITY",juce::dontSendNotification);title.setFont(juce::Font(juce::FontOptions(29.0f,juce::Font::bold).withKerningFactor(.075f)));title.setColour(juce::Label::textColourId,juce::Colour(0xffefe4cb));addAndMakeVisible(title);
    subtitle.setText("POLYPHONIC ANALOGUE SYNTHESIZER",juce::dontSendNotification);subtitle.setFont(juce::Font(juce::FontOptions(8.5f).withKerningFactor(.09f)));subtitle.setColour(juce::Label::textColourId,juce::Colour(0xff9aa0a8));addAndMakeVisible(subtitle);
    refreshPresetMenu();
    presets.setTextWhenNothingSelected("Select a sound");
    presets.setName("Preset selector");
    presets.beforeOpen=[this]{closePopup();};
    presets.onChange=[this]{const auto result=processor.loadBankPreset(presets.getSelectedId()-1);
        if(result.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Preset",result.getErrorMessage());
        else if(keyboardFocusPolicy)keyboardFocusPolicy->restorePlaybackFocus();
        displayedPresetKey=processor.selectedPresetKey();};addAndMakeVisible(presets);
    const auto stepPreset=[this](int direction){
        closePopup();refreshPresetMenu();
        const int count=presets.getNumItems();
        if(count==0)return;
        // Bank loads and host restores can precede the editor's timer refresh.
        // Resolve the actual loaded sound by stable key, never a stale menu row.
        const int current=presets.indexOfItemId(processor.presetBank().indexForKey(processor.selectedPresetKey())+1);
        const int next=current<0 ? (direction>0?0:count-1) : (current+direction+count)%count;
        const auto result=processor.loadBankPreset(presets.getItemId(next)-1);
        refreshPresetMenu();
        if(result.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Preset",result.getErrorMessage());
        else if(keyboardFocusPolicy)keyboardFocusPolicy->restorePlaybackFocus();
    };
    previousPreset.setName("Previous preset");
    nextPreset.setName("Next preset");
    previousPreset.setTooltip("Previous preset");
    nextPreset.setTooltip("Next preset");
    previousPreset.onClick=[stepPreset]{stepPreset(-1);};
    nextPreset.onClick=[stepPreset]{stepPreset(1);};
    addAndMakeVisible(bankButton);bankButton.setTooltip("Save, rename, delete and reorder presets");
    bankButton.onClick=[this]{openPresetManager();};
    addAndMakeVisible(previousPreset);
    addAndMakeVisible(nextPreset);
    undoButton.setName("Undo");
    redoButton.setName("Redo");
    undoButton.setTooltip("Undo the last parameter edit");
    redoButton.setTooltip("Redo the last undone parameter edit");
    const auto changeHistory=[this](bool undo){
        processor.state.copyState();
        if(undo)processor.parameterUndo.undo();
        else processor.parameterUndo.redo();
        undoButton.setEnabled(processor.parameterUndo.canUndo());
        redoButton.setEnabled(processor.parameterUndo.canRedo());
    };
    undoButton.onClick=[changeHistory]{changeHistory(true);};
    redoButton.onClick=[changeHistory]{changeHistory(false);};
    for(auto* button:{&undoButton,&redoButton}){
        button->setEnabled(false);
        addAndMakeVisible(*button);
    }
    addAndMakeVisible(warpA);
    addAndMakeVisible(warpB);
    warpA.onClick=[this]{openPopup(std::make_unique<WarpPanel>(processor,1),warpA.getBounds());};
    warpB.onClick=[this]{openPopup(std::make_unique<WarpPanel>(processor,2),warpB.getBounds());};
    addAndMakeVisible(eqButton);
    eqButton.setTooltip("Open the seven-band parametric EQ");
    eqButton.onClick=[this]{
        openPopup(std::make_unique<EqPanel>(processor),eqButton.getBounds());
    };
    addAndMakeVisible(osc1);
    addAndMakeVisible(osc2);
    oscAttachments[0]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,"osc1Enabled",osc1);
    oscAttachments[1]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,"osc2Enabled",osc2);
    waveform.addItemList(SpaceInfinityProcessor::oscillatorWaves(),1);addAndMakeVisible(waveform);
    waveform.onChange=[this]{repaint();};
    waveAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,"wave",waveform);
    source.addItemList(SpaceInfinityProcessor::sourceNames(),1);
    source.changeItemText(1,"Wavetable");source.setName("Oscillator A source");source.setTooltip("Source for layer A: wavetable, sampled instrument, imported sample or granular sample.");
    addAndMakeVisible(source);
    layerSource.addItemList({"Wavetable","Granular from A","Granular controls..."},1);layerSource.setName("Oscillator B source");layerSource.setTooltip("Layer B uses a wavetable oscillator, or the granular blend of A's sample. Granular mode requires a sampled source on A.");addAndMakeVisible(layerSource);
    layerSource.onChange=[this]{const bool sampled=processor.state.getRawParameterValue("source")->load()>.5f;if(layerSource.getSelectedId()==3){layerSource.setSelectedId(processor.state.getRawParameterValue("sampleOscEnabled")->load()>.5f?1:2,juce::dontSendNotification);openPopup(std::make_unique<samplerui::Controls>(processor,true,true),layerSource.getBounds());return;}if(!sampled){layerSource.setSelectedId(1,juce::dontSendNotification);return;}const bool oscillator=layerSource.getSelectedId()==1;auto* layer=processor.state.getParameter("sampleOscEnabled");layer->beginChangeGesture();layer->setValueNotifyingHost(oscillator?1.f:0.f);layer->endChangeGesture();if(oscillator){auto* enabled=processor.state.getParameter("osc2Enabled");enabled->beginChangeGesture();enabled->setValueNotifyingHost(1);enabled->endChangeGesture();}closePopup();updateSourceControls();resized();};
    sourceAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,"source",source);
    sampleOsc.setName("Sample oscillator layer");sampleOsc.setTooltip("Layer the full oscillator B with the sample. Waveform, pitch, detune, unison, phase, warp, pan, gain, WT position and filter routing remain available.");addAndMakeVisible(sampleOsc);
    sampleOscBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,"sampleOscEnabled",sampleOsc);
    sampleOsc.onClick=[this]{auto* layerParameter=processor.state.getParameter("sampleOscEnabled");layerParameter->setValueNotifyingHost(sampleOsc.getToggleState()?1.0f:0.0f);if(sampleOsc.getToggleState()){auto* a=processor.state.getParameter("osc2Enabled");a->setValueNotifyingHost(1);}closePopup();updateSourceControls();resized();};
    sampleGrains.setTooltip("Granular blend controls are available while oscillator B occupies the right panel.");sampleGrains.onClick=[this]{openPopup(std::make_unique<samplerui::Controls>(processor,true,true),sampleGrains.getBounds());};addAndMakeVisible(sampleGrains);
    sampleGainKnob.initialiseModulation(processor,"sampleGain");sampleGainKnob.setName("Sample gain");sampleGainKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);sampleGainKnob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,62,16);sampleGainKnob.setDoubleClickReturnValue(true,0);addAndMakeVisible(sampleGainKnob);sampleGainBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"sampleGain",sampleGainKnob);sampleGainKnob.textFromValueFunction=[](double value){return juce::String(value,1)+" dB";};sampleGainKnob.updateText();sampleGainLabel.setText("SAMPLE GAIN",juce::dontSendNotification);sampleGainLabel.setFont(instrument::body(9));sampleGainLabel.setJustificationType(juce::Justification::centred);addAndMakeVisible(sampleGainLabel);
    samplePanKnob.initialiseModulation(processor,"samplePan");
    samplePanKnob.setName("Sample pan");
    samplePanKnob.setTooltip("Pan the sample independently of Oscillator B.");
    samplePanKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    samplePanKnob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,42,16);
    samplePanKnob.setDoubleClickReturnValue(true,0);
    samplePanKnob.textFromValueFunction=[](double value){
        return std::abs(value)<.005?juce::String("C"):juce::String(std::abs(value)*100,0)+(value<0?" L":" R");
    };
    samplePanKnob.valueFromTextFunction=[](const juce::String& text){
        return text.containsIgnoreCase("C")?0:text.getDoubleValue()*(text.containsIgnoreCase("L")?-1:1)/100;
    };
    samplePanBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"samplePan",samplePanKnob);
    samplePanKnob.updateText();
    addAndMakeVisible(samplePanKnob);
    samplePanLabel.setText("PAN",juce::dontSendNotification);
    samplePanLabel.setFont(instrument::body(9));
    samplePanLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(samplePanLabel);
    sampleRoot.initialiseModulation(processor,"sampleRoot");sampleRoot.setSliderStyle(juce::Slider::IncDecButtons);
    sampleRoot.setTextBoxStyle(juce::Slider::TextBoxLeft,false,68,24);
    sampleRoot.setTooltip("Root MIDI note for a single WAV. For an SFZ instrument, 60 keeps its mapped roots; changing this transposes the whole map.");
    addAndMakeVisible(sampleRoot);
    rootAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"sampleRoot",sampleRoot);
    addAndMakeVisible(importButton);
    importButton.onClick=[this]{
        sampleChooser=std::make_unique<juce::FileChooser>("Choose a WAV sample or SFZ instrument",juce::File{},"*.wav;*.sfz");
        const juce::Component::SafePointer<SpaceInfinityEditor> editor(this);
        sampleChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
            [editor](const juce::FileChooser& chooser){
                if(editor==nullptr||chooser.getResult()==juce::File{})return;
                const auto result=editor->processor.importSample(chooser.getResult(),true);
                if(result.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Sample import",result.getErrorMessage());
                else editor->importButton.setTooltip(chooser.getResult().getFileName()+(editor->processor.importedSampleRegions()>0?" · "+juce::String(editor->processor.importedSampleRegions())+" mapped regions":""));
            });
    };
    auto bindChoice=[this](juce::ComboBox& box,const char* id,const juce::StringArray& labels){
        box.addItemList(labels,1);
        addAndMakeVisible(box);
        fxChoices.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,id,box));
    };
    motionShape.addItemList(SpaceInfinityProcessor::motionNames(),1);
    motionShape.setTextWhenNothingSelected("Choose a shape");
    motionShape.setTooltip("Load a starting shape, then drag across the graph to edit it.");
    motionShape.onChange=[this]{processor.loadLfoShape(selectedLfo,motionShape.getSelectedId()-1);};
    addAndMakeVisible(motionShape);
    const char* lengths[]={"1 bar","2 bars","4 bars","8 bars","1/2 bar","1/4 bar","1/8 bar","1/16 bar"};
    for(const int choice:{7,6,5,4,0,1,2,3})motionBars.addItem(lengths[choice],choice+1);
    addAndMakeVisible(motionBars);
    lfoSync.addItemList({"Hz","BPM"},1);
    lfoSync.onChange=[this]{updateLfoRateVisibility();};
    lfoMode.addItemList({"Free","Retrigger","One-shot"},1);
    addAndMakeVisible(lfoSync);
    addAndMakeVisible(lfoMode);
    for(auto* button:{&lfoPower,&vibratoPower,&longEnvelope})addAndMakeVisible(*button);
    lfoPower.setName("Selected LFO enabled");vibratoPower.setName("Legacy vibrato enabled");longEnvelope.setName("Long envelope x3");
    lfoPower.setTooltip("Bypass the selected LFO, preserving its shape and routes.");
    vibratoPower.setTooltip("Bypass the separate legacy vibrato/filter LFO.");
    longEnvelope.setTooltip("Multiply amp attack and release times by three.");
    vibratoPowerBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,"vibratoEnabled",vibratoPower);
    longEnvelopeBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,"ampLong",longEnvelope);
    lfoSpeed.setSliderStyle(juce::Slider::LinearHorizontal);
    lfoSpeed.setTextBoxStyle(juce::Slider::TextBoxRight,false,59,21);
    addAndMakeVisible(lfoSpeed);
    motionDepth.setSliderStyle(juce::Slider::LinearHorizontal);
    motionDepth.setTextBoxStyle(juce::Slider::TextBoxRight,false,43,20);
    motionDepth.setTooltip("Motion amount to filter cutoff");
    addAndMakeVisible(motionDepth);
    motionDepthAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"motionDepth",motionDepth);
    motionDepth.setDoubleClickReturnValue(true,0.0);
    showPercent(motionDepth);
    for(size_t i=0;i<motionPoints.size();++i){
        auto& point=motionPoints[i];
        point.setSliderStyle(juce::Slider::LinearVertical);
        point.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
        point.setTooltip("Motion point "+juce::String(int(i+1)));
        point.setColour(juce::Slider::thumbColourId,juce::Colour(0xffd78e3f));
        point.setColour(juce::Slider::trackColourId,juce::Colours::transparentBlack);
        point.setColour(juce::Slider::backgroundColourId,juce::Colours::transparentBlack);
        point.onValueChange=[this]{repaint();};
        point.setVisible(false);
        lfoPointBindings[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,SpaceInfinityProcessor::lfoPointId(0,int(i)),point);
    }
    const auto names=SpaceInfinityProcessor::macroNames();
    for(size_t i=0;i<macros.size();++i){
        const auto suffix=juce::String(int(i));
        auto& macro=macros[i];
        macro.setName(names[int(i)]);
        macro.setTooltip(names[int(i)]);
        macro.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        macro.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
        macro.setDoubleClickReturnValue(true,0.0);
        macro.onDragStart=[this,i]{selectedSource=int(i);refreshModulationIndicators();repaint();};
        addAndMakeVisible(macro);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"macro"+suffix,macro));

    }
    bindLfoControls();
    bindChoice(waveform2,"osc2Wave",SpaceInfinityProcessor::oscillatorWaves(true));
    noiseType.initialise(processor);addAndMakeVisible(noiseType);
    noiseLevel.initialiseModulation(processor,"noiseLevel");noiseLevel.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);noiseLevel.setName("Noise level");
    noiseLevel.setTextBoxStyle(juce::Slider::TextBoxBelow,false,56,15);
    noiseLevel.setTooltip("Noise level. Zero turns noise off; Shift-drag for fine adjustment.");noiseLevel.textFromValueFunction=[](double v){return juce::String(v*100,1)+" %";};noiseLevel.setPopupDisplayEnabled(true,true,this);
    addAndMakeVisible(noiseLevel);noiseHeader.setText("NOISE",juce::dontSendNotification);noiseLevelLabel.setText("LEVEL",juce::dontSendNotification);noiseLevelLabel.setJustificationType(juce::Justification::centred);noiseLevelLabel.setFont(instrument::body(9));addAndMakeVisible(noiseHeader);addAndMakeVisible(noiseLevelLabel);
    attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"noiseLevel",noiseLevel));
    noiseLevel.textFromValueFunction=[](double v){return juce::String(v*100,1)+" %";};noiseLevel.updateText();
    noiseOpen.setName("Noise controls");subOpen.setName("Sub controls");addAndMakeVisible(noiseOpen);addAndMakeVisible(subOpen);
    noiseOpen.onClick=[this]{openPopup(std::make_unique<NoiseControlsPanel>(processor),noiseOpen.getBounds());};
    subOpen.onClick=[this]{auto panel=std::make_unique<SubPanel>(processor);panel->setOscillatorControlsEnabled(processor.state.getRawParameterValue("source")->load()<.5f||processor.state.getRawParameterValue("sampleOscEnabled")->load()>.5f);panel->setSize(310,130);openPopup(std::move(panel),subOpen.getBounds());};

    melt.initialiseModulation(processor,"oscMelt");melt.setName("Oscillator melt");melt.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);melt.setTextBoxStyle(juce::Slider::TextBoxBelow,false,56,16);melt.setPopupDisplayEnabled(true,true,this);melt.setMouseDragSensitivity(350);melt.setDoubleClickReturnValue(true,0);melt.setTooltip("MELT brings both synth oscillators through shared harmonic saturation and gently unifies their stereo image. Keeps tuning; zero restores the original sound. Use both oscillators.");attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"oscMelt",melt));melt.textFromValueFunction=[](double value){return juce::String(value*100,1)+"%";};melt.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};melt.updateText();addAndMakeVisible(melt);meltLabel.setText("OSC MELT",juce::dontSendNotification);meltLabel.setJustificationType(juce::Justification::centred);meltLabel.setFont(instrument::body(9));addAndMakeVisible(meltLabel);
    for(int i=0;i<3;++i){samplerLabels[size_t(i)].setText(i==0?"START":i==1?"END":"ROOT",juce::dontSendNotification);samplerLabels[size_t(i)].setFont(instrument::body(8.5f));addAndMakeVisible(samplerLabels[size_t(i)]);}
    const char* oscIds[]={"osc1Tune","osc1Width","osc2Tune","osc2Width"};
    for(size_t i=0;i<oscillatorSliders.size();++i){
        auto& slider=oscillatorSliders[i];
        slider.initialiseModulation(processor,oscIds[i]);slider.setName(i%2==0?"Fine tune":"Stereo width");
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,68,18);
        slider.setTooltip(i%2==0?"Fine tune in cents":"Stereo width");
        addAndMakeVisible(slider);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,oscIds[i],slider));
        slider.setDoubleClickReturnValue(true,0.0);
        if(i%2!=0)showPercent(slider);
        else{
            slider.textFromValueFunction=[](double value){return juce::String(value,1)+" ct";};
            slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};
            slider.updateText();
        }
    }
    if(processor.state.getRawParameterValue("modernUnison")->load()<.5f)for(int i=0;i<2;++i){auto* param=processor.state.getParameter("osc"+juce::String(i+1)+"Detune");const float amount=processor.state.getRawParameterValue("detune")->load()*processor.state.getRawParameterValue("osc"+juce::String(i+1)+"Spread")->load()/.04f;param->setValueNotifyingHost(juce::jlimit(0.0f,1.0f,amount));}
    const char* toneIds[]{"osc1Detune","osc1Blend","osc2Detune","osc2Blend"};
    for(size_t i=0;i<unisonTone.size();++i){auto& slider=unisonTone[i];slider.initialiseModulation(processor,toneIds[i]);slider.setName(i%2==0?"Oscillator detune":"Unison blend");
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,56,18);addAndMakeVisible(slider);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,toneIds[i],slider));slider.setDoubleClickReturnValue(true,i%2?.75:.2);
        if(i%2)showPercent(slider);else{slider.textFromValueFunction=[](double v){return juce::String(v,2);};slider.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue();};slider.updateText();}slider.setMouseDragSensitivity(300);
        if(i%2==0){slider.onDragStart=[this]{processor.state.getParameter("modernUnison")->setValueNotifyingHost(1);};slider.onValueChange=[this,&slider]{if(slider.hasKeyboardFocus(true))processor.state.getParameter("modernUnison")->setValueNotifyingHost(1);};}
        slider.setTooltip(i%2?"Updated unison: 75% gives equal voice levels; only applies above two voices. Legacy sessions retain their previous blend law.":"Independent detune amount for this oscillator. Shift-drag for fine control.");
    }
    for(size_t i=0;i<unisonSliders.size();++i){
        auto& slider=unisonSliders[i];
        slider.initialiseModulation(processor,i==0?"osc1Unison":"osc2Unison");slider.setName("Unison voices");
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,42,18);
        slider.setTooltip("Unison voices (1–16)");
        addAndMakeVisible(slider);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.state,i==0?"osc1Unison":"osc2Unison",slider));
    }
    const char* octaveIds[]={"masterOctave","osc1Octave","osc2Octave"};
    const char* octaveNames[]={"Master octave","Osc 1 octave","Osc 2 octave"};
    for(size_t i=0;i<octaveControls.size();++i){
        auto& control=octaveControls[i];
        control.initialiseModulation(processor,octaveIds[i]);control.setSliderStyle(juce::Slider::IncDecButtons);
        control.setTextBoxStyle(juce::Slider::TextBoxLeft,false,23,17);
        control.setName(octaveNames[i]);
        control.setTooltip(octaveNames[i]);
        addAndMakeVisible(control);
        octaveBindings[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,octaveIds[i],control);
    }
    for(int i=0;i<2;++i){
        auto& semi=semitoneControls[size_t(i)];const auto id="osc"+juce::String(i+1)+"Semitone";
        semi.initialiseModulation(processor,id);semi.setName("Osc "+juce::String(i+1)+" semitone");
        semi.setSliderStyle(juce::Slider::IncDecButtons);semi.setIncDecButtonsMode(juce::Slider::incDecButtonsDraggable_Vertical);
        semi.setTextBoxStyle(juce::Slider::TextBoxLeft,false,57,20);semi.setMouseDragSensitivity(280);semi.setDoubleClickReturnValue(true,0);
        semi.textFromValueFunction=[](double v){return juce::String("SEMI ")+(v>0?"+":"")+juce::String(int(v));};
        semi.valueFromTextFunction=[](const juce::String& t){return t.retainCharacters("-+0123456789").getDoubleValue();};semi.updateText();
        semi.setTooltip("Transpose in exact semitone steps, -12 to +12. +7 is a fifth. Combine with OCT for larger intervals; double-click resets to zero.");addAndMakeVisible(semi);
        semitoneBindings[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,semi);
        auto& oct=octaveControls[size_t(i+1)];oct.setTextBoxStyle(juce::Slider::TextBoxLeft,false,45,20);
        oct.textFromValueFunction=[](double v){return juce::String("OCT ")+(v>0?"+":"")+juce::String(int(v));};oct.valueFromTextFunction=[](const juce::String& t){return t.retainCharacters("-+0123456789").getDoubleValue();};oct.updateText();
    }
    bindChoice(voiceMode,"voiceMode",{"Poly","Mono","Legato"});
    filterMode.addItemList(SpaceInfinityProcessor::filterNames(),1);addAndMakeVisible(filterMode);
    filterMode.setSelectedItemIndex(processor.filterSelection(),juce::dontSendNotification);
    filterMode.onChange=[this]{const int type=filterMode.getSelectedItemIndex();if(type<0)return;const auto set=[this](const char* id,float value){auto* parameter=processor.state.getParameter(id);parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(value));parameter->endChangeGesture();};if(type<7)set("filterMode",float(type));set("characterFilterMode",type>=7?float(type-6):0);};
    filterDisplay=std::make_unique<filterui::FilterDisplay>(processor,[this](std::unique_ptr<juce::Component> content,juce::Rectangle<int> target){openPopup(std::move(content),getLocalArea(filterDisplay.get(),target));});addAndMakeVisible(*filterDisplay);filterToneControl=std::make_unique<filterui::ToneControl>(processor);addAndMakeVisible(*filterToneControl);
    for(int i=0;i<2;++i){samplerControls[size_t(i)]=std::make_unique<samplerui::Controls>(processor,i==1,false,[this,i](std::unique_ptr<juce::Component> content,juce::Rectangle<int> target){openPopup(std::move(content),getLocalArea(samplerControls[size_t(i)].get(),target));});addAndMakeVisible(*samplerControls[size_t(i)]);}
    addAndMakeVisible(lifeButton);lifeButton.setName("Advanced voice settings");
    lifeButton.setTooltip("Voice Life and Note Morph: specialist per-note motion and oscillator transition.");
    lifeButton.onClick=[this]{
        juce::PopupMenu menu;
        menu.addItem(1,"Voice life");
        menu.addItem(2,"Note morph",processor.state.getRawParameterValue("source")->load()<.5f);
        const juce::Component::SafePointer<SpaceInfinityEditor> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&lifeButton),[safe](int action){
            if(!safe)return;
            if(action==1)safe->openPopup(std::make_unique<samplerui::LifeControl>(safe->processor),safe->lifeButton.getBounds());
            if(action==2)safe->openPopup(std::make_unique<samplerui::OscillatorTransition>(safe->processor),safe->lifeButton.getBounds());
        });
    };
    filterMode.setTooltip("Analogue ZDF is a four-pole nonlinear low-pass. Acid Resonant keeps the moving squelch prominent for cutoff automation; adjust Resonance, Filter Env Amount and Pre Drive.");
    analogueCharacter.initialiseModulation(processor,"analogueCharacter");analogueCharacter.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    analogueCharacter.setTextBoxStyle(juce::Slider::TextBoxBelow,false,70,18);
    analogueCharacter.setDoubleClickReturnValue(true,0.0);
    analogueCharacter.setTooltip("Analogue character: gentle drift, soft saturation and smoother oscillator edges.");
    analogueCharacter.setName("Analogue character");
    addAndMakeVisible(analogueCharacter);
    attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.state,"analogueCharacter",analogueCharacter));
    showPercent(analogueCharacter);
    preDrive.initialiseModulation(processor,"filterInputDrive");preDrive.setName("Pre-filter drive");preDrive.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);preDrive.setTextBoxStyle(juce::Slider::TextBoxBelow,false,70,16);preDrive.setMouseDragSensitivity(350);preDrive.setDoubleClickReturnValue(true,0);preDrive.setTooltip("Drive into the filter before resonance; distinct from the output saturation DRIVE.");attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"filterInputDrive",preDrive));showPercent(preDrive);addAndMakeVisible(preDrive);preDriveLabel.setText("PRE DRIVE",juce::dontSendNotification);preDriveLabel.setJustificationType(juce::Justification::centred);addAndMakeVisible(preDriveLabel);
    portamento.initialiseModulation(processor,"glideTime");portamento.setName("Portamento time");portamento.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);portamento.setTextBoxStyle(juce::Slider::TextBoxBelow,false,65,16);configureTimeKnob(portamento);portamento.setDoubleClickReturnValue(true,0);portamento.textFromValueFunction=[](double v){return juce::String(v*1000,1)+" ms";};portamento.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/(t.containsIgnoreCase("s")&&!t.containsIgnoreCase("ms")?1:1000);};portamento.setTooltip("Portamento / glide for oscillators and samples. Mono slides between notes; Legato slides on overlap. Adjusting in Poly selects Mono for samples or Legato for oscillators. Displayed time is the full glide duration, with a gentle curve and no overshoot. Zero gives instant pitch. Shift-drag for fine control.");portamento.onDragStart=[this]{auto* mode=processor.state.getParameter("voiceMode");if(mode->convertFrom0to1(mode->getValue())<.5f)mode->setValueNotifyingHost(mode->convertTo0to1(processor.state.getRawParameterValue("source")->load()>.5f?1:2));};attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"glideTime",portamento));configureTimeKnob(portamento);{auto range=portamento.getNormalisableRange();range.setSkewForCentre(.015);portamento.setNormalisableRange(range);}portamento.setMouseDragSensitivity(750);portamento.textFromValueFunction=[](double v){return juce::String(v*1000,1)+" ms";};portamento.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/(t.containsIgnoreCase("s")&&!t.containsIgnoreCase("ms")?1:1000);};portamento.updateText();addAndMakeVisible(portamento);portamentoLabel.setText("PORTAMENTO",juce::dontSendNotification);portamentoLabel.setJustificationType(juce::Justification::centred);portamentoLabel.setFont(instrument::body(9));addAndMakeVisible(portamentoLabel);
    analogueOn.addItemList({"ANALOGUE","DIGITAL"},1);analogueOn.setName("Overall engine mode");analogueOn.setTooltip("Analogue: use character and component variation. Digital: bypass drift, tolerance and analogue colour while retaining filter and envelope settings.");fxChoices.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,"engineMode",analogueOn));addAndMakeVisible(analogueOn);addAndMakeVisible(analogueLabButton);analogueLabButton.onClick=[this]{auto panel=std::make_unique<ExtendedPanel>(processor);panel->selectTab(7);openPopup(std::move(panel),analogueLabButton.getBounds());};addAndMakeVisible(pitchSettings);pitchSettings.setTooltip("Pitch envelope, tuning and MIDI wheel range");pitchSettings.onClick=[this]{auto panel=std::make_unique<ExtendedPanel>(processor);panel->selectTab(8);openPopup(std::move(panel),pitchSettings.getBounds());};

    analogueLabel.setText("ANALOGUE CHARACTER",juce::dontSendNotification);
    analogueLabel.setJustificationType(juce::Justification::centred);
    analogueLabel.setColour(juce::Label::textColourId,juce::Colour(0xffd9d1bb));
    addAndMakeVisible(analogueLabel);
    bindChoice(sampleLoop,"sampleLoop",{"Loop off","Loop on"});
    bindChoice(sampleReverse,"sampleReverse",{"Forward","Reverse"});
    samplePitchButton.setName("Sample pitch controls");
    samplePitchButton.setTooltip("Fine tune, pitch sweep, decay and velocity for sample playback.");
    addAndMakeVisible(samplePitchButton);
    samplePitchButton.onClick=[this]{openPopup(std::make_unique<SamplePitchPanel>(processor),samplePitchButton.getBounds());};
    const char* trimIds[]={"sampleStart","sampleEnd"};
    const char* trimNames[]={"Sample start","Sample end"};
    for(size_t i=0;i<sampleTrim.size();++i){
        auto& trim=sampleTrim[i];trim.initialiseModulation(processor,i==0?"sampleStart":"sampleEnd");
        trim.setName(trimNames[i]);
        trim.setTooltip(trimNames[i]);
        trim.setSliderStyle(juce::Slider::LinearHorizontal);
        trim.setTextBoxStyle(juce::Slider::TextBoxRight,false,44,20);
        addAndMakeVisible(trim);
        trimAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,trimIds[i],trim);
        trim.textFromValueFunction=[](double value){return juce::String(value,2);};
        trim.updateText();
    }
    bindChoice(delaySync,"delaySync",{"Free delay","1/16","1/8","Dotted 1/8","1/4"});
    bindChoice(delayMode,"delayMode",{"Stereo","Ping-pong"});
    bindChoice(reverbSpace,"reverbSpace",{"Room","Plate","Hall"});
    compAmount.setSliderStyle(juce::Slider::LinearHorizontal);
    compAmount.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    compAmount.setTooltip("Multiband compression amount");
    compAmount.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    compAmount.setName("Multiband amount");
    addAndMakeVisible(compAmount);
    compAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"compAmount",compAmount);
    pitchWheel.initialiseModulation(processor,"pitchBend");pitchWheel.setSliderStyle(juce::Slider::LinearVertical);
    pitchWheel.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    pitchWheel.setDoubleClickReturnValue(true,0.0);pitchWheel.setScrollWheelEnabled(false);
    pitchWheel.setName("Pitch Wheel");
    pitchWheel.setTooltip("Automatable Pitch Wheel. Set separate + and - stops beside it (up to 24 semitones). Zero stays centred; releasing springs back to zero. In FL Studio: tweak, then Last tweaked > Create automation clip. Right-click for modulation assignments.");
    addAndMakeVisible(pitchWheel);
    pitchAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,"pitchBend",pitchWheel);
    pitchWheel.textFromValueFunction=[](double value){return juce::String(value,1)+" st";};
    pitchWheel.updateText();
    for(int i=0;i<2;++i){auto& limit=pitchLimits[size_t(i)];const char* id=i==0?"pitchUpLimit":"pitchDownLimit";limit.initialiseModulation(processor,id);limit.setName(i==0?"Pitch up limit":"Pitch down limit");limit.setSliderStyle(juce::Slider::IncDecButtons);limit.setIncDecButtonsMode(juce::Slider::incDecButtonsDraggable_Vertical);limit.setTextBoxStyle(juce::Slider::TextBoxLeft,false,46,20);limit.setMouseDragSensitivity(250);limit.setTooltip(i==0?"Upper pitch-wheel stop, 0 to +24 semitones. Type a value or drag the +/- area vertically.":"Lower pitch-wheel stop, 0 to -24 semitones. Type a value or drag the +/- area vertically.");attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,limit));limit.textFromValueFunction=[i](double value){return (value==0?juce::String{}:juce::String(i==0?"+":"-"))+juce::String(int(value))+" st";};limit.valueFromTextFunction=[](const juce::String& text){return std::abs(text.getDoubleValue());};limit.updateText();addAndMakeVisible(limit);}
    for(auto& limit:pitchLimits)limit.onValueChange=[this]{updatePitchLimits();};updatePitchLimits();sourceHeader.setText("SOURCE",juce::dontSendNotification);sourceHeader.setFont(instrument::body(9));addAndMakeVisible(sourceHeader);

    longEnvelope.onStateChange=[this]{knobs[2].updateText();knobs[3].updateText();repaint();};
    const char* ids[]={"cutoff","res","attack","release","detune","mix","drive","chorus","delay","reverb","lforate","lfodepth","gain","ampDecay","ampSustain","flanger","phaser"};
    const int decimals[]={0,2,3,3,3,2,2,2,2,2,2,2,2,3,2,2,2};
    const char* units[]={" Hz",""," s"," s","","","","","",""," Hz","",""," s","","",""};
    const char* texts[]={"CUTOFF","RESONANCE","ATTACK","RELEASE","GLOBAL DETUNE","A/B BALANCE","DRIVE","CHORUS","DELAY","REVERB","LFO RATE","LFO DEPTH","OUTPUT","DECAY","SUSTAIN","FLANGER","PHASER"};
    for(int i=0;i<17;i++){
        auto& slider=knobs[i];slider.initialiseModulation(processor,ids[i]);slider.setName(texts[i]);slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,70,19);
        if(i==0)slider.setTooltip("Automate Filter Cutoff for acid sweeps. Acid Resonant keeps the moving resonance prominent; Filter Env Amount and Decay shape each note. Shift-drag for fine adjustment.");
        if(i==4)slider.setTooltip("Shared unison detune for both oscillators, scaled by each oscillator's SPREAD control. This does not control volume.");
        slider.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xff6cbce8));slider.setColour(juce::Slider::thumbColourId,juce::Colours::white);
        slider.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffd9d1bb));slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        addAndMakeVisible(slider);
        auto& label=labels[i];label.setText(texts[i],juce::dontSendNotification);label.setJustificationType(juce::Justification::centred);label.setColour(juce::Label::textColourId,juce::Colour(0xffd9d1bb));addAndMakeVisible(label);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,ids[i],slider));
        slider.setNumDecimalPlacesToDisplay(decimals[i]);
        const auto suffix=juce::String(units[i]);
        const int precision=decimals[i];
        slider.textFromValueFunction=[this,i,suffix,precision](double value){
            const double scale=(i==2||i==3)&&longEnvelope.getToggleState()?3.0:1.0;
            return juce::String(value*scale,precision)+suffix;
        };
        if(i==0)slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()*(text.containsIgnoreCase("khz")?1000:1);};
        if(i==2||i==3)slider.valueFromTextFunction=[this](const juce::String& text){return text.getDoubleValue()/(longEnvelope.getToggleState()?3:1);};
        slider.updateText();
        const auto* parameter=processor.state.getParameter(ids[i]);
        slider.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));
        if(i==1||i==5||i==6||i==7||i==8||i==9||i==11||i==12||i==14||i==15||i==16)
            showPercent(slider);
        if(i==2||i==3||i==13||i==14)
            slider.onDragStart=[this]{processor.state.getParameter("ampTimed")->setValueNotifyingHost(1.0f);};
        if(i==0 || i==13){
            juce::NormalisableRange<double> travel(slider.getMinimum(),slider.getMaximum(),slider.getInterval());
            travel.setSkewForCentre(i==0?1000.0:0.45);
            slider.setNormalisableRange(travel);
        }
        if(i==12){
            slider.setSliderStyle(juce::Slider::LinearVertical);
            slider.setColour(juce::Slider::thumbColourId,juce::Colour(0xffd48d42));
            slider.setColour(juce::Slider::trackColourId,juce::Colour(0xff10100f));
            slider.setColour(juce::Slider::backgroundColourId,juce::Colour(0xff4b4742));
        }
        slider.onValueChange=[this]{repaint();};
    }
    for(size_t i=0;i<effectControls.size();++i){
        const auto& definition=effectControls[i];
        auto& control=rackControls[i];
        control.setName(definition.label);
        control.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        control.setTextBoxStyle(juce::Slider::TextBoxBelow,false,74,18);
        control.setTooltip(juce::String(effectRows[size_t(definition.row)])+" "+definition.label);
        addAndMakeVisible(control);
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.state,definition.id,control));
        const auto* parameter=processor.state.getParameter(definition.id);
        control.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));
        if(juce::String(definition.unit)=="%")showPercent(control,definition.minimum<0);
        else{
            const auto unit=juce::String(definition.unit);
            control.textFromValueFunction=[unit](double value){
                return juce::String(value,unit=="Hz"?0:unit=="s"?3:1)+" "+unit;
            };
            control.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};
            control.updateText();
        }
        if(definition.maximum>100){
            auto range=juce::NormalisableRange<double>(control.getMinimum(),control.getMaximum());
            range.setSkewForCentre(juce::String(definition.unit)=="Hz"?1000.0:
                juce::jlimit(control.getMinimum()+0.001,control.getMaximum()-0.001,double(definition.initial)));
            control.setNormalisableRange(range);
        }
        auto& label=rackLabels[i];
        label.setText(definition.label,juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId,juce::Colour(0xffd1c5b6));
        addAndMakeVisible(label);
    }
    for(size_t row=0;row<rackEnabled.size();++row){
        rackEnabled[row].setButtonText(effectRows[row]);
        rackEnabled[row].setTooltip("Enable or bypass "+juce::String(effectRows[row]));
        addAndMakeVisible(rackEnabled[row]);
        rackPower[row]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.state,effectEnableIds[row],rackEnabled[row]);
    }
    eqButton.setButtonText("7-BAND EQ");
    for(auto* child:getChildren())
        if(child->isVisible()&&child!=&title&&child!=&subtitle&&child!=&presets
           &&child!=&previousPreset&&child!=&nextPreset&&child!=&bankButton&&child!=&undoButton&&child!=&redoButton&&child!=&noiseType&&child!=&noiseLevel&&child!=&noiseHeader&&child!=&noiseLevelLabel)mainControls.push_back(child);
    addAndMakeVisible(mainTab);
    addAndMakeVisible(fxTab);
    mainTab.setTooltip("Oscillators, envelopes, Motion, macros and sampler");
    fxTab.setTooltip("Open the effects and equaliser page");
    mainTab.onClick=[this]{showPage(0);};
    fxTab.onClick=[this]{showPage(1);};
    for(size_t target=1;target<modulationBadges.size();++target){
        auto badge=std::make_unique<ModulationBadge>();
        badge->setName("Modulation depth "+processor.macroTargets()[int(target)]);
        badge->getRoute=[this,target](bool select){return routeForTarget(int(target),select);};
        badge->sourceColour=[this,target]{
            const int source=routeSourceForTarget(int(target));
            return juce::Colour(source!=selectedSource?0xff7b8583:source<4?0xff76ceff:source==7?0xff76ceff:0xff76ceff);
        };
        badge->changed=[this]{refreshModulationIndicators();repaint();};
        addChildComponent(*badge);
        modulationBadges[target]=std::move(badge);
    }
    for(size_t osc=0;osc<2;++osc){
        for(auto* button:{&previousWave[osc],&nextWave[osc]})addAndMakeVisible(*button);
        previousWave[osc].setButtonText("<");nextWave[osc].setButtonText(">");
        previousWave[osc].setName("Osc "+juce::String(int(osc+1))+" previous waveform");
        nextWave[osc].setName("Osc "+juce::String(int(osc+1))+" next waveform");
        const auto step=[this,osc](int direction){auto& selector=osc==0?waveform:waveform2;const int count=selector.getNumItems();
            const int index=selector.getSelectedItemIndex();selector.setSelectedItemIndex((index+direction+count)%count,juce::sendNotificationSync);};
        previousWave[osc].onClick=[step]{step(-1);};nextWave[osc].onClick=[step]{step(1);};
        previousWave[osc].setTooltip("Previous oscillator waveform");nextWave[osc].setTooltip("Next oscillator waveform");
    }
    addAndMakeVisible(extendedButton);extendedButton.setTooltip("Expression, wavetable editing, analogue colour and pitch");
    const juce::Component::SafePointer<SpaceInfinityEditor> safeEditor(this);
    extendedButton.onClick=[this]{openPopup(std::make_unique<ExtendedPanel>(processor),extendedButton.getBounds());};
    studioRack=std::make_unique<StudioRack>(processor);addAndMakeVisible(*studioRack);
    gatePage=std::make_unique<rhythmui::GatePage>(processor);addAndMakeVisible(*gatePage);addAndMakeVisible(gateTab);gateTab.onClick=[this]{showPage(2);};arpPanel=std::make_unique<arpui::Panel>(processor);addAndMakeVisible(*arpPanel);addAndMakeVisible(arpTab);arpTab.onClick=[this]{showPage(3);};
    for(int i=0;i<3;++i){
        const auto index=size_t(i);
        auto& lfo=pageLfoSources[index];
        lfo.setButtonText("LFO "+juce::String(i+1)+" +");lfo.description="INFINITY:LFO:"+juce::String(i);
        lfo.onClick=[this,i]{
            auto editor=std::make_unique<LfoPane>(processor,i,[this](std::unique_ptr<juce::Component> c,juce::Component& anchor,juce::Rectangle<int> r){openPopup(std::move(c),getLocalArea(&anchor,r),true);});
            editor->setSize(630,445);openPopup(std::move(editor),pageLfoSources[size_t(i)].getBounds());
        };
        addAndMakeVisible(lfo);
    }
    for(int i=0;i<4;++i){const auto index=size_t(i);
        auto& macro=pageMacroSources[index];
        macro.description="INFINITY:MACRO:"+juce::String(i);
        macro.onClick=[this,i]{getTopLevelComponent()->getProperties().set("selectedModSource",pageMacroSources[size_t(i)].description);repaint();};
        addAndMakeVisible(macro);
        auto& value=pageMacroAmounts[index];const auto id="freeMacro"+juce::String(i);
        value.setName("Preset macro "+juce::String(i+1)+" value");value.setSliderStyle(juce::Slider::LinearHorizontal);
        value.setTextBoxStyle(juce::Slider::TextBoxRight,false,44,20);value.setControlProfile(id,value.getName());
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,value));
        showPercent(value);value.setTooltip("Audition this preset macro here. Drag its name onto a compatible control to assign it.");
        if(auto* p=processor.state.getParameter(id))value.setDoubleClickReturnValue(true,p->convertFrom0to1(p->getDefaultValue()));
        addAndMakeVisible(value);
    }
    pageEnvSource.description="INFINITY:ENV:0";pageEnvSource.setButtonText("AMP ENV +");
    pageEnvSource.onClick=[this]{
        auto editor=std::make_unique<EnvelopePane>(processor,true,[this](std::unique_ptr<juce::Component> c,juce::Component& anchor,juce::Rectangle<int> r){openPopup(std::move(c),getLocalArea(&anchor,r),true);});
        editor->setSize(540,300);openPopup(std::move(editor),pageEnvSource.getBounds());
    };
    addAndMakeVisible(pageEnvSource);
    sampleDisplay=std::make_unique<SamplerDisplay>(processor,false);addAndMakeVisible(*sampleDisplay);
    liveDisplay=std::make_unique<SamplerDisplay>(processor,true);addAndMakeVisible(*liveDisplay);
    title.setVisible(false);subtitle.setVisible(false);
    for(auto* button:{&fitButton,&inspectButton,&helpButton,&compareButton,&keepCompareButton,&sampleAssistButton})addAndMakeVisible(*button);
    const auto preference=processor.presetBank().folder().getChildFile("interface-preferences.xml");
    const auto preferences=juce::XmlDocument::parse(preference);const bool hints=preferences?preferences->getBoolAttribute("helpHints",true):true;
    getProperties().set("infinityHelpHintsEnabled",hints);helpButton.setName("Show help hints");helpButton.setClickingTogglesState(true);helpButton.setToggleState(hints,juce::dontSendNotification);helpButton.setButtonText(hints?"HELP ON":"HELP OFF");helpButton.setTooltip("Show or hide help hints throughout the synth and effects rack.");
    helpButton.onClick=[this,preference]{const bool enabled=helpButton.getToggleState();getProperties().set("infinityHelpHintsEnabled",enabled);helpButton.setButtonText(enabled?"HELP ON":"HELP OFF");controlTips.hideTip();auto xml=juce::XmlDocument::parse(preference);if(!xml||!xml->hasTagName("INFINITY_INTERFACE_PREFERENCES"))xml=std::make_unique<juce::XmlElement>("INFINITY_INTERFACE_PREFERENCES");xml->setAttribute("helpHints",enabled);if(preference.getParentDirectory().createDirectory().wasOk())xml->writeTo(preference);};
    fitButton.setName("Fit interface to screen");fitButton.setTooltip("Fit the complete interface to this display's usable area.");fitButton.onClick=[this]{fitToScreen();};
    inspectButton.setName("Inspect selected parameter modulation");inspectButton.setTooltip("Click a knob, then MOD to inspect its sources, signed amounts and bypass controls.");inspectButton.onClick=[this]{auto id=getTopLevelComponent()->getProperties()["inspectedParameter"].toString();if(!processor.state.getParameter(id))id="cutoff";openPopup(std::make_unique<ModulationInspector>(processor,id),inspectButton.getBounds());};
    polishedSaveButton.setName("Save polished preset");
    polishedSaveButton.setTooltip("Save the current edits and their original preset ID to the chosen folder.");
    polishedSaveButton.onClick=[this]{
        closePopup();
        if(processor.polishedPresetFolder().isDirectory())savePolishedPreset();
        else choosePolishedFolder(true);
    };
    polishedFolderButton.setName("Choose polished preset folder");
    polishedFolderButton.setTooltip("Choose where Save Polished writes your preset files.");
    polishedFolderButton.onClick=[this]{closePopup();choosePolishedFolder(false);};
    for(auto* button:{&polishedSaveButton,&polishedFolderButton})addAndMakeVisible(*button);
    polishedStatus.setFont(instrument::body(10));
    polishedStatus.setColour(juce::Label::textColourId,HardwareTheme::activeLight());
    polishedStatus.setJustificationType(juce::Justification::centredRight);
    polishedStatus.setInterceptsMouseClicks(false,false);
    addAndMakeVisible(polishedStatus);
    sampleAssistButton.setName("Open Sampler Assist");sampleAssistButton.onClick=[this]{openPopup(std::make_unique<SampleAssistPanel>(processor),sampleAssistButton.getBounds());};
    compareButton.setName("Compare original preset");compareButton.setTooltip("Audition the loaded preset, then return to your edited version. Project saves retain your edited version until you choose KEEP.");compareButton.onClick=[this]{closePopup();processor.compareOriginalPreset(!processor.comparingOriginalPreset());refreshPresetMenu();updateSourceControls();resized();};
    keepCompareButton.setName("Keep compared preset version");keepCompareButton.setTooltip("Use the current comparison version as the new editing baseline. This does not overwrite a preset file.");keepCompareButton.onClick=[this]{processor.keepComparedPreset();};

    workbench=std::make_unique<MainWorkbench>(processor,[this](std::unique_ptr<juce::Component> c,juce::Component& anchor,juce::Rectangle<int> r){openPopup(std::move(c),getLocalArea(&anchor,r),true);});addAndMakeVisible(*workbench);filterEnvelope=std::make_unique<EnvelopePane>(processor,false,[this](std::unique_ptr<juce::Component> c,juce::Component& anchor,juce::Rectangle<int> r){openPopup(std::move(c),getLocalArea(&anchor,r),true);});addAndMakeVisible(*filterEnvelope);filterEnvelope->dockAmount(*this);
    subPanel=std::make_unique<SubPanel>(processor);addAndMakeVisible(*subPanel);addAndMakeVisible(masterReadout);addAndMakeVisible(stereoOutputMeter);masterReadout.reset=[this]{clipHold=0;meterHeldPeak=meterPeak;meterPeakHold=0;stereoOutputMeter.resetPeaks();};stereoOutputMeter.onReset=[this]{masterReadout.maximum=masterReadout.peak;clipHold=0;masterReadout.repaint();};
    keyboard=std::make_unique<juce::MidiKeyboardComponent>(processor.keyboardState,juce::MidiKeyboardComponent::horizontalKeyboard);keyboard->setName("Playable piano keyboard");keyboard->setAvailableRange(0,127);keyboard->setLowestVisibleKey(36);keyboard->setKeyWidth(14);keyboard->setWantsKeyboardFocus(false);keyboard->setColour(juce::MidiKeyboardComponent::whiteNoteColourId,juce::Colour(0xffdee6e9));keyboard->setColour(juce::MidiKeyboardComponent::blackNoteColourId,juce::Colour(0xff141a1d));keyboard->setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId,juce::Colour(0xff5e666f));keyboard->setColour(juce::MidiKeyboardComponent::textLabelColourId,juce::Colour(0xff4c5960));keyboard->setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId,juce::Colour(0xff76ceff));keyboard->setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId,juce::Colour(0x3576ceff));addAndMakeVisible(*keyboard);
    for(int i=0;i<2;++i){auto& button=unisonButtons[size_t(i)];button.setButtonText("UNI+");button.setName("Oscillator "+juce::String(i+1)+" unison options");button.setTooltip("Advanced unison: stacking, range, phase, random phase and frame/warp spread");button.onClick=[this,i]{openPopup(std::make_unique<UnisonPanel>(processor,i),unisonButtons[size_t(i)].getBounds());};addAndMakeVisible(button);}
    // Essential oscillator controls are directly bound to the released parameter IDs.
    // Manual unison is enabled only by an explicit mode selection, never by loading a patch.
    for(int i=0;i<2;++i){
        const auto index=size_t(i);
        const auto prefix="osc"+juce::String(i+1);
        auto& warp=warpModes[index];
        warp.addItemList({"Warp Off",i==0?"FM from B":"FM from A","Mirror","PWM","FM from Sub"},1);
        warp.setName("Oscillator "+juce::String(i+1)+" warp mode");warp.setTooltip("Choose the waveform warp. WARP+ opens phase, envelope and capture options.");
        addAndMakeVisible(warp);
        fxChoices.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state,prefix+"Warp",warp));
        auto& amount=warpAmounts[index];
        amount.initialiseModulation(processor,prefix+"WarpAmount");amount.setName("Oscillator "+juce::String(i+1)+" warp amount");
        amount.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);amount.setTextBoxStyle(juce::Slider::TextBoxBelow,false,55,18);
        amount.setDoubleClickReturnValue(true,0.f);amount.setTooltip("Warp intensity. Choose a warp mode first; zero keeps the original waveform.");
        attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,prefix+"WarpAmount",amount));
        showPercent(amount);addAndMakeVisible(amount);
        auto& mode=unisonModes[index];
        mode.addItemList({"Unison Linear","Unison Super","Unison Exp","Unison Inv","Unison Random"},1);
        mode.setTextWhenNothingSelected("Legacy unison");
        mode.setName("Oscillator "+juce::String(i+1)+" unison mode");mode.setTooltip("Choose voice spacing. Selecting a mode enables updated manual unison for both oscillators; UNI+ contains the specialist controls.");
        mode.onChange=[this,i]{
            const int id=unisonModes[size_t(i)].getSelectedId();
            if(id<1)return;
            const auto set=[this](const juce::String& parameter,float value){
                if(auto* p=processor.state.getParameter(parameter)){
                    const auto normalized=p->convertTo0to1(value);
                    if(p->getValue()!=normalized){p->beginChangeGesture();p->setValueNotifyingHost(normalized);p->endChangeGesture();}
                }
            };
            set("osc"+juce::String(i+1)+"UnisonMode",float(id-1));set("manualUnison",1.f);
        };
        addAndMakeVisible(mode);
    }
    warpA.setTooltip("Advanced Warp A: envelope, phase and sample-to-wavetable capture");warpB.setTooltip("Advanced Warp B: envelope and phase");
    for(int i=0;i<2;++i){auto& knob=oscillatorPans[size_t(i)];const auto id="osc"+juce::String(i+1)+"Pan";knob.initialiseModulation(processor,id);knob.setName("Oscillator "+juce::String(i+1)+" pan");knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,55,18);attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,knob));knob.setDoubleClickReturnValue(true,0);knob.textFromValueFunction=[](double v){return std::abs(v)<.005?juce::String("C"):juce::String(std::abs(v)*100,0)+(v<0?" L":" R");};knob.valueFromTextFunction=[](const juce::String& t){return t.containsIgnoreCase("C")?0:t.getDoubleValue()*(t.containsIgnoreCase("L")?-1:1)/100;};knob.updateText();addAndMakeVisible(knob);}
    for(int i=0;i<2;++i){auto& knob=wtPositions[size_t(i)];const juce::String id=i==0?"wavetableScan":"osc2WTPos";knob.initialiseModulation(processor,id);knob.setName("Oscillator "+juce::String(i+1)+" wavetable position");knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,55,18);attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,knob));knob.textFromValueFunction=[this,i](double v){int wave=int(processor.state.getRawParameterValue(i==0?"wave":"osc2Wave")->load());if(i==1)wave=wave==0?int(processor.state.getRawParameterValue("wave")->load()):wave-1;return juce::String(1+v*(wave==30?juce::jmax(0,processor.tableFrameCount()-1):16),1);};knob.valueFromTextFunction=[this,i](const juce::String& text){int wave=int(processor.state.getRawParameterValue(i==0?"wave":"osc2Wave")->load());if(i==1)wave=wave==0?int(processor.state.getRawParameterValue("wave")->load()):wave-1;return (text.getDoubleValue()-1)/juce::jmax(1,wave==30?processor.tableFrameCount()-1:16);};knob.onDragStart=[this]{processor.state.getParameter("independentWTPos")->setValueNotifyingHost(1);};knob.onValueChange=[this,&knob]{if(knob.hasKeyboardFocus(true))processor.state.getParameter("independentWTPos")->setValueNotifyingHost(1);};knob.setMouseDragSensitivity(300);knob.setDoubleClickReturnValue(true,0);knob.setTooltip("Wavetable frame position, starting at frame 1. Drag an LFO or macro here to sweep frames.");knob.updateText();addAndMakeVisible(knob);}
    for(int i=0;i<2;++i){auto& gain=oscillatorGains[size_t(i)];const auto id="osc"+juce::String(i+1)+"Gain";gain.initialiseModulation(processor,id);gain.setName("Oscillator "+juce::String(i+1)+" gain");gain.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,55,18);gain.setMouseDragSensitivity(300);gain.setDoubleClickReturnValue(true,0);attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,gain));gain.textFromValueFunction=[](double v){return juce::String(v,1)+" dB";};gain.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue();};gain.updateText();addAndMakeVisible(gain);gainLabels[size_t(i)].setText("GAIN",juce::dontSendNotification);gainLabels[size_t(i)].setFont(instrument::body(9));gainLabels[size_t(i)].setJustificationType(juce::Justification::centred);addAndMakeVisible(gainLabels[size_t(i)]);}
    const char* routeIds[]{"routeA","routeB","routeSub","routeNoise"};const char* routeNames[]{"A","B","SUB","NOISE"};for(int i=0;i<4;++i){auto& b=filterRoutes[size_t(i)];b.setButtonText(routeNames[i]);b.setTooltip("Route "+juce::String(routeNames[i])+" through the filter; off bypasses the filter.");addAndMakeVisible(b);routeBindings.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,routeIds[i],b));}
    source.onChange=[this]{closePopup();updateSourceControls();resized();};
    updatePage();
    // Text boxes are constructed before their sliders acquire this parent.
    // Refresh cached child artwork once the complete control tree is attached.
    sendLookAndFeelChange();
    keyboardFocusPolicy=std::make_unique<KeyboardFocusPolicy>(*this);
    startTimerHz(30);
}
SpaceInfinityEditor::~SpaceInfinityEditor(){
    stopTimer();
    keyboardFocusPolicy.reset();
    for(auto& binding:octaveBindings)binding.reset();
    closePopup();
    for(size_t point=0;point<motionGestures.size();++point)
        if(motionGestures[point])
            processor.state.getParameter(processor.lfoPointId(selectedLfo,int(point)))->endChangeGesture();
    if(envelopeDrag>=0){
        const char* ids[]={"attack","ampDecay","release"};
        processor.state.getParameter(ids[envelopeDrag])->endChangeGesture();
        if(envelopeDrag==1)processor.state.getParameter("ampSustain")->endChangeGesture();
    }
    setLookAndFeel(nullptr);
}
void SpaceInfinityEditor::openPopup(std::unique_ptr<juce::Component> content,juce::Rectangle<int> target,bool physical){
    closePopup();
    const auto popupName=content->getName();
    if(ModulationPopupContent::hasDestination(*content))content=std::make_unique<ModulationPopupContent>(std::move(content));
    const juce::Component::SafePointer<SpaceInfinityEditor> safe(this);
    popupAnchor=physical?target.toFloat().transformedBy(interfaceTransform().inverted()):target.toFloat();
    popupContent=std::make_unique<PopupSurface>(std::move(content),getWidth()-64,getHeight()-64,[safe]{if(safe)safe->closePopup();},popupName);
    popup=std::make_unique<juce::CallOutBox>(*popupContent,popupAnchor.transformedBy(interfaceTransform()).toNearestInt(),this);
    popup->setAlwaysOnTop(true);popup->toFront(false);popup->enterModalState(false,nullptr,false);
    refreshModulationIndicators();
}
void SpaceInfinityEditor::dismissPopupsFor(juce::Component* keep){
    std::vector<juce::Component::SafePointer<ModSlider>> controls;
    const auto collect=[&](auto&& self,juce::Component& c)->void{if(auto* slider=dynamic_cast<ModSlider*>(&c))controls.emplace_back(slider);for(auto* child:c.getChildren())self(self,*child);};collect(collect,*this);
    for(auto& slider:controls)if(slider)slider->closeAmountPopup(keep);
    std::vector<juce::Component::SafePointer<juce::Component>> nestedHosts;const auto hosts=[&](auto&& self,juce::Component& c)->void{for(auto* child:c.getChildren()){if(dynamic_cast<PopupHost*>(child))nestedHosts.emplace_back(child);self(self,*child);}};hosts(hosts,*this);for(auto& c:nestedHosts)if(c)if(auto* host=dynamic_cast<PopupHost*>(c.getComponent()))host->dismissPopupsFor(keep);
    if(!keep||!(popupContent&&(keep==popupContent.get()||popupContent->isParentOf(keep)))){popup.reset();popupContent.reset();}
}
void SpaceInfinityEditor::closePopup(){
    const bool wasOpen=popup!=nullptr;
    dismissPopupsFor(nullptr);juce::PopupMenu::dismissAllActiveMenus();
    if(wasOpen&&keyboardFocusPolicy)keyboardFocusPolicy->restorePlaybackFocus();
}
void SpaceInfinityEditor::openPresetManager(){
    processor.presetBank().reload();if(processor.bundledPresetError.isNotEmpty())processor.ensureBundledPresets();refreshPresetMenu();
    const juce::Component::SafePointer<SpaceInfinityEditor> safe(this);
    openPopup(std::make_unique<PresetPanel>(processor,
        [safe]{if(safe!=nullptr)safe->refreshPresetMenu();},
        [safe]{if(safe!=nullptr&&safe->keyboardFocusPolicy)safe->keyboardFocusPolicy->restorePlaybackFocus();}),
        bankButton.getBounds());
}
void SpaceInfinityEditor::choosePolishedFolder(bool exportAfterSelection){
    if(polishedFolderChooser)return;
    const auto current=processor.polishedPresetFolder();
    const auto initial=current.isDirectory()?current:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    polishedFolderChooser=std::make_unique<juce::FileChooser>("Choose polished preset folder",initial);
    const juce::Component::SafePointer<SpaceInfinityEditor> safe(this);
    const auto pendingKey=processor.selectedPresetKey();
    polishedFolderChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,
        [safe,exportAfterSelection,pendingKey](const juce::FileChooser& chooser){
            if(!safe)return;
            const auto picked=chooser.getResult();
            safe->polishedFolderChooser.reset();
            if(picked==juce::File{}){
                if(safe->keyboardFocusPolicy)safe->keyboardFocusPolicy->restorePlaybackFocus();
                return;
            }
            const auto result=safe->processor.setPolishedPresetFolder(picked);
            if(result.failed()){
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Polished presets",result.getErrorMessage());
                return;
            }
            if(exportAfterSelection&&pendingKey==safe->processor.selectedPresetKey()){
                safe->savePolishedPreset();
                return;
            }
            safe->polishedStatus.setText("Folder set: "+picked.getFileName(),juce::dontSendNotification);
            if(safe->keyboardFocusPolicy)safe->keyboardFocusPolicy->restorePlaybackFocus();
        });
}
void SpaceInfinityEditor::savePolishedPreset(){
    const auto result=processor.exportPolishedPreset();
    if(result.failed()){
        polishedStatus.setText({},juce::dontSendNotification);
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Polished presets",result.getErrorMessage());
        return;
    }
    polishedStatus.setText("Saved "+processor.state.state.getProperty("presetDisplayName").toString(),juce::dontSendNotification);
    if(keyboardFocusPolicy)keyboardFocusPolicy->restorePlaybackFocus();
}
void SpaceInfinityEditor::refreshPresetMenu(){
    presets.clear(juce::dontSendNotification);
    const auto& entries=processor.presetBank().entries();std::vector<int> order;for(size_t i=0;i<entries.size();++i)order.push_back(int(i));
    // One heading per sound type, retaining the stored index as the item ID.
    PresetLibrary::groupBrowseIndices(entries,order);
    juce::String category;for(auto i:order){const auto role=PresetLibrary::browseCategory(entries[size_t(i)].category);if(!role.equalsIgnoreCase(category)){category=role;presets.addSectionHeading(category);}presets.addItem(entries[size_t(i)].name,i+1);}
    presets.setTooltip(processor.state.state.getProperty("factoryReference").toString()+"\n"+processor.state.state.getProperty("factoryDescription").toString());
    displayedPresetKey=processor.selectedPresetKey();const int index=processor.presetBank().indexForKey(displayedPresetKey);
    if(index>=0)presets.setSelectedId(index+1,juce::dontSendNotification);else if(processor.state.state.getProperty("presetDisplayName").toString().isNotEmpty())presets.setText(processor.state.state.getProperty("presetDisplayName").toString(),juce::dontSendNotification);
}
void SpaceInfinityEditor::updateSourceControls(){
    const bool sampled=processor.state.getRawParameterValue("source")->load()>.5f;
    const bool mapped=sampled&&processor.importedSampleRegions()>0;
    source.changeItemText(4,mapped?"Mapped instrument":"Imported WAV");source.changeItemText(5,mapped?"Granular instrument":"Granular WAV");
    sampleAssistButton.setVisible(!fxPage&&processor.state.getRawParameterValue("source")->load()>0);
    for(auto* c:std::array<juce::Component*,4>{&noiseHeader,&noiseLevelLabel,&noiseType,&noiseLevel})c->setVisible(!fxPage);
    noiseOpen.setVisible(!fxPage);subOpen.setVisible(!fxPage);
    const bool layer=sampled&&processor.state.getRawParameterValue("sampleOscEnabled")->load()>.5f;
    knobs[5].setEnabled(!sampled);labels[5].setEnabled(!sampled);
    const bool both=!sampled&&processor.state.getRawParameterValue("osc1Enabled")->load()>.5f&&processor.state.getRawParameterValue("osc2Enabled")->load()>.5f;
    melt.setEnabled(both);meltLabel.setEnabled(both);
    const bool analog=processor.state.getRawParameterValue("engineMode")->load()<.5f;analogueCharacter.setEnabled(analog);analogueLabel.setEnabled(analog);
    knobs[5].setTooltip(sampled?"Sample and Oscillator B use their independent gain controls.":"Balance oscillator A against oscillator B.");
    for(auto* control:std::array<juce::Component*,2>{&noiseLevel,&noiseType})control->setEnabled(!sampled||layer);noiseOpen.setEnabled(!sampled||layer);
    filterRoutes[0].setButtonText(sampled?(filterRoutes[0].getWidth()<70?"S":"SMP"):"A");filterRoutes[0].setTooltip(sampled?"Route the sample through the filter. Off preserves full-range sample playback.":"Route oscillator A through the filter.");
    source.setVisible(!fxPage);layerSource.setVisible(!fxPage);sourceHeader.setVisible(false);layerSource.setItemEnabled(2,sampled);layerSource.setItemEnabled(3,sampled);layerSource.setSelectedId(!sampled||layer?1:2,juce::dontSendNotification);sampleOsc.setVisible(false);sampleGrains.setVisible(false);
    for(auto* c:std::array<juce::Component*,5>{&sampleGainKnob,&sampleGainLabel,&samplePanKnob,&samplePanLabel,&samplePitchButton}){
        c->setVisible(!fxPage&&sampled);
        if(!fxPage&&sampled)c->toFront(false);
    }
    if(liveDisplay)liveDisplay->setVisible(!fxPage&&sampled&&!layer);
    for(int i=0;i<2;++i){const bool oscillator=!fxPage&&(!sampled||(i==1&&layer));
        for(auto* c:std::array<juce::Component*,13>{i==0?static_cast<juce::Component*>(&osc1):&osc2,i==0?static_cast<juce::Component*>(&warpA):&warpB,i==0?static_cast<juce::Component*>(&waveform):&waveform2,&unisonButtons[size_t(i)],&previousWave[size_t(i)],&nextWave[size_t(i)],&oscillatorSliders[size_t(i*2)],&oscillatorSliders[size_t(i*2+1)],&unisonTone[size_t(i*2)],&unisonTone[size_t(i*2+1)],&unisonSliders[size_t(i)],&wtPositions[size_t(i)],&oscillatorGains[size_t(i)]})c->setVisible(oscillator);
        const auto index=size_t(i);
        oscillatorPans[index].setVisible(oscillator);gainLabels[index].setVisible(oscillator);
        warpModes[index].setVisible(oscillator);warpAmounts[index].setVisible(oscillator);unisonModes[index].setVisible(oscillator);
        if(oscillator){
            const auto prefix="osc"+juce::String(i+1);
            const bool manual=processor.state.getRawParameterValue("manualUnison")->load()>.5f;
            const int selected=manual?int(processor.state.getRawParameterValue(prefix+"UnisonMode")->load())+1:0;
            if(unisonModes[index].getSelectedId()!=selected)unisonModes[index].setSelectedId(selected,juce::dontSendNotification);
            warpAmounts[index].setEnabled(processor.state.getRawParameterValue(prefix+"Warp")->load()>0);
        }
        if(samplerControls[size_t(i)])samplerControls[size_t(i)]->setVisible(!fxPage&&sampled&&(i==0||!layer));
    }
    if(!fxPage){
        const auto sampleArea=mainLayout(layoutWidth(),layoutHeight()).oscillators[0];
        const int waveRow=sampleArea.getBottom()-176;
        if(sampled){
            importButton.setBounds(sampleArea.getRight()-102,waveRow+3,48,18);
            importButton.setButtonText("LOAD");
            warpA.setButtonText("WARP");warpA.setBounds(sampleArea.getRight()-50,waveRow+3,38,18);
            warpA.setVisible(true);
            warpA.toFront(false);
        }else{
            const auto region=sampleArea.reduced(8);
            warpA.setButtonText("WARP+");warpA.setBounds(region.getX()+134,region.getY()+155,54,22);
        }
    }
    for(int i=0;i<2;++i){octaveControls[size_t(i+1)].setVisible(!fxPage);semitoneControls[size_t(i)].setVisible(!fxPage);}
    if(subPanel){subPanel->setVisible(!fxPage);subPanel->setOscillatorControlsEnabled(!sampled||layer);}
    updateSamplerOctaves();
}
void SpaceInfinityEditor::updatePitchLimits(){pitchWheel.setTravel(pitchLimits[1].getValue(),pitchLimits[0].getValue());}
void SpaceInfinityEditor::updateSamplerOctaves(){
    const bool sampled=processor.state.getRawParameterValue("source")->load()>.5f;
    const bool layer=sampled&&processor.state.getRawParameterValue("sampleOscEnabled")->load()>.5f;
    if(sampled==sampledOctaveBindings&&layer==layerOctaveBindings)return;sampledOctaveBindings=sampled;layerOctaveBindings=layer;
    for(int i=1;i<3;++i){octaveBindings[size_t(i)].reset();const auto id=sampled?(i==1?"sampleOctave":layer?"osc2Octave":"grainOctave"):(i==1?"osc1Octave":"osc2Octave");auto& control=octaveControls[size_t(i)];control.initialiseModulation(processor,id);control.setName(sampled?(i==1?"Sampler octave":layer?"Osc 2 octave":"Granular layer octave"):(i==1?"Osc 1 octave":"Osc 2 octave"));control.setTooltip(control.getName());octaveBindings[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,control);}
    for(int i=0;i<2;++i){
        semitoneBindings[size_t(i)].reset();const auto id=sampled?(i==0?"sampleSemitone":layer?"osc2Semitone":"grainSemitone"):(i==0?"osc1Semitone":"osc2Semitone");
        auto& control=semitoneControls[size_t(i)];control.initialiseModulation(processor,id);
        control.setName(sampled?(i==0?"Sampler semitone":layer?"Osc 2 semitone":"Granular layer semitone"):(i==0?"Osc 1 semitone":"Osc 2 semitone"));
        control.setTooltip(control.getName()+". Exact -12 to +12 semitone steps. Combine with OCT for larger intervals; double-click resets. Granular layer tuning is relative to the primary sample.");
        semitoneBindings[size_t(i)]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state,id,control);
    }
}
void SpaceInfinityEditor::refreshFxSources(){
    const bool rack=fxPage;
    const auto selected=getTopLevelComponent()->getProperties()["selectedModSource"].toString();
    pageEnvSource.setVisible(rack);pageEnvSource.setToggleState(selected==pageEnvSource.description,juce::dontSendNotification);
    for(int i=0;i<3;++i){
        const auto index=size_t(i);
        pageLfoSources[index].setToggleState(selected==pageLfoSources[index].description,juce::dontSendNotification);
    }
    for(int i=0;i<4;++i){const auto index=size_t(i);
        auto& source=pageMacroSources[index];source.setVisible(rack);pageMacroAmounts[index].setVisible(rack);
        if(rack){
            const auto title=processor.state.state.getProperty("macroLabel"+juce::String(i),"Macro "+juce::String(i+1)).toString();
            const auto caption="M"+juce::String(i+1)+" "+title+" +";
            if(source.getButtonText()!=caption)source.setButtonText(caption);
            source.setToggleState(selected==source.description,juce::dontSendNotification);
        }
    }
}
void SpaceInfinityEditor::timerCallback(){
    processor.refreshKeyboardDisplay();
    if(fxPage)refreshFxSources();
    undoButton.setEnabled(processor.parameterUndo.canUndo());
    redoButton.setEnabled(processor.parameterUndo.canRedo());
    compareButton.setButtonText(processor.comparingOriginalPreset()?"ORIGINAL":"COMPARE");compareButton.setToggleState(processor.comparingOriginalPreset(),juce::dontSendNotification);
    updatePitchLimits();
    filterMode.setSelectedItemIndex(processor.filterSelection(),juce::dontSendNotification);
    if(filterDisplay)filterDisplay->setVisible(!fxPage);if(filterToneControl){filterToneControl->setVisible(!fxPage);filterToneControl->refresh();}
    if(displayedPresetKey!=processor.selectedPresetKey())refreshPresetMenu();
    const auto channelPeaks=processor.takeOutputChannelPeaks();stereoOutputMeter.pushPeaks(channelPeaks);
    const float peak=processor.takeOutputPeak();
    meterPeak=juce::jmax(peak,meterPeak*0.88f);if(peak>=meterHeldPeak){meterHeldPeak=peak;meterPeakHold=16;}else if(meterPeakHold>0)--meterPeakHold;else meterHeldPeak*=.94f;
    const float targetLogoLevel=peak>.00003f?juce::jlimit(0.0f,1.0f,(juce::Decibels::gainToDecibels(peak)+54.0f)/54.0f):0.0f;
    logoLevel+=(targetLogoLevel-logoLevel)*(targetLogoLevel>logoLevel?.75f:.22f);if(logoLevel<.002f)logoLevel=0;

    clipHold=peak>=1.0f?30:juce::jmax(0,clipHold-1);
    const bool sampled=processor.state.getRawParameterValue("source")->load()>.5f;
    if(sampleDisplay)sampleDisplay->setVisible(!fxPage&&sampled);
    if(subPanel){subPanel->setVisible(!fxPage);}if(keyboard)keyboard->setVisible(!fxPage);
    for(auto* c:std::array<juce::Component*,10>{&sampleRoot,&sampleTrim[0],&sampleTrim[1],&sampleLoop,&sampleReverse,&importButton,&samplerLabels[0],&samplerLabels[1],&samplerLabels[2],&samplePitchButton}){const bool visible=!fxPage&&sampled,appearing=visible&&!c->isVisible();c->setVisible(visible);if(appearing)c->toFront(false);}
    for(auto* c:std::array<juce::Component*,6>{&sampleRoot,&sampleTrim[0],&sampleTrim[1],&samplerLabels[0],&samplerLabels[1],&samplerLabels[2]})c->setVisible(false);
    updateSamplerOctaves();
    updateSourceControls();
    masterReadout.maximum=juce::jmax(masterReadout.maximum,peak);masterReadout.peak=meterPeak;masterReadout.clip=clipHold>0;masterReadout.cleanSafety=processor.state.getRawParameterValue("outputSafety")->load()>.5f;masterReadout.repaint();
    refreshModulationIndicators();
    repaint();
}
void SpaceInfinityEditor::updatePage(){
    if(filterDisplay)filterDisplay->setVisible(!fxPage);if(filterToneControl){filterToneControl->setVisible(!fxPage);filterToneControl->refresh();}
    for(auto* control:mainControls)control->setVisible(!fxPage);
    for(size_t i=0;i<2;++i){previousWave[i].setVisible(!fxPage);nextWave[i].setVisible(!fxPage);}
    for(const int index:{7,8,9,15,16}){
        knobs[size_t(index)].setVisible(fxPage);
        labels[size_t(index)].setVisible(fxPage);
    }
    for(juce::Component* effect:std::array<juce::Component*,5>{&delaySync,&delayMode,&reverbSpace,&compAmount,&eqButton})
        effect->setVisible(fxPage);
    for(size_t i=0;i<rackControls.size();++i){
        rackControls[i].setVisible(fxPage);
        rackLabels[i].setVisible(fxPage);
    }
    for(auto& power:rackEnabled)power.setVisible(fxPage);
    for(const int index:{7,8,9,15,16}){
        knobs[size_t(index)].setVisible(false);
        labels[size_t(index)].setVisible(false);
    }
    compAmount.setVisible(false);
    for(size_t i=0;i<rackControls.size();++i){rackControls[i].setVisible(false);rackLabels[i].setVisible(false);}
    for(auto& power:rackEnabled)power.setVisible(false);
    delaySync.setVisible(false);delayMode.setVisible(false);reverbSpace.setVisible(false);
    if(studioRack)studioRack->setVisible(fxPage&&auxiliaryPage==0);
    if(gatePage)gatePage->setVisible(auxiliaryPage==1);if(arpPanel)arpPanel->setVisible(fxPage&&auxiliaryPage==2);for(auto& b:pageLfoSources)b.setVisible(fxPage);refreshFxSources();eqButton.setVisible(fxPage&&auxiliaryPage==0);
    const bool sampled=processor.state.getRawParameterValue("source")->load()>.5f;
    if(sampleDisplay)sampleDisplay->setVisible(!fxPage&&sampled);
    if(liveDisplay)liveDisplay->setVisible(!fxPage&&sampled);

    knobs[12].setSliderStyle(juce::Slider::LinearHorizontal);
    octaveControls[0].setVisible(true);pitchWheel.setVisible(!fxPage);portamento.setVisible(!fxPage);portamentoLabel.setVisible(!fxPage);
    knobs[12].setVisible(true);
    labels[12].setVisible(true);
    knobs[10].setVisible(false);labels[10].setVisible(false);
    knobs[11].setVisible(false);labels[11].setVisible(false);
    motionDepth.setVisible(false);
    updateLfoRateVisibility();
    for(int i:{2,3,4,13,14}){knobs[size_t(i)].setVisible(false);labels[size_t(i)].setVisible(false);}for(auto& m:macros)m.setVisible(false);
    for(auto* c:std::array<juce::Component*,8>{&motionShape,&motionBars,&lfoMode,&lfoSync,&lfoSpeed,&lfoPower,&longEnvelope,&vibratoPower})c->setVisible(false);
    for(auto* c:std::array<juce::Component*,6>{&analogueCharacter,&analogueLabel,&preDrive,&preDriveLabel,&analogueOn,&analogueLabButton})c->setVisible(!fxPage);
    if(filterEnvelope)filterEnvelope->setVisible(!fxPage);if(workbench){workbench->setVisible(!fxPage);workbench->toFront(false);}if(subPanel){subPanel->setVisible(!fxPage);if(!fxPage)subPanel->toFront(false);}if(keyboard)keyboard->setVisible(!fxPage);
    for(auto* c:std::array<juce::Component*,10>{&sampleRoot,&sampleTrim[0],&sampleTrim[1],&sampleLoop,&sampleReverse,&importButton,&samplerLabels[0],&samplerLabels[1],&samplerLabels[2],&samplePitchButton}){c->setVisible(!fxPage&&sampled);if(!fxPage&&sampled)c->toFront(false);}
    for(auto& c:oscillatorGains)c.setVisible(!fxPage);for(auto& c:wtPositions)c.setVisible(!fxPage);for(auto& c:oscillatorPans)c.setVisible(!fxPage);for(auto& c:unisonButtons)c.setVisible(!fxPage);for(auto& c:gainLabels)c.setVisible(!fxPage);for(auto& c:filterRoutes)c.setVisible(!fxPage);
    for(auto* c:std::array<juce::Component*,6>{&sampleRoot,&sampleTrim[0],&sampleTrim[1],&samplerLabels[0],&samplerLabels[1],&samplerLabels[2]})c->setVisible(false);
    for(auto* c:std::array<juce::Component*,8>{&voiceMode,&portamento,&portamentoLabel,&knobs[5],&labels[5],&melt,&meltLabel,&lifeButton}){c->setVisible(!fxPage);if(!fxPage)c->toFront(false);}if(!fxPage){noiseOpen.toFront(false);subOpen.toFront(false);}updateSamplerOctaves();
    mainTab.setToggleState(!fxPage,juce::dontSendNotification);
    fxTab.setToggleState(fxPage&&auxiliaryPage==0,juce::dontSendNotification);gateTab.setToggleState(auxiliaryPage==1,juce::dontSendNotification);arpTab.setToggleState(auxiliaryPage==2,juce::dontSendNotification);
    resized();
    refreshModulationIndicators();
    repaint();
    updateSourceControls();
}
void SpaceInfinityEditor::bindLfoControls(){
    lfoPowerBinding.reset();
    lfoPowerBinding=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state,processor.lfoParameterId(selectedLfo,"Enabled"),lfoPower);
    lfoBarsBinding.reset();lfoSyncBinding.reset();lfoModeBinding.reset();lfoSpeedBinding.reset();
    for(auto& binding:lfoPointBindings)binding.reset();
    lfoBarsBinding=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor.state,processor.lfoParameterId(selectedLfo,"Bars"),motionBars);
    lfoSyncBinding=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor.state,processor.lfoParameterId(selectedLfo,"Sync"),lfoSync);
    lfoModeBinding=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor.state,processor.lfoParameterId(selectedLfo,"Mode"),lfoMode);
    lfoSpeedBinding=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.state,processor.lfoParameterId(selectedLfo,"Speed"),lfoSpeed);
    lfoSpeed.textFromValueFunction=[](double value){return juce::String(value,2)+" Hz";};
    lfoSpeed.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue();};
    lfoSpeed.updateText();
    lfoSpeed.setDoubleClickReturnValue(true,1.0);
    for(size_t point=0;point<motionPoints.size();++point)
        lfoPointBindings[point]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.state,processor.lfoPointId(selectedLfo,int(point)),motionPoints[point]);
    motionShape.setSelectedId(0,juce::dontSendNotification);
    updateLfoRateVisibility();
    repaint();
}
void SpaceInfinityEditor::updateLfoRateVisibility(){
    const bool sync=lfoSync.getSelectedId()==2;
    motionBars.setVisible(!fxPage&&sync);
    lfoSpeed.setVisible(!fxPage&&!sync);
}
int SpaceInfinityEditor::routeSourceForTarget(int target) const{
    const auto hasRoute=[this,target](int source){
        for(int slot=0;slot<3;++slot)
            if(int(processor.state.getRawParameterValue(processor.modulationRouteId(source,slot,false))->load())==target)
                return true;
        return false;
    };
    if(hasRoute(selectedSource))return selectedSource;
    for(int source=0;source<8;++source)if(hasRoute(source))return source;
    return -1;
}
std::pair<juce::RangedAudioParameter*,juce::RangedAudioParameter*> SpaceInfinityEditor::routeForTarget(int target,bool select){
    const int source=routeSourceForTarget(target);
    if(source<0)return {nullptr,nullptr};
    if(select)selectedSource=source;
    for(int slot=0;slot<3;++slot){
        auto* destination=processor.state.getParameter(processor.modulationRouteId(source,slot,false));
        if(int(destination->convertFrom0to1(destination->getValue()))==target)
            return {processor.state.getParameter(processor.modulationRouteId(source,slot,true)),destination};
    }
    return {nullptr,nullptr};
}
void SpaceInfinityEditor::refreshModulationIndicators(){
    if(workbench){for(auto& badge:modulationBadges)if(badge&&badge->isVisible())badge->setVisible(false);return;}
    for(auto* child:getChildren())if(auto* slider=dynamic_cast<juce::Slider*>(child)){
        slider->getProperties().remove("modDepth");
        slider->getProperties().remove("modColour");
    }
    for(size_t target=1;target<modulationBadges.size();++target){
        auto* badge=modulationBadges[target].get();
        if(!badge)continue;
        const auto area=targetBounds(int(target));
        const auto route=routeForTarget(int(target),false);
        const bool contextual=draggedMacro>=0||badge->editing()||area.expanded(3).contains(toLogical(getMouseXYRelative().toFloat()).roundToInt());
        const bool visible=contextual&&!fxPage&&!(popup&&popup->isVisible())&&!isCurrentlyBlockedByAnotherModalComponent()&&route.first!=nullptr&&!area.isEmpty();
        badge->setVisible(visible);
        if(visible){
            badge->setBounds(area.getX()+1,area.getY()+1,17,17);
            badge->toFront(false);
            const int source=routeSourceForTarget(int(target));
            const auto sourceName=source<4?processor.macroNames()[source]:
                source==7?juce::String("AMP ENV"):"LFO "+juce::String(source-3);
            const float depth=route.first->convertFrom0to1(route.first->getValue());
            if(source==selectedSource){
                auto colour=juce::Colour(source<4?0xff76ceff:source==7?0xff76ceff:0xff76ceff);
                if(depth<0)colour=colour.brighter(.5f);
                for(auto* child:getChildren())if(auto* slider=dynamic_cast<juce::Slider*>(child))
                    if(slider->isVisible()&&slider->getBounds()==area){
                        slider->getProperties().set("modDepth",double(depth));
                        slider->getProperties().set("modColour",juce::int64(colour.getARGB()));
                    }
            }
            badge->setTooltip(sourceName+" > "+processor.macroTargets()[int(target)]+" "+
                juce::String(depth*100.0f,0)+"%. Drag up/down to adjust. Right-click to remove.");
            badge->repaint();
        }
    }
}
juce::Rectangle<int> SpaceInfinityEditor::targetBounds(int target) const{
    if(fxPage)return {};
    if(target==25)return pitchWheel.getBounds();
    if(target==26||target==27){const auto& amount=warpAmounts[size_t(target-26)];return amount.isVisible()?amount.getBounds():juce::Rectangle<int>{};}
    if(target==18||target==21||target==22){
        const int lfo=target==18?0:target-20;
        return !fxPage&&lfo==selectedLfo?(lfoSpeed.isVisible()?lfoSpeed.getBounds():motionBars.getBounds()):juce::Rectangle<int>{};
    }
    const juce::Component* controls[]={nullptr,&knobs[0],&knobs[4],&knobs[9],&knobs[2],&knobs[6],
        &knobs[8],&knobs[7],&knobs[5],&knobs[3],&knobs[1],&noiseLevel,&oscillatorSliders[1],
        &oscillatorSliders[3],&knobs[12],&knobs[13],&knobs[14],&motionDepth,&knobs[10],&knobs[11],&analogueCharacter};
    if(target<=0||target>=int(std::size(controls)))return {};
    if(fxPage){
        const char* id=target==3?"reverb":target==6?"delay":target==7?"chorus":nullptr;
        if(id)for(size_t i=0;i<effectControls.size();++i)
            if(juce::String(effectControls[i].id)==id)return rackControls[i].getBounds();
    }
    return controls[target]->isVisible()?controls[target]->getBounds():juce::Rectangle<int>{};
}
int SpaceInfinityEditor::targetAt(juce::Point<int> cursor) const{
    for(int target=1;target<SpaceInfinityProcessor::macroTargets().size();++target)
        if(targetBounds(target).contains(cursor))return target;
    return 0;
}
void SpaceInfinityEditor::assignMacro(int source,int target,bool inverted){
    int available=-1;
    for(int slot=0;slot<3;++slot){
        auto* route=processor.state.getParameter(processor.modulationRouteId(source,slot,false));
        const int destination=int(route->convertFrom0to1(route->getValue()));
        if(destination==target){available=slot;break;}
        if(destination==0&&available<0)available=slot;
    }
    if(available<0){
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,"Source assignments full",
            "Right-click a modulation badge on an assigned control and remove one destination before adding another.");
        return;
    }
    auto* route=processor.state.getParameter(processor.modulationRouteId(source,available,false));
    auto* depth=processor.state.getParameter(processor.modulationRouteId(source,available,true));
    route->beginChangeGesture();
    route->setValueNotifyingHost(route->convertTo0to1(float(target)));
    route->endChangeGesture();
    depth->beginChangeGesture();
    depth->setValueNotifyingHost(depth->convertTo0to1(inverted?-0.5f:0.5f));
    depth->endChangeGesture();
    selectedSource=source;
    refreshModulationIndicators();
    repaint();
}
float SpaceInfinityEditor::envelopeDuration() const{
    return envelopeDrag>=0?envelopeDragDuration:juce::jmax(.5f,float((knobs[2].getValue()+knobs[3].getValue())*(longEnvelope.getToggleState()?3:1)+knobs[13].getValue())+.4f);
}
std::array<juce::Point<float>,3> SpaceInfinityEditor::envelopeNodes() const{
    const float duration=envelopeDuration();
    const float attack=float(knobs[2].getValue())*(longEnvelope.getToggleState()?3:1),decay=float(knobs[13].getValue());
    const float sustain=float(knobs[14].getValue());
    const auto point=[this,duration](float time,float level){
        return juce::Point<float>(envelopeGraph.getX()+envelopeGraph.getWidth()*time/duration,
            envelopeGraph.getBottom()-4-(envelopeGraph.getHeight()-8)*level);
    };
    return {point(attack,1.0f),point(attack+decay,sustain),point(duration,0.0f)};
}
void SpaceInfinityEditor::mouseDown(const juce::MouseEvent& e){
    if(fxPage||workbench)return;
    if(e.mods.isLeftButtonDown()){
        for(size_t i=0;i<macros.size();++i){
            const auto handle=macros[i].getBounds().translated(0,-17).withHeight(17);
            if(handle.contains(toLogical(e.position).roundToInt())){
                draggedMacro=int(i);selectedSource=draggedMacro;
                refreshModulationIndicators();repaint();return;
            }
        }
        for(size_t i=0;i<lfoTabs.size();++i)if(lfoTabs[i].contains(toLogical(e.position).roundToInt())){
            selectedLfo=int(i);selectedSource=int(i)+4;draggedMacro=selectedSource;
            bindLfoControls();refreshModulationIndicators();return;
        }
        if(envelopeTab.contains(toLogical(e.position).roundToInt())){
            draggedMacro=selectedSource=7;refreshModulationIndicators();repaint();return;
        }
        const auto nodes=envelopeNodes();
        for(size_t i=0;i<nodes.size();++i)if(nodes[i].getDistanceFrom(toLogical(e.position))<11.0f){
            processor.state.getParameter("ampTimed")->setValueNotifyingHost(1.0f);
            const float duration=envelopeDuration();
            envelopeDrag=int(i);envelopeDragDuration=duration;
            const char* ids[]={"attack","ampDecay","release"};
            processor.state.getParameter(ids[i])->beginChangeGesture();
            if(i==1)processor.state.getParameter("ampSustain")->beginChangeGesture();
            return;
        }
    }
    if(!e.mods.isLeftButtonDown()||!motionGraph.expanded(4).contains(toLogical(e.position).roundToInt()))return;
    drawMotionAt(toLogical(e.position).roundToInt());
}
void SpaceInfinityEditor::mouseDrag(const juce::MouseEvent& e){
    if(draggedMacro>=0){
        if(fxTab.getBounds().contains(toLogical(e.position).roundToInt())&&!fxPage){showPage(1);}
        if(mainTab.getBounds().contains(toLogical(e.position).roundToInt())&&fxPage){showPage(0);}
        hoverTarget=targetAt(toLogical(e.position).roundToInt());
        repaint();
    }else if(envelopeDrag>=0){
        const auto set=[this](const char* id,float value){
            auto* p=processor.state.getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(value));
        };
        const float time=juce::jlimit(0.0f,envelopeDragDuration,
            float(toLogical(e.position).x-envelopeGraph.getX())/float(envelopeGraph.getWidth())*envelopeDragDuration);
        const float scale=longEnvelope.getToggleState()?3.0f:1.0f;
        if(envelopeDrag==0)set("attack",juce::jlimit(0.0f,1.0f,time/scale));
        if(envelopeDrag==1){
            set("ampDecay",juce::jlimit(.005f,8.0f,time-float(knobs[2].getValue())*scale));
            set("ampSustain",juce::jlimit(0.0f,1.0f,
                float(envelopeGraph.getBottom()-4-toLogical(e.position).y)/float(envelopeGraph.getHeight()-8)));
        }
        if(envelopeDrag==2)
            set("release",juce::jlimit(0.0f,1.0f,(time-float(knobs[2].getValue())*scale-float(knobs[13].getValue())-.4f)/scale));
    }else if(lastMotionPoint>=0)drawMotionAt(toLogical(e.position).roundToInt());
}
void SpaceInfinityEditor::mouseUp(const juce::MouseEvent& e){
    if(draggedMacro>=0){
        const int target=targetAt(toLogical(e.position).roundToInt());
        if(target>0)assignMacro(draggedMacro,target,e.mods.isShiftDown());
        draggedMacro=-1;hoverTarget=0;repaint();return;
    }
    if(envelopeDrag>=0){
        const char* ids[]={"attack","ampDecay","release"};
        processor.state.getParameter(ids[envelopeDrag])->endChangeGesture();
        if(envelopeDrag==1)processor.state.getParameter("ampSustain")->endChangeGesture();
        envelopeDrag=-1;
    }
    for(size_t i=0;i<motionGestures.size();++i){
        if(motionGestures[i]){
            processor.state.getParameter(processor.lfoPointId(selectedLfo,int(i)))->endChangeGesture();
            motionGestures[i]=false;
        }
    }
    lastMotionPoint=-1;
}
void SpaceInfinityEditor::drawMotionAt(juce::Point<int> cursor){
    const auto index=juce::jlimit(0,16,juce::roundToInt(16.0f*float(cursor.x-motionGraph.getX())/float(motionGraph.getWidth())));
    const auto value=juce::jlimit(0.0f,1.0f,float(motionGraph.getBottom()-cursor.y)/float(motionGraph.getHeight()));
    const int from=lastMotionPoint<0?index:lastMotionPoint;
    for(int i=std::min(from,index);i<=std::max(from,index);++i){
        auto* parameter=processor.state.getParameter(processor.lfoPointId(selectedLfo,i));
        if(!motionGestures[size_t(i)]){
            parameter->beginChangeGesture();
            motionGestures[size_t(i)]=true;
        }
        const float point=from==index?value:lastMotionValue+(value-lastMotionValue)*float(i-from)/float(index-from);
        parameter->setValueNotifyingHost(point);
    }
    lastMotionPoint=index;
    lastMotionValue=value;
}
void SpaceInfinityEditor::paint(juce::Graphics& g){
    g.fillAll(juce::Colour(0xff111417));
    g.addTransform(interfaceTransform());
    const float faceScale=juce::jlimit(1.0f,3.0f,g.getInternalContext().getPhysicalPixelScaleFactor());
    if(hardwareFace.getWidth()!=juce::roundToInt(layoutWidth()*faceScale)||hardwareFace.getHeight()!=juce::roundToInt(layoutHeight()*faceScale)||cachedFxPage!=fxPage||hardwareFaceScale!=faceScale){
        hardwareFaceScale=faceScale;hardwareFace=juce::Image(juce::Image::RGB,juce::roundToInt(layoutWidth()*faceScale),juce::roundToInt(layoutHeight()*faceScale),false);
        juce::Graphics surface(hardwareFace);surface.addTransform(juce::AffineTransform::scale(faceScale));
        HardwareTheme::chassis(surface,layoutBounds());
        if(!fxPage){
            const auto layout=mainLayout(layoutWidth(),layoutHeight());
            for(const auto region:{layout.oscillators[0],layout.oscillators[1],layout.filter,layout.macros,layout.envelope,layout.motion})
                HardwareTheme::module(surface,region.toFloat(),region.getY()==layout.macros.getY());
            drawInset(surface,{28.0f,float(layoutHeight()-69),float(layoutWidth()-56),60.0f});HardwareTheme::module(surface,{30,float(layoutHeight()-73),156,64},true);
        }
        cachedFxPage=fxPage;
    }
    g.drawImage(hardwareFace,layoutBounds().toFloat());
    // Product identity occupies the central header; the maker's mark stays
    // on the left. Fit within the source/preset gap at compact widths.
    const int logoLeft=source.getRight()+18,logoRight=presets.getX()-18;
    const int logoWidth=juce::jlimit(0,194,logoRight-logoLeft);
    const int logoX=juce::jlimit(logoLeft+logoWidth/2,logoRight-logoWidth/2,layoutWidth()/2)-logoWidth/2;
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    if(orbitalBrand.isValid()){
        g.setColour(juce::Colour(0xffc3cad2));
        g.drawImageWithin(orbitalBrand,38,19,194,38,juce::RectanglePlacement::centred,true);
    }
    if(infinityLogo.isValid()){
        const int placement=juce::RectanglePlacement::centred;
        g.setOpacity(1);g.drawImageWithin(logoShadow,logoX+1,19,logoWidth,50,placement,false);
        g.drawImageWithin(infinityLogo,logoX,17,logoWidth,50,placement,false);
        if(logoLevel>0){
            juce::Graphics::ScopedSaveState illuminated(g);
            g.reduceClipRegion(juce::Rectangle<int>(logoX,17,juce::roundToInt(logoWidth*logoLevel),50));
            g.setOpacity(.2f+.75f*logoLevel);g.drawImageWithin(logoLight,logoX,17,logoWidth,50,placement,false);
        }
    }
    {const juce::Rectangle<float> glass{float(logoX+12),80,float(juce::jmax(0,logoWidth-24)),3};g.setColour(juce::Colour(0xff141c20));g.fillRoundedRectangle(glass.expanded(1),2);if(logoLevel>0){HardwareTheme::signalGradient(g,glass,.25f);g.fillRoundedRectangle(glass.withWidth(glass.getWidth()*logoLevel).expanded(1),2);HardwareTheme::signalGradient(g,glass);g.fillRoundedRectangle(glass.withWidth(glass.getWidth()*logoLevel),1);}}
    g.setFont(instrument::body(10.0f));
    g.setColour(juce::Colour(0xff98a5b3));
    g.drawText("PROGRAM MEMORY",presets.getX(),5,130,15,juce::Justification::centredLeft);
    g.setFont(instrument::body(10));
    g.drawText("MASTER OCT",layoutWidth()-690,89,72,22,juce::Justification::right);

    if(fxPage){
    }else{
        const auto layout=mainLayout(layoutWidth(),layoutHeight());
        const auto parameter=[this](const char* id){return processor.state.getRawParameterValue(id)->load();};
        const int waveA=int(parameter("wave"));
        const int waveBChoice=int(parameter("osc2Wave"));
        const int waves[]{waveA,waveBChoice==0?waveA:waveBChoice-1};
        const bool cleanVco=parameter("cleanVCO")>.5f;
        const auto table=(waves[0]==30||waves[1]==30)?processor.wavetableForDisplay():nullptr;
        const int modes[]{int(parameter("osc1Warp")),int(parameter("osc2Warp"))};
        const float amounts[]{parameter("osc1WarpAmount"),parameter("osc2WarpAmount")};
        const double tune[]{std::exp2(parameter("osc1Octave")+parameter("osc1Semitone")/12.0+parameter("osc1Tune")/1200.0),
            std::exp2(parameter("osc2Octave")+parameter("osc2Semitone")/12.0+parameter("osc2Tune")/1200.0)*(1.0+(parameter("manualUnison")>.5f?0:parameter("detune")))};
        const float scans[]{parameter("wavetableScan"),parameter("independentWTPos")>.5f?parameter("osc2WTPos"):parameter("wavetableScan")};
        for(int oscillator=0;oscillator<2;++oscillator){
            if(parameter("source")>.5f&&(oscillator==0||parameter("sampleOscEnabled")<.5f)){if(oscillator==1){g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::body(9));const auto area=layout.oscillators[1].reduced(8);g.drawText("LAYER B",area.getX(),area.getY(),54,20,juce::Justification::centred);}continue;}
            const auto bounds=layout.oscillators[oscillator];
            const auto screen=juce::Rectangle<int>(bounds.getX()+13,bounds.getY()+36,bounds.getWidth()-26,96);
            HardwareTheme::display(g,screen.toFloat());const bool active=parameter(oscillator==0?"osc1Enabled":"osc2Enabled")>.5f;
            const bool custom=waves[oscillator]==30;
            const int frames=custom?table->count:17;
            const auto drawFrame=[&](float scan,bool selected){
                const float depth=scan*22;
                const auto preview=[&](double phase){
                    return custom?table->sample(phase,scan):SpaceInfinityProcessor::oscillatorFrameSample(phase,waves[oscillator],scan,0,cleanVco);
                };
                const int mode=modes[oscillator];const float amount=amounts[oscillator];
                const int points=selected?192:96;
                juce::Path path;
                for(int point=0;point<=points;++point){
                    double phase=double(point)/points;
                    if(mode==1)phase+=amount*1.5*SpaceInfinityProcessor::oscillatorFrameSample(
                        phase*tune[1-oscillator]/tune[oscillator],waves[1-oscillator]==30?2:waves[1-oscillator],scans[1-oscillator],0,cleanVco);
                    else if(mode==4)phase+=amount*1.5*std::sin(float(phase*.5/tune[oscillator])*juce::MathConstants<float>::twoPi);
                    else if(mode==2){const double x=phase-std::floor(phase);phase=cleanVco?(x<.5?x*(1+amount):.5*(1+amount)+(x-.5)*(1-amount)):x+((1-std::abs(x*2-1))-x)*amount;}
                    else if(mode==3){const double x=phase-std::floor(phase),split=.5+.45*amount;phase=x<split?.5*x/split:.5+.5*(x-split)/(1-split);}
                    const float x=screen.getX()+5+depth+float(point)/points*(screen.getWidth()-34);const float y=screen.getCentreY()+15-depth-preview(phase)*18;if(point==0)path.startNewSubPath(x,y);else path.lineTo(x,y);}
                if(selected){auto wash=path;wash.lineTo(screen.getRight()-7,screen.getBottom()-3);wash.lineTo(screen.getX()+5+depth,screen.getBottom()-3);wash.closeSubPath();g.setGradientFill(juce::ColourGradient(HardwareTheme::activeLight().withAlpha(.12f),0,float(screen.getY()),juce::Colours::transparentBlack,0,float(screen.getBottom()),false));g.fillPath(wash);g.setColour(juce::Colour(0x3876ceff));g.strokePath(path,juce::PathStrokeType(4.f));}g.setColour(juce::Colour(selected?0xff76ceff:0xff4e8caf).withAlpha(active?(selected?1.0f:.26f):.15f));g.strokePath(path,juce::PathStrokeType(selected?1.8f:.8f));
            };
            for(int layer=4;layer>=0;--layer)drawFrame(float(layer)/4,false);drawFrame(scans[oscillator],true);
            g.setColour(juce::Colour(0xff9ca9b8));g.setFont(instrument::body(9));g.drawText("FRAME "+juce::String(1+scans[oscillator]*juce::jmax(0,frames-1),1)+" / "+juce::String(frames),screen.reduced(4).removeFromBottom(12),juce::Justification::centredLeft);
            const auto label=[&g](const juce::Component& control,const char* text){
                g.setColour(juce::Colour(0xffaab8c3).withAlpha(control.isEnabled()?1.f:.45f));g.setFont(instrument::body(11));
                g.drawFittedText(text,control.getBounds().translated(0,-15).withHeight(13),juce::Justification::centred,1);
            };
            label(oscillatorSliders[size_t(oscillator*2)],"FINE");
            label(oscillatorSliders[size_t(oscillator*2+1)],"WIDTH");label(warpAmounts[size_t(oscillator)],"WARP AMT");
            label(unisonSliders[size_t(oscillator)],"VOICES");label(oscillatorPans[size_t(oscillator)],"PAN");
            label(unisonTone[size_t(oscillator*2)],"DETUNE");label(unisonTone[size_t(oscillator*2+1)],"BLEND");label(wtPositions[size_t(oscillator)],"WT POS");
        }
        g.setColour(juce::Colour(0xff9aa0a8));
        g.drawText("FILTER",layout.filter.reduced(9,4).withWidth(65).withHeight(17),juce::Justification::centredLeft);
        if(noiseLevel.isVisible())HardwareTheme::module(g,noiseBounds.toFloat());
        if(parameter("source")>.5f){const auto sampleArea=layout.oscillators[0];HardwareTheme::module(g,juce::Rectangle<float>(float(sampleArea.getRight()-106),float(sampleArea.getY()+103+sampleArea.getHeight()-280),98,float(sampleArea.getHeight()-110-(sampleArea.getHeight()-280))));}
        if(workbench){
            HardwareTheme::module(g,layout.voice.toFloat());
            g.setColour(instrument::colour(instrument::text));g.setFont(instrument::heading(9));
            g.drawText("VOICE & ENGINE",layout.voice.getX()+8,layout.voice.getY()+3,134,16,juce::Justification::centredLeft);
            g.drawText("MODE",voiceMode.getBounds().translated(0,-15).withHeight(13),juce::Justification::centredLeft);
            g.drawText("FILTER INPUTS",layout.filter.getX()+9,layout.filter.getBottom()-43,130,12,juce::Justification::centredLeft);
        }
        if(!workbench){
        g.drawText("PERFORMANCE",layout.macros.reduced(8,3).withHeight(17),juce::Justification::centredLeft);
        g.setColour(juce::Colour(selectedSource==7?0xff426070:0xff353b3c));
        HardwareTheme::switchBody(g,envelopeTab.toFloat(),false,selectedSource==7);
        g.setColour(juce::Colour(0xffd2ddeb));
        int envelopeRoutes=0;
        for(int slot=0;slot<3;++slot)if(processor.state.getRawParameterValue(processor.modulationRouteId(7,slot,false))->load()>.5f)++envelopeRoutes;
        g.drawText("AMP ENV  ("+juce::String(envelopeRoutes)+") +",envelopeTab,juce::Justification::centredLeft);
        for(size_t lfo=0;lfo<lfoTabs.size();++lfo){
            g.setColour(juce::Colour(selectedLfo==int(lfo)?0xff3b4e59:0xff303738));
            HardwareTheme::switchBody(g,lfoTabs[lfo].toFloat(),false,selectedLfo==int(lfo));
            g.setColour(juce::Colour(0xffc9e0e5));
            int count=0;
            for(int slot=0;slot<3;++slot)if(processor.state.getRawParameterValue(processor.modulationRouteId(int(lfo)+4,slot,false))->load()>.5f)++count;
            const bool enabled=processor.state.getRawParameterValue(processor.lfoParameterId(int(lfo),"Enabled"))->load()>.5f;
            g.drawText("LFO "+juce::String(int(lfo+1))+(enabled?" ("+juce::String(count)+") +":juce::String(" OFF")),lfoTabs[lfo],juce::Justification::centred);
        }
        const auto names=SpaceInfinityProcessor::macroNames();
        for(size_t i=0;i<macros.size();++i){
            const auto handle=macros[i].getBounds().translated(0,-17).withHeight(17);
            g.setColour(juce::Colour(draggedMacro==int(i)?0xff735344:0xff363b39));
            // Silk-screened macro legend; the + remains its drag handle.
            g.setColour(juce::Colour(0xffd8cdbb));
            g.drawText(names[int(i)]+" +",handle,juce::Justification::centred);
            int count=0;
            for(int slot=0;slot<3;++slot)
                if(processor.state.getRawParameterValue(processor.modulationRouteId(int(i),slot,false))->load()>0.5f)++count;
            g.setColour(juce::Colour(0xffa5b8ad));
            const auto knob=macros[i].getBounds();
            g.drawText(juce::String(int(i+1))+" ("+juce::String(count)+")",knob.getRight()-30,knob.getBottom()-18,29,16,juce::Justification::centredRight);
        }
        const auto envelope=envelopeGraph;
        HardwareTheme::display(g,envelope.toFloat());
        const float attack=float(knobs[2].getValue())*(longEnvelope.getToggleState()?3:1),decay=float(knobs[13].getValue());
        const float sustain=float(knobs[14].getValue()),release=float(knobs[3].getValue());
        const float total=juce::jmax(.5f,attack+decay+release+.4f);
        const auto envPoint=[&envelope,total](float time,float level){
            return juce::Point<float>(envelope.getX()+envelope.getWidth()*time/total,envelope.getBottom()-4-(envelope.getHeight()-8)*level);
        };
        juce::Path env;
        env.startNewSubPath(envPoint(0,0));
        const bool curved=parameter("analogueUpgrade")>.5f;
        for(int segment=0;segment<3;++segment)for(int i=1;i<=40;++i){
            const float t=float(i)/40,curve=curved?AnalogueEnvelope::charge(t):t;
            if(segment==0)env.lineTo(envPoint(attack*t,curve));
            if(segment==1)env.lineTo(envPoint(attack+decay*t,1+(sustain-1)*curve));
            if(segment==2)env.lineTo(envPoint(attack+decay+.4f+float(knobs[3].getValue())*t,sustain*(1-curve)));
            if(segment==1&&i==40)env.lineTo(envPoint(attack+decay+.4f,sustain));
        }
        g.setColour(juce::Colour(0xffe3b487));g.strokePath(env,juce::PathStrokeType(1.6f));
        for(const auto point:envelopeNodes())g.fillEllipse(point.x-3,point.y-3,6,6);
        HardwareTheme::display(g,motionGraph.toFloat());
        g.setColour(juce::Colour(0xff303d30));
        for(int i=1;i<5;++i)g.drawVerticalLine(motionGraph.getX()+motionGraph.getWidth()*i/5,float(motionGraph.getY()),float(motionGraph.getBottom()));
        juce::Path motion;
        for(size_t i=0;i<motionPoints.size();++i){
            const auto point=juce::Point<float>(float(motionGraph.getX())+float(motionGraph.getWidth())*float(i)/16.0f,
                float(motionGraph.getBottom())-float(motionPoints[i].getValue())*float(motionGraph.getHeight()));
            if(i==0)motion.startNewSubPath(point);else motion.lineTo(point);
            g.setColour(juce::Colour(0xff76ceff));g.fillEllipse(point.x-2,point.y-2,4,4);
        }
        g.setColour(juce::Colour(0xff76ceff));g.strokePath(motion,juce::PathStrokeType(1.5f));
        const int playhead=motionGraph.getX()+int(float(motionGraph.getWidth())*processor.lfoDisplayPhase(selectedLfo));
        g.setColour(juce::Colour(0xff76ceff));
        g.drawVerticalLine(playhead,float(motionGraph.getY()),float(motionGraph.getBottom()));
        }
        if(!workbench)for(int target=1;target<int(modulationBadges.size());++target){
            const auto area=targetBounds(target);
            const auto route=routeForTarget(target,false);
            if(area.isEmpty()||!route.first||routeSourceForTarget(target)!=selectedSource)continue;
            const float amount=route.first->convertFrom0to1(route.first->getValue());
            g.setColour(juce::Colour(selectedSource<4?0xff76ceff:selectedSource==7?0xff76ceff:0xff76ceff));
            bool rotary=false;
            for(auto* child:getChildren())if(auto* slider=dynamic_cast<juce::Slider*>(child))
                if(slider->isVisible()&&slider->getBounds()==area
                   &&slider->isRotary())rotary=true;
            if(!rotary)g.drawRoundedRectangle(area.toFloat().reduced(1.0f),3.0f,1.0f+std::abs(amount));
        }
        if(hoverTarget>0){
            g.setColour(juce::Colour(0xffe1b87d));g.drawRoundedRectangle(targetBounds(hoverTarget).toFloat(),3,2);
        }
    }

}
void SpaceInfinityEditor::resized(){
    interfaceScale=juce::jmax(.1f,juce::jmin(float(juce::Component::getWidth())/1280.f,float(juce::Component::getHeight())/float(layoutHeight())));
    interfaceOffset={.5f*(juce::Component::getWidth()-1280*interfaceScale),.5f*(juce::Component::getHeight()-layoutHeight()*interfaceScale)};
    const int w=layoutWidth(),h=layoutHeight();
    title.setBounds(38,23,juce::jmin(450,w-390),40);
    subtitle.setBounds(34,60,juce::jmin(450,w-390),13);
    constexpr int programWidth=498,programMargin=30,gap=5;
    juce::Rectangle<int> presetRow(w-programMargin-programWidth,22,programWidth,25);
    auto buttonRow=presetRow.withY(52).withHeight(23);
    polishedStatus.setBounds(presetRow.withY(5).withHeight(15).withTrimmedLeft(134));
    nextPreset.setBounds(presetRow.removeFromRight(29));presetRow.removeFromRight(gap);
    previousPreset.setBounds(presetRow.removeFromRight(29));presetRow.removeFromRight(gap);
    presets.setBounds(presetRow);
    const auto place=[&](juce::TextButton& button,int width){
        button.setBounds(buttonRow.removeFromLeft(width));
        buttonRow.removeFromLeft(gap);
    };
    place(bankButton,54);
    place(compareButton,82);
    place(keepCompareButton,48);
    place(undoButton,48);
    place(redoButton,48);
    place(polishedSaveButton,115);
    polishedFolderButton.setBounds(buttonRow);
    mainTab.setBounds(34,86,58,25);fxTab.setBounds(97,86,50,25);gateTab.setBounds(152,86,60,25);arpTab.setBounds(217,86,50,25);extendedButton.setBounds(272,86,78,25);
    octaveControls[0].setBounds(w-614,89,52,22);pitchWheel.setBounds(34,h-56,56,47);pitchSettings.setBounds(34,h-75,144,16);pitchLimits[0].setBounds(94,h-54,84,21);pitchLimits[1].setBounds(94,h-30,84,21);
    if(gatePage)gatePage->setBounds(28,150,w-56,h-212);if(arpPanel)arpPanel->setBounds(28,150,w-56,h-212);
    pageEnvSource.setBounds(391,h-53,65,28);
    for(int i=0;i<3;++i){
        pageLfoSources[size_t(i)].setBounds(210+i*60,h-53,57,28);
    }
    for(int i=0;i<4;++i){
        const int cell=juce::jmax(120,(w-478)/4),x=460+i*cell;
        pageMacroSources[size_t(i)].setBounds(x,h-53,cell/2+3,28);
        pageMacroAmounts[size_t(i)].setBounds(x+cell/2+6,h-53,cell/2-11,28);
    }
    if(studioRack)studioRack->setBounds(28,150,w-56,h-212);
    const auto layout=mainLayout(w,h);const int extra=layout.oscillators[0].getHeight()-280;
    if(sampleDisplay)sampleDisplay->setBounds(layout.oscillators[0].getX()+10,layout.oscillators[0].getY()+33,layout.oscillators[0].getWidth()-20,66+extra);
    if(liveDisplay)liveDisplay->setBounds(layout.oscillators[1].getX()+10,layout.oscillators[1].getY()+33,layout.oscillators[1].getWidth()-20,66+extra);
    for(int i=0;i<2;++i){if(samplerControls[size_t(i)])samplerControls[size_t(i)]->setBounds(layout.oscillators[i].getX()+7,layout.oscillators[i].getY()+103+extra,layout.oscillators[i].getWidth()-14,layout.oscillators[i].getHeight()-110-extra);}
    for(int i=0;i<2;++i){
        auto region=layout.oscillators[i].reduced(8);
        auto& power=i==0?osc1:osc2;
        power.setButtonText(i==0?"OSC A":"OSC B");power.setBounds(region.getX(),region.getY(),54,20);
        (i==0?source:layerSource).setBounds(region.getX()+60,region.getY(),region.getWidth()-244,20);
        octaveControls[size_t(i+1)].setBounds(region.getRight()-178,region.getY(),80,20);
        semitoneControls[size_t(i)].setBounds(region.getRight()-92,region.getY(),92,20);
        // Wave selection owns its entire row. Warp and unison sit directly below it.
        auto waveRow=region.withY(region.getY()+128).withHeight(23);
        previousWave[size_t(i)].setBounds(waveRow.removeFromLeft(25));waveRow.removeFromLeft(3);
        nextWave[size_t(i)].setBounds(waveRow.removeFromRight(25));waveRow.removeFromRight(3);
        (i==0?waveform:waveform2).setBounds(waveRow);
        auto options=region.withY(region.getY()+155).withHeight(22);
        warpModes[size_t(i)].setBounds(options.removeFromLeft(130));options.removeFromLeft(4);
        auto& warp=i==0?warpA:warpB;warp.setButtonText("WARP+");warp.setBounds(options.removeFromLeft(54));options.removeFromLeft(6);
        unisonModes[size_t(i)].setBounds(options.removeFromLeft(130));options.removeFromLeft(4);
        unisonButtons[size_t(i)].setBounds(options);
        const auto placeRow=[](juce::Rectangle<int> row,std::initializer_list<juce::Slider*> controls){
            int count=int(controls.size());
            for(auto* control:controls)control->setBounds(row.removeFromLeft(row.getWidth()/count--).reduced(2,0));
        };
        const auto row=region.reduced(4,0).withHeight(53);
        placeRow(row.withY(region.getY()+195),
                 {&oscillatorSliders[size_t(i*2)],&wtPositions[size_t(i)],&warpAmounts[size_t(i)],&oscillatorPans[size_t(i)],&oscillatorGains[size_t(i)]});
        placeRow(row.withY(region.getBottom()-55),
                 {&unisonSliders[size_t(i)],&unisonTone[size_t(i*2)],&unisonTone[size_t(i*2+1)],&oscillatorSliders[size_t(i*2+1)]});
    }
    analogueLabel.setText("CHARACTER",juce::dontSendNotification);
    // Global detune is a retained legacy parameter, not a second visible detune.
    knobs[4].setBounds(0,0,0,0);labels[4].setBounds(0,0,0,0);
    if(filterDisplay)filterDisplay->setBounds(layout.filter.getX()+8,layout.filter.getY()+29,layout.filter.getWidth()-139,99);
    const int driveX=layout.filter.getRight()-126;
    if(filterToneControl)filterToneControl->setBounds(driveX,layout.filter.getY()+35,118,87);
    auto filterControls=layout.filter.reduced(7).withTrimmedTop(137);
    labels[6].setText("SATURATION",juce::dontSendNotification);
    preDriveLabel.setText("INPUT DRIVE",juce::dontSendNotification);
    juce::Label* filterLabels[]{&labels[0],&labels[1],&preDriveLabel,&labels[6]};
    juce::Slider* filterKnobs[]{&knobs[0],&knobs[1],&preDrive,&knobs[6]};
    for(int i=0;i<4;++i){
        const int width=filterControls.getWidth()/(i<3?3:2);
        const int column=i<3?i:1;
        auto cell=juce::Rectangle<int>(filterControls.getX()+column*width,filterControls.getY()+(i<3?0:77),width,70).reduced(1,0);
        auto* label=filterLabels[i];label->setFont(instrument::body(9));label->setBounds(cell.removeFromTop(12));
        auto* slider=filterKnobs[i];slider->getProperties().set("hardwarePrimary",i<2);slider->setTextBoxStyle(juce::Slider::TextBoxBelow,false,64,13);slider->setBounds(cell);
    }
    if(filterEnvelope)filterEnvelope->placeAmount({filterControls.getX()+1,filterControls.getY()+77,filterControls.getWidth()/2-2,70});
    filterMode.setBounds(layout.filter.getX()+70,layout.filter.getY()+5,layout.filter.getWidth()-78,21);
    const auto macroNames=SpaceInfinityProcessor::macroNames();
    const auto macroArea=layout.macros.reduced(7).withTrimmedTop(18);
    const int macroWidth=macroArea.getWidth()/2,macroHeight=macroArea.getHeight()/2;
    for(size_t i=0;i<macros.size();++i){
        const int column=int(i)%2,row=int(i)/2;
        auto cell=juce::Rectangle<int>(macroArea.getX()+column*macroWidth,macroArea.getY()+row*macroHeight,macroWidth,macroHeight).reduced(2,1);
        macros[i].setBounds(cell.withTrimmedTop(18));
    }
    const auto envelope=layout.envelope.reduced(7);
    const int envHeight=juce::jmax(55,layout.envelope.getHeight()/2-22);
    auto envelopeKnobs=juce::Rectangle<int>(envelope.getX(),envelope.getY()+envHeight+29,envelope.getWidth(),envelope.getBottom()-envelope.getY()-envHeight-29);
    const int envIndices[]{2,13,14,3};
    for(int i=0;i<4;++i){
        auto cell=envelopeKnobs.removeFromLeft(envelopeKnobs.getWidth()/(4-i)).reduced(1,0);
        const auto index=size_t(envIndices[i]);
        labels[index].setText(index==14?"SUSTAIN":index==2?"ATTACK":index==3?"RELEASE":"DECAY",juce::dontSendNotification);
        labels[index].setFont(instrument::body(11.0f));
        labels[index].setBounds(cell.removeFromTop(15));
        knobs[index].setBounds(cell);
    }
    envelopeTab=layout.envelope.reduced(8,3).withHeight(18);
    longEnvelope.setBounds(envelopeTab.removeFromRight(88));
    envelopeGraph=layout.envelope.reduced(8).withTrimmedTop(19).withHeight(juce::jmax(55,layout.envelope.getHeight()/2-22));
    auto tabs=layout.motion.reduced(8,3).withHeight(19);
    const int tabWidth=tabs.getWidth()/3;
    for(auto& tab:lfoTabs)tab=tabs.removeFromLeft(tabWidth).reduced(2,0);
    auto motion=layout.motion.reduced(8).withTrimmedTop(26);
    auto shapeRow=motion.removeFromTop(24);
    lfoPower.setBounds(shapeRow.removeFromRight(80));vibratoPower.setBounds(shapeRow.removeFromRight(90));
    motionShape.setBounds(shapeRow.reduced(2,0));
    motion.removeFromTop(8);
    auto options=motion.removeFromBottom(28);
    lfoMode.setBounds(options.removeFromLeft(99).reduced(2,0));
    lfoSync.setBounds(options.removeFromLeft(76).reduced(2,0));
    motionBars.setBounds(options.reduced(2,0));
    lfoSpeed.setBounds(options.reduced(2,0));
    motionGraph=motion.reduced(4,6);
    sourceHeader.setVisible(false);
    sampleOsc.setBounds(layout.oscillators[0].getX()+12,layout.oscillators[0].getY()+4,110,22);sampleGrains.setBounds(layout.oscillators[1].getX()+190,layout.oscillators[1].getY()+4,78,22);
    const int subWidth=workbench?workbench->performanceWidth():132,subTop=h-210;sampleGainLabel.setBounds(38,subTop+29,subWidth-16,13);sampleGainKnob.setBounds(38,subTop+42,subWidth-16,60);
    importButton.setBounds(36,subTop+4,subWidth-12,20);sampleRoot.setBounds(68,subTop+74,subWidth-42,21);sampleTrim[0].setBounds(68,subTop+28,subWidth-42,20);sampleTrim[1].setBounds(68,subTop+51,subWidth-42,20);sampleLoop.setBounds(34,subTop+103,subWidth/2-4,22);sampleReverse.setBounds(34+subWidth/2,subTop+103,subWidth/2-4,22);for(int i=0;i<3;++i)samplerLabels[size_t(i)].setBounds(36,subTop+28+i*23,32,20);
    if(workbench){const int toolsY=layout.macros.getY()+166;importButton.setBounds(36,toolsY,subWidth-12,18);sampleGainLabel.setBounds(38,toolsY+20,subWidth-16,12);sampleGainKnob.setBounds(38,toolsY+32,subWidth-16,52);sampleLoop.setBounds(34,toolsY+86,subWidth/2-4,20);sampleReverse.setBounds(34+subWidth/2,toolsY+86,subWidth/2-4,20);}
    {
        // Keep hidden sampler controls laid out too: automation can switch
        // sources without resizing the editor.
        // Playback belongs with the sample, rather than under performance macros.
        const auto sampleArea=layout.oscillators[0];const int toolsX=sampleArea.getRight()-106,toolsY=sampleArea.getY()+103+extra;
        if(samplerControls[0])samplerControls[0]->setBounds(sampleArea.getX()+7,toolsY,sampleArea.getWidth()-120,sampleArea.getHeight()-110-extra);
        importButton.setBounds(toolsX+4,toolsY+4,90,18);
        sampleGainLabel.setText("GAIN",juce::dontSendNotification);
        sampleGainKnob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,42,16);
        sampleGainLabel.setBounds(toolsX+4,toolsY+28,42,12);
        sampleGainKnob.setBounds(toolsX+4,toolsY+41,42,57);
        samplePanLabel.setBounds(toolsX+52,toolsY+28,42,12);
        samplePanKnob.setBounds(toolsX+52,toolsY+41,42,57);
        sampleLoop.setBounds(toolsX+4,toolsY+101,90,21);
        sampleReverse.setBounds(toolsX+4,toolsY+126,90,21);
        samplePitchButton.setBounds(toolsX+4,toolsY+151,90,19);
    }
    for(int row=0;row<6;++row){
        auto region=effectRowBounds(w,h,row).reduced(9,5);
        rackEnabled[size_t(row)].setBounds(region.removeFromLeft(118).withSizeKeepingCentre(118,27));
        int count=0;
        for(const auto& control:effectControls)if(control.row==row)++count;
        const int slots=count<5?5:count;
        const int cellWidth=region.getWidth()/slots;
        for(size_t i=0;i<effectControls.size();++i){
            if(effectControls[i].row!=row)continue;
            auto cell=region.removeFromLeft(cellWidth).reduced(3,0);
            rackLabels[i].setBounds(cell.removeFromTop(17));
            rackControls[i].setBounds(cell);
        }
        if(row==4){
            auto cell=region.reduced(4,0);
            cell.removeFromTop(16);
            delaySync.setBounds(cell.removeFromTop(24));
            cell.removeFromTop(4);
            delayMode.setBounds(cell.removeFromTop(24));
        }
        if(row==5)reverbSpace.setBounds(region.reduced(4,0).withSizeKeepingCentre(region.getWidth()-8,26));
    }
    eqButton.setBounds(36,h-53,155,29);
    if(workbench){workbench->setBounds(30,layout.macros.getY(),w-60,layout.macros.getHeight());workbench->setToneWidth(layout.envelope.getWidth()*3+16);}
    const auto lfoSize=workbench?workbench->lfoPanelSize():juce::Point<int>(220,214);
    if(filterEnvelope){filterEnvelope->setBounds(layout.macros.getRight()-layout.envelope.getWidth(),layout.macros.getY(),layout.envelope.getWidth(),lfoSize.y);if(workbench)filterEnvelope->matchGraphSize(workbench->ampGraphSize());}
    noiseBounds=layout.noise;
    noiseHeader.setBounds(noiseBounds.getX()+8,noiseBounds.getY()+4,100,16);noiseHeader.setFont(instrument::heading(10));noiseHeader.setColour(juce::Label::textColourId,HardwareTheme::activeLight());
    noiseType.setBounds(noiseBounds.getX()+8,noiseBounds.getY()+38,noiseBounds.getWidth()-89,28);
    noiseLevel.setBounds(noiseBounds.getRight()-75,noiseBounds.getY()+38,67,62);noiseLevelLabel.setBounds(noiseBounds.getRight()-75,noiseBounds.getY()+23,67,13);noiseLevel.setTextBoxStyle(juce::Slider::TextBoxBelow,false,56,14);
    noiseOpen.setButtonText("EDIT");noiseOpen.setBounds(noiseBounds.getRight()-46,noiseBounds.getY()+3,40,18);
    if(subPanel)subPanel->setBounds(layout.sub);
    subOpen.setButtonText("EDIT");subOpen.setBounds(layout.sub.getRight()-46,layout.sub.getY()+2,40,18);
    if(keyboard){keyboard->setBounds(194,h-73,w-224,64);keyboard->setKeyWidth(juce::jlimit(14.0f,24.0f,float(w-224)/42));keyboard->setLowestVisibleKey(36);}
    for(int i=0;i<2;++i){auto r=layout.oscillators[i];gainLabels[size_t(i)].setBounds(oscillatorGains[size_t(i)].getBounds().translated(0,-15).withHeight(13));}
    const int routeWidth=(layout.filter.getWidth()-10)/4;for(int i=0;i<4;++i){const char* names[]{"A","B","SUB","NOISE"};filterRoutes[size_t(i)].setButtonText(routeWidth<52?(i==2?"S":i==3?"N":names[i]):names[i]);filterRoutes[size_t(i)].setBounds(layout.filter.getX()+5+i*routeWidth,layout.filter.getBottom()-28,routeWidth,22);}
    if(workbench){
        const auto panel=layout.voice;
        const int x=panel.getX()+8,y=panel.getY();
        analogueOn.setBounds(panel.getRight()-145,y+3,100,19);analogueLabButton.setBounds(panel.getRight()-40,y+3,34,19);
        voiceMode.setBounds(x,y+43,84,27);
        portamentoLabel.setText("GLIDE",juce::dontSendNotification);portamentoLabel.setBounds(x+88,y+30,62,13);portamento.setBounds(x+88,y+45,62,55);
        labels[5].setText("BALANCE",juce::dontSendNotification);labels[5].setBounds(x+152,y+30,62,13);knobs[5].setBounds(x+152,y+45,62,55);
        meltLabel.setText("MELT",juce::dontSendNotification);meltLabel.setBounds(x+216,y+30,62,13);melt.setBounds(x+216,y+45,62,55);
        lifeButton.setBounds(x+144,y+3,88,19);
        analogueLabel.setBounds(x+282,y+30,96,13);analogueCharacter.setBounds(x+294,y+45,72,55);
    }

    // Global output stays in one place on Main, FX and Gate, outside
    // the filter signal controls. Its readout and clipping meter stay together.
    labels[12].setText("MASTER",juce::dontSendNotification);
    labels[12].setBounds(w-554,89,56,22);
    knobs[12].setSliderStyle(juce::Slider::LinearHorizontal);
    knobs[12].setTextBoxStyle(juce::Slider::TextBoxRight,false,60,20);
    knobs[12].setBounds(w-494,88,138,25);
    knobs[12].setColour(juce::Slider::thumbColourId,HardwareTheme::activeLight());
    masterReadout.setBounds(w-350,86,68,28);
    stereoOutputMeter.setBounds(w-276,85,246,30);
    if(workbench)updateSourceControls();
    fitButton.setBounds(408,86,48,25);inspectButton.setBounds(355,86,48,25);
    helpButton.setBounds(461,86,78,25);
    sampleAssistButton.setBounds(layout.oscillators[0].getX()+8,layout.oscillators[0].getY()+8,54,20);sampleAssistButton.setVisible(!fxPage&&processor.state.getRawParameterValue("source")->load()>0);
    refreshModulationIndicators();
    for(auto* child:getChildren())if(!dynamic_cast<juce::CallOutBox*>(child)&&!dynamic_cast<juce::ResizableCornerComponent*>(child)&&!dynamic_cast<juce::ResizableBorderComponent*>(child))child->setTransform(interfaceTransform());
    if(popup&&popupContent){
        popupContent->fitWithin(getWidth()-64,getHeight()-64);
        popup->updatePosition(popupAnchor.transformedBy(interfaceTransform()).toNearestInt(),getLocalBounds());
    }
}
juce::AudioProcessorEditor* SpaceInfinityProcessor::createEditor(){return new SpaceInfinityEditor(*this);}

void SpaceInfinityEditor::showPage(int page){closePopup();page=juce::jlimit(0,3,page);if(page==1)processor.replacePresetEffectsWithRack();auxiliaryPage=page>=2?page-1:0;fxPage=page!=0;updatePage();}
void SpaceInfinityEditor::itemDragMove(const juce::DragAndDropTarget::SourceDetails& d){if(fxTab.getBounds().contains(toLogical(d.localPosition.toFloat()).roundToInt())){if(!fxPage||auxiliaryPage!=0)showPage(1);}else if(mainTab.getBounds().contains(toLogical(d.localPosition.toFloat()).roundToInt())){if(fxPage)showPage(0);}else if(gateTab.getBounds().contains(toLogical(d.localPosition.toFloat()).roundToInt())){if(auxiliaryPage!=1)showPage(2);}else if(arpTab.getBounds().contains(toLogical(d.localPosition.toFloat()).roundToInt())){if(auxiliaryPage!=2)showPage(3);}else if(eqButton.isVisible()&&eqButton.getBounds().contains(toLogical(d.localPosition.toFloat()).roundToInt())&&(!popupContent||popupContent->panelName()!="Seven-band EQ"))openPopup(std::make_unique<EqPanel>(processor),eqButton.getBounds());}

void SpaceInfinityEditor::fitToScreen(){
    const auto& displays=juce::Desktop::getInstance().getDisplays();auto* display=displays.getDisplayForRect(getScreenBounds());if(!display)display=displays.getPrimaryDisplay();if(!display)return;
    const auto usable=display->userArea.reduced(24,40);const double scale=juce::jmin(1.0,usable.getWidth()/1280.0,usable.getHeight()/double(layoutHeight()));setSize(juce::jmax(640,juce::roundToInt(1280*scale)),juce::jmax(layoutHeight()/2,juce::roundToInt(layoutHeight()*scale)));
}


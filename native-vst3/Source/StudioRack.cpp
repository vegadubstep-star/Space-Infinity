#include "StudioRack.h"
#include "StudioParameters.h"
#include "EffectControls.h"
#include "WorkflowControls.h"
#include "TimingReadout.h"
#include "FrequencySplitter.h"
#include "StudioFxDisplays.h"
#include <complex>
namespace {
using SliderBinding=juce::AudioProcessorValueTreeState::SliderAttachment;
using ChoiceBinding=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonBinding=juce::AudioProcessorValueTreeState::ButtonAttachment;
class Knob final : public juce::Component {
public:
    Knob(SpaceInfinityProcessor& p,const juce::String& id,const juce::String& text):binding(p.state,id,slider){
        label.setText(text.toUpperCase(),juce::dontSendNotification);label.setJustificationType(juce::Justification::centred);label.setFont(instrument::body(10.5f));
        slider.initialiseModulation(p,id);slider.setName(text);slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,78,16);
        slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        juce::String unit;
        for(const auto& c:studioControls)if(id==c.id)unit=c.unit;
        for(const auto& c:effectControls)if(id==c.id)unit=c.unit;
        if(id=="compThreshold")unit="dB";
        if(id=="compRatio")unit=":1";
        if(id.containsIgnoreCase("attack")||id.containsIgnoreCase("release"))unit="ms";
        if(id=="gateLow"||id=="gateHigh")unit="Hz";
        if(id.contains("Depth")||id=="convolverMix"||id=="gateDepth"||id=="gateSwing")unit="%";
        if(id=="sidechainThreshold"||id.startsWith("fxOutput")||id.contains("Wet")&&id.endsWith("Gain"))unit="dB";
        if(id.contains("Wet")&&id.endsWith("Freq"))unit="Hz";
        if(id=="flangerStereo")unit="deg";if(id=="distFrequency"||id=="distTone"){auto range=slider.getNormalisableRange();range.setSkewForCentre(id=="distTone"?5000:1200);slider.setNormalisableRange(range);}if(id=="distDrive"||id=="distMix"||id=="distFilterMorph")unit="%";if(id=="distFrequency"||id=="distTone")unit="Hz";if(id=="distInput")unit="dB";
        if(id=="flangerRate"||id.contains("Wet")&&id.endsWith("Freq")){auto range=slider.getNormalisableRange();range.setSkewForCentre(id=="flangerRate"?.35:1000);slider.setNormalisableRange(range);}
        slider.setMouseDragSensitivity(350);
        if(id=="echoTimeL"||id=="echoTimeR")slider.getProperties().set("derivedTimeReadout",true);
        slider.textFromValueFunction=[unit,id,processor=&p](double value){if(id=="echoTimeL"||id=="echoTimeR"){const bool right=id=="echoTimeR"&&processor->state.getRawParameterValue("echoLink")->load()<.5f;const int sync=int(processor->state.getRawParameterValue(right?"echoSyncR":"echoSyncL")->load());if(sync>0){constexpr double beats[]{0,.0625,.125,.25,.5,1,2,4};return juce::String(60000/processor->hostBpm()*beats[juce::jlimit(1,7,sync)],1)+" ms";}}if(id=="echoTimeL"||id=="echoTimeR")return controlresponse::timeText(value);if(id.startsWith("fxOutput")&&value<=-24)return juce::String("MUTE");return juce::String(unit=="%"?value*100:value,unit=="Hz"?(value<1?3:value<10?2:value<100?1:0):unit=="%"?0:unit=="s"?3:1)+(unit.isEmpty()?"":" "+unit);};
        slider.valueFromTextFunction=[unit,id](const juce::String& s){if(id.startsWith("fxOutput")&&(s.containsIgnoreCase("mute")||s.containsIgnoreCase("inf")))return -24.0;if(id=="chorusRate"||id=="flangerRate"||id=="phaserRate")return timingui::frequencyFromText(s);
            if(unit=="Hz")return s.getDoubleValue()*(s.containsIgnoreCase("khz")?1000:1);
            if(unit=="s")return timingui::secondsFromText(s);
            if(unit=="ms"&& !s.containsIgnoreCase("ms") && (s.trim().endsWithIgnoreCase("s")||s.containsIgnoreCase("sec")))return s.getDoubleValue()*1000;
            return s.getDoubleValue()/(unit=="%"?100:1);};
        auto* parameter=p.state.getParameter(id);slider.setDoubleClickReturnValue(true,parameter->convertFrom0to1(parameter->getDefaultValue()));
        slider.setTooltip(text+((id=="chorusRate"||id=="flangerRate"||id=="phaserRate")?" — enter Hz or cycle time, e.g. 2 s":"")+(id.startsWith("fxOutput")?" — full stage output; fully left = MUTE":"")+" — drag to adjust; Shift for fine adjustment; double-click resets.");
        if(id=="compThreshold")slider.setTooltip("Threshold in dB: lower values make compression start earlier. Turning clockwise raises the threshold and reduces compression. Shift-drag for fine adjustment.");
        if(id=="compRatio")slider.setTooltip("Ratio: 4:1 means 4 dB above the threshold becomes 1 dB at the output. Turning clockwise increases compression. Shift-drag for fine adjustment.");
        slider.updateText();
        addAndMakeVisible(label);addAndMakeVisible(slider);
    }
    void resized()override{label.setBounds(0,0,getWidth(),13);slider.setBounds(0,13,getWidth(),getHeight()-13);}
    ModSlider slider;juce::Label label;SliderBinding binding;
};
class Choice final : public juce::Component {
public:
    Choice(SpaceInfinityProcessor& p,const char* id,const char* text):binding(p.state,id,box){
        auto* parameter=dynamic_cast<juce::AudioParameterChoice*>(p.state.getParameter(id));if(parameter)box.addItemList(parameter->choices,1);
        box.setSelectedItemIndex(int(p.state.getRawParameterValue(id)->load()),juce::dontSendNotification);
        box.setTooltip(text);addAndMakeVisible(box);
    }
    void resized()override{box.setBounds(getLocalBounds());}
    juce::ComboBox box;ChoiceBinding binding;
};
class Switch final : public juce::Component {
public:
    Switch(SpaceInfinityProcessor& p,const char* id,const char* text):binding(p.state,id,button){button.setButtonText(text);addAndMakeVisible(button);}
    void resized()override{button.setBounds(getLocalBounds());}
    juce::ToggleButton button;ButtonBinding binding;
};
class Module : public juce::Component {
public:
    Module(SpaceInfinityProcessor& p,juce::String name,const char* enable):processor(p),title(std::move(name)),power(p,enable,""){addAndMakeVisible(power);setName(title);}
    void paint(juce::Graphics& g)override{
        HardwareTheme::module(g,getLocalBounds().toFloat(),false,int(getProperties()["materialVariant"]));
        HardwareTheme::panelMetal(g,{1,1,float(getWidth()-2),28},3);
        g.setColour(juce::Colour(power.button.getToggleState()?0xffe2edf4:0xff919dab));instrument::engraved(g,title,{38,2,210,26},12,power.button.getToggleState());
        power.setBounds(8,3,28,24);
    }
    Knob& knob(const char* id,const char* name){auto k=std::make_unique<Knob>(processor,id,name);auto& result=*k;addAndMakeVisible(*k);knobs.push_back(std::move(k));return result;}
    Choice& choice(const char* id,const char* text){auto k=std::make_unique<Choice>(processor,id,text);auto& result=*k;addAndMakeVisible(*k);choices.push_back(std::move(k));return result;}
    Switch& toggle(const char* id,const char* text){auto k=std::make_unique<Switch>(processor,id,text);auto& result=*k;addAndMakeVisible(*k);switches.push_back(std::move(k));return result;}
    void row(juce::Rectangle<int> area,int first,int count){const int w=area.getWidth()/juce::jmax(1,count);for(int i=0;i<count;++i)knobs[size_t(first+i)]->setBounds(area.getX()+i*w,area.getY(),w,area.getHeight());}
    SpaceInfinityProcessor& processor;juce::String title;Switch power;
    std::vector<std::unique_ptr<Knob>> knobs;std::vector<std::unique_ptr<Choice>> choices;std::vector<std::unique_ptr<Switch>> switches;
};
class CompGraph final : public juce::Component {
public:
    explicit CompGraph(SpaceInfinityProcessor& p):processor(p){setTooltipText();}
    void paint(juce::Graphics& g)override{
        HardwareTheme::display(g,getLocalBounds().toFloat().reduced(3));const auto levels=processor.compressorLevels(),reduction=processor.compressorReduction();
        if(processor.state.getRawParameterValue("compMode")->load()<.5f){g.setColour(juce::Colour(0xffb2c6d3));g.setFont(instrument::body(10));g.drawText("LEGACY DEPTH MODE",getLocalBounds(),juce::Justification::centred);return;}
        const int bands=processor.state.getRawParameterValue("compMode")->load()>1.5f?3:1;for(int i=0;i<bands;++i){auto r=juce::Rectangle<int>(8,10+i*(getHeight()-20)/bands,getWidth()-16,(getHeight()-20)/bands-5);
            const float db=juce::Decibels::gainToDecibels(levels[size_t(i)],-60.0f),fill=juce::jlimit(0.0f,1.0f,(db+60)/60);
            g.setColour(juce::Colour(0xff76ceff));g.fillRect(r.withWidth(int(r.getWidth()*fill)));
            g.setColour(juce::Colour(0xffc6a044));g.fillRect(r.withY(r.getBottom()-4).withHeight(3).withWidth(int(r.getWidth()*juce::jlimit(0.0f,1.0f,reduction[size_t(i)]/36))));
            const char* ids[]{"compLowOffset","compMidOffset","compHighOffset"};const float threshold=processor.state.getRawParameterValue("compThreshold")->load()+(bands==3?processor.state.getRawParameterValue(ids[i])->load():0);
            const int x=r.getX()+int(r.getWidth()*juce::jlimit(0.0f,1.0f,(threshold+60)/60));g.setColour(juce::Colour(0xffc6a044));g.drawVerticalLine(x,float(r.getY()),float(r.getBottom()));
            g.setFont(instrument::digital(9));g.setColour(instrument::colour(instrument::text));g.drawText(juce::String(bands==1?"GR ":i==0?"L ":i==1?"M ":"H ")+juce::String(reduction[size_t(i)],1)+" dB GR",r,juce::Justification::centredLeft);
        }
    }
    void mouseDown(const juce::MouseEvent& e)override{band=juce::jlimit(0,2,e.y*3/juce::jmax(1,getHeight()));parameter()->beginChangeGesture();initial=parameter()->convertFrom0to1(parameter()->getValue());}
    void mouseDrag(const juce::MouseEvent& e)override{if(band<0)return;parameter()->setValueNotifyingHost(parameter()->convertTo0to1(juce::jlimit(-24.0f,24.0f,initial-float(e.getDistanceFromDragStartY())*.3f)));}
    void mouseUp(const juce::MouseEvent&)override{if(band>=0)parameter()->endChangeGesture();band=-1;}
    ~CompGraph()override{if(band>=0)parameter()->endChangeGesture();}
private:
    SpaceInfinityProcessor& processor;int band=-1;float initial=0;
    juce::RangedAudioParameter* parameter(){const char* ids[]{"compLowOffset","compMidOffset","compHighOffset"};return processor.state.getParameter(ids[band]);}
    void setTooltipText(){setName("Compressor band meters — drag each lane to adjust its threshold");}
};
class CompressorModule final : public Module {
public:
    explicit CompressorModule(SpaceInfinityProcessor& p):Module(p,"MULTIBAND","compEnabled"),graph(p){
        choice("compMode","Compressor mode");toggle("compLimit","PEAK CEILING");
        const char* ids[]{"compThreshold","compRatio","compAttack","compRelease","compGain","compMix","compXLow","compBelow","compXHigh","compLowGain","compMidGain","compHighGain","compOutput","compAmount"};
        const char* names[]{"THRESH","RATIO","ATTACK","RELEASE","GAIN","MIX","X-LOW","BELOW","X-HIGH","LOW","MID","HIGH","LEVEL","LEGACY DEPTH"};
        for(int i=0;i<14;++i)knob(ids[i],names[i]);addAndMakeVisible(graph);
    }
    void resized()override{choices[0]->setBounds(getWidth()-290,4,135,22);const int mode=int(processor.state.getRawParameterValue("compMode")->load());switches[0]->setVisible(mode!=0);switches[0]->setBounds(getWidth()-150,4,145,22);for(auto& k:knobs)k->setVisible(false);const auto place=[&](std::initializer_list<int> indices,int y,int width){int i=0;const int cell=width/int(indices.size());for(int index:indices){knobs[size_t(index)]->setVisible(true);knobs[size_t(index)]->setBounds(8+i++*cell,y,cell,77);}};if(mode==0)place({0,1,2,3,13},45,getWidth()-16);else{place({0,1,2,3,4,5},38,getWidth()-250);if(mode==2)place({6,7,8,9,10,11},126,getWidth()-16);}graph.setVisible(mode!=0);graph.setEnabled(mode==2);graph.setBounds(getWidth()-235,40,222,73);}
    CompGraph graph;
};
class DelayRepeatPanel final : public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;Choice mode,leftSync,rightSync;Knob left,right,softness;juce::ToggleButton link{"LINK L / R"};ButtonBinding linkBinding;juce::Label help,times;
    void timerCallback()override{const auto get=[this](const char* id){return p.state.getRawParameterValue(id)->load();};const bool active=get("echoShapeMode")>0,linked=get("echoLengthLink")>.5f;leftSync.setEnabled(active);rightSync.setEnabled(active&&!linked);link.setEnabled(active);left.setEnabled(active&&get("echoLengthSyncL")==0);right.setEnabled(active&&!linked&&get("echoLengthSyncR")==0);softness.setEnabled(active);static constexpr double beats[]{0,.0625,.125,.25,.5,1,2,4};const auto duration=[&](bool r){const int sync=int(get(r?"echoLengthSyncR":"echoLengthSyncL"));return sync?60/p.hostBpm()*beats[sync]:double(get(r?"echoLengthR":"echoLengthL"));};times.setText("L "+timingui::duration(duration(false))+"   |   R "+timingui::duration(duration(!linked)),juce::dontSendNotification);}
public:
    explicit DelayRepeatPanel(SpaceInfinityProcessor& processor):p(processor),mode(p,"echoShapeMode","Repeat shape"),leftSync(p,"echoLengthSyncL","Left length sync"),rightSync(p,"echoLengthSyncR","Right length sync"),left(p,"echoLengthL","LENGTH L"),right(p,"echoLengthR","LENGTH R"),softness(p,"echoSoftness","SOFTNESS"),linkBinding(p.state,"echoLengthLink",link){setName("Delay repeat length");setSize(600,270);for(auto* c:std::array<juce::Component*,9>{&mode,&leftSync,&rightSync,&left,&right,&softness,&link,&help,&times})addAndMakeVisible(*c);help.setText("Gate, fade or swell each echo. Choose milliseconds or a musical note length.",juce::dontSendNotification);help.setFont(instrument::body(12));times.setFont(instrument::digital(12));for(auto* k:{&left,&right}){k->slider.textFromValueFunction=timingui::duration;k->slider.valueFromTextFunction=timingui::secondsFromText;k->slider.updateText();}softness.slider.textFromValueFunction=[](double v){return juce::String(v*100,0)+"%";};softness.slider.valueFromTextFunction=[](const juce::String& t){return t.getDoubleValue()/100;};softness.slider.updateText();link.setTooltip("Give the left and right echoes the same length. Turn off for independent stereo articulation.");startTimerHz(10);timerCallback();}
    ~DelayRepeatPanel()override{stopTimer();}
    void resized()override{mode.setBounds(12,8,225,28);link.setBounds(260,8,150,28);help.setBounds(12,43,getWidth()-24,32);left.setBounds(30,86,160,90);right.setBounds(220,86,160,90);softness.setBounds(410,86,160,90);leftSync.setBounds(20,190,180,26);rightSync.setBounds(210,190,180,26);times.setBounds(20,230,getWidth()-40,26);}
};
class DelayModule final : public Module,public PopupHost {
    juce::TextButton repeats{"REPEAT LENGTH"};std::unique_ptr<PopupSurface> repeatPanel;std::unique_ptr<juce::CallOutBox> repeatBox;
public:
    explicit DelayModule(SpaceInfinityProcessor& p):Module(p,"STEREO DELAY","delayEnabled"),graph(p){
        choice("echoMode","Delay routing");choice("echoSyncL","Left BPM / milliseconds");choice("echoSyncR","Right BPM / milliseconds");toggle("echoLink","LINK");toggle("echoHQ","HQ");
        const char* ids[]{"echoTimeL","echoTimeR","echoOffsetL","echoOffsetR","delayFeedback","echoFrequency","echoBandwidth","echoMix","echoOutput","delayTime","delayTone","delay"};
        const char* names[]{"TIME L","TIME R","OFFSET L","OFFSET R","FEEDBACK","FREQ","Q / WIDTH","MIX","LEVEL","LEGACY TIME","LEGACY TONE","LEGACY MIX"};
        for(int i=0;i<12;++i)knob(ids[i],names[i]);addAndMakeVisible(graph);addAndMakeVisible(repeats);repeats.setName("Edit delay repeat length");repeats.setTooltip("Optionally shorten each echo, with a gate, fading tail or swell. Edit L/R lengths independently or use beat sync.");repeats.onClick=[this]{auto* root=getTopLevelComponent();if(auto* host=dynamic_cast<PopupHost*>(root))host->dismissPopupsFor(this);dismissPopupsFor(nullptr);const juce::Component::SafePointer<DelayModule> safe(this);repeatPanel=std::make_unique<PopupSurface>(std::make_unique<DelayRepeatPanel>(processor),root->getWidth()-64,root->getHeight()-64,[safe]{if(safe)safe->dismissPopupsFor(nullptr);});repeatBox=std::make_unique<juce::CallOutBox>(*repeatPanel,root->getLocalArea(&repeats,repeats.getLocalBounds()),root);repeatBox->setAlwaysOnTop(true);repeatBox->toFront(false);repeatBox->enterModalState(false,nullptr,false);};
    }
    ~DelayModule()override{dismissPopupsFor(nullptr);}
    void dismissPopupsFor(juce::Component* keep)override{if(keep&&repeatPanel&&(keep==repeatPanel.get()||repeatPanel->isParentOf(keep)))return;repeatBox.reset();repeatPanel.reset();}
    void visibilityChanged()override{if(!isShowing())dismissPopupsFor(nullptr);}
    void resized()override{
        choices[0]->setBounds(200,4,145,22);repeats.setBounds(355,4,135,22);const bool legacy=processor.state.getRawParameterValue("echoMode")->load()<.5f,linked=processor.state.getRawParameterValue("echoLink")->load()>.5f;
        for(int i=0;i<12;++i)knobs[size_t(i)]->setVisible(legacy?(i==4||i>=9):i<9);for(auto& t:switches)t->setVisible(!legacy);choices[1]->setVisible(!legacy);choices[2]->setVisible(!legacy);
        graph.setVisible(true);graph.setBounds(12,40,juce::jmin(285,getWidth()/3),170);const int x=graph.getRight()+10,w=getWidth()-x-10;
        if(legacy){const int order[]{9,4,10,11};for(int i=0;i<4;++i)knobs[size_t(order[i])]->setBounds(x+i*w/4,62,w/4,85);return;}
        switches[0]->setBounds(getWidth()-155,4,75,22);switches[1]->setBounds(getWidth()-80,4,70,22);row({x,39,w,78},0,4);
        knobs[0]->setEnabled(processor.state.getRawParameterValue("echoSyncL")->load()<.5f);knobs[1]->setEnabled(!linked&&processor.state.getRawParameterValue("echoSyncR")->load()<.5f);knobs[3]->setEnabled(!linked);choices[2]->setEnabled(!linked);
        choices[1]->setBounds(x,120,110,22);choices[2]->setBounds(x+116,120,110,22);row({x,151,w,76},4,5);
    }
    studiofx::DelayDisplay graph;
};
class ConvolverModule final : public Module,public juce::FileDragAndDropTarget {
public:
    explicit ConvolverModule(SpaceInfinityProcessor& p):Module(p,"CONVOLVER","convolverEnabled"),graph(p){
        addAndMakeVisible(graph);
        choice("irPreset","Impulse library");choice("irSync","Pre-delay BPM / milliseconds");toggle("irMinimumPhase","MIN PHASE");toggle("irReverse","REVERSE");
        const char* ids[]{"irSize","irTone","irPredelay","irAttack","irDecay","irDamp","irGain","convolverMix","irOutput"};
        const char* names[]{"SIZE","TONE","PRE-DELAY","ATTACK","DECAY","DAMP","IR DRIVE","DRY / WET","WET LEVEL"};for(int i=0;i<9;++i)knob(ids[i],names[i]);
        for(auto* b:{&previous,&next,&load,&advanced})addAndMakeVisible(*b);
        advanced.setClickingTogglesState(true);advanced.onClick=[this]{resized();repaint();};previous.onClick=[this]{step(-1);};next.onClick=[this]{step(1);};load.onClick=[this]{open();};
        setName("CONVOLVER — drop a WAV impulse here; imported IR is embedded in presets");
    }
    bool isInterestedInFileDrag(const juce::StringArray& files)override{return files.size()==1&&files[0].endsWithIgnoreCase(".wav");}
    void filesDropped(const juce::StringArray& files,int,int)override{if(files.size())import(juce::File(files[0]));}
    void paint(juce::Graphics& g)override{Module::paint(g);g.setColour(instrument::colour(instrument::secondary));g.setFont(instrument::body(10));g.drawText("IR saved inside your preset",12,advanced.getToggleState()?155:185,getWidth()/3,14,juce::Justification::centredLeft);}
    void resized()override{graph.setBounds(12,42,getWidth()/3-5,advanced.getToggleState()?111:142);choices[0]->setBounds(150,4,175,22);previous.setBounds(330,4,24,22);next.setBounds(357,4,24,22);load.setBounds(386,4,77,22);
        const bool full=advanced.getToggleState();for(auto& k:knobs)k->setVisible(full);for(auto& t:switches)t->setVisible(full);choices[1]->setVisible(full);
        advanced.setBounds(12,202,juce::jmin(150,getWidth()/3-10),22);
        if(full){switches[0]->setBounds(getWidth()-230,4,115,22);switches[1]->setBounds(getWidth()-115,4,110,22);row({getWidth()/3+20,42,getWidth()*2/3-30,82},0,6);row({getWidth()/3+20,137,getWidth()*2/3-30,79},6,3);choices[1]->setBounds(12,174,getWidth()/3-10,22);}
        else{const int ids[]{0,1,2,4,7};const int x=getWidth()/3+20,width=getWidth()*2/3-30;for(int i=0;i<5;++i){auto& k=knobs[size_t(ids[i])];k->setVisible(true);k->setBounds(x+i*width/5,50,width/5,84);}}
    }
private:
    studiofx::ImpulseDisplay graph;
    juce::TextButton previous{"<"},next{">"},load{"LOAD IR"},advanced{"ADVANCED"};std::unique_ptr<juce::FileChooser> chooser;
    void step(int direction){auto& box=choices[0]->box;box.setSelectedItemIndex((box.getSelectedItemIndex()+direction+5)%5,juce::sendNotificationSync);}
    void import(const juce::File& file){const auto r=processor.importImpulse(file);if(r.failed())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Impulse response",r.getErrorMessage());repaint();}
    void open(){chooser=std::make_unique<juce::FileChooser>("Load impulse response",juce::File{},"*.wav");juce::Component::SafePointer<ConvolverModule> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& c){if(safe&&c.getResult()!=juce::File{})safe->import(c.getResult());});}
};
class RhythmModule final:public Module {
    juce::TextButton edit{"OPEN GATE EDITOR"};
    FrequencySplitter splitter;
public:
    RhythmModule(SpaceInfinityProcessor& p,std::function<void()> open):Module(p,"TRANCE GATE / SIDECHAIN","gateEnabled"),splitter(p){
        addAndMakeVisible(edit);edit.onClick=std::move(open);toggle("pumpEnabled","SIDECHAIN");knob("gateDepth","GATE DEPTH");knob("pumpDepth","DUCK DEPTH");addAndMakeVisible(splitter);
    }
    void resized()override{switches[0]->setBounds(getWidth()-140,3,135,24);edit.setBounds(18,48,185,32);splitter.setBounds(215,34,juce::jmax(230,getWidth()-420),100);row({getWidth()-200,36,190,82},0,2);}
};
class FlangerModule final:public Module {
public:
    explicit FlangerModule(SpaceInfinityProcessor& p):Module(p,"STEREO FLANGER","flangerEnabled"),graph(p,5){
        addAndMakeVisible(graph);
        choice("flangerMode","Legacy / smooth stereo flanger");
        const char* ids[]{"flangerRate","flangerDepth","flangerDelay","flangerFeedback","flangerStereo","flanger"};
        const char* names[]{"RATE","DEPTH","DELAY","FEEDBACK","STEREO","MIX"};for(int i=0;i<6;++i)knob(ids[i],names[i]);
    }
    void resized()override{choices[0]->setBounds(getWidth()-180,4,170,22);graph.setBounds(12,40,juce::jmin(285,getWidth()/3),170);row({graph.getRight()+8,62,getWidth()-graph.getRight()-16,85},0,6);knobs[4]->setEnabled(processor.state.getRawParameterValue("flangerMode")->load()>.5f);}
    studiofx::StereoDisplay graph;
};
class WetEQPanel final:public juce::Component {
    std::vector<std::unique_ptr<Knob>> controls;
public:
    WetEQPanel(SpaceInfinityProcessor& p,const juce::String& prefix){setName(prefix+" three-band wet EQ");for(int b=0;b<3;++b)for(int f=0;f<3;++f){const auto id=prefix+(b==0?"Low":b==1?"Mid":"High")+(f==0?"Freq":f==1?"Gain":"Q");auto k=std::make_unique<Knob>(p,id,f==0?"FREQUENCY":f==1?"GAIN":"Q");addAndMakeVisible(*k);controls.push_back(std::move(k));}}
    void resized()override{const int bandWidth=getWidth()/3;for(int i=0;i<9;++i)controls[size_t(i)]->setBounds((i/3)*bandWidth+(i%3)*bandWidth/3,28,bandWidth/3,76);}
    void paint(juce::Graphics& g)override{g.setColour(juce::Colour(0xff232629));g.fillRect(getLocalBounds());g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::heading(10));const int w=getWidth()/3;for(int b=0;b<3;++b){g.drawText(b==0?"WET EQ / LOW SHELF":b==1?"WET EQ / MID BELL":"WET EQ / HIGH SHELF",b*w+8,3,w-16,20,juce::Justification::centred);if(b)g.drawVerticalLine(b*w,7,float(getHeight()-6));}}
};
void paintPresetEffectIcon(juce::Graphics& g,int index,juce::Rectangle<float> bounds){
    juce::Path icon;
    const auto line=[&](float x0,float y0,float x1,float y1){icon.startNewSubPath(x0,y0);icon.lineTo(x1,y1);};
    switch(index){
        case 0:
            for(int i=0;i<3;++i){const float y=4.f+i*4;line(3,y,17,y);icon.addEllipse(5.f+3*i,y-1.25f,2.5f,2.5f);}
            break;
        case 1:
            for(int i=0;i<4;++i)line(3.f+i*4,15,3.f+i*4,4.f+i*2.6f);
            break;
        case 2:
            for(int i=0;i<7;++i){const float x=3+2.2f*i;const float h=6.f/(1.f+i*.38f);line(x,10-h,x,10+h);}
            break;
        case 3:
            icon.startNewSubPath(2,15);icon.lineTo(2,5);icon.lineTo(6,5);icon.lineTo(6,15);icon.lineTo(11,15);icon.lineTo(11,5);icon.lineTo(16,5);icon.lineTo(16,15);
            break;
        case 4:
        case 5:
        case 6:
            for(int j=0;j<2;++j)for(int i=0;i<=20;++i){
                const float x=2+i*.8f,y=10+j*2.f+std::sin(i*(index==5?.48f:.28f)+j*(index==6?1.65f:.74f))*3.4f;
                if(i==0)icon.startNewSubPath(x,y);else icon.lineTo(x,y);
            }
            break;
        case 7:
            for(int i=0;i<3;++i)icon.addCentredArc(5,10,5+i*3.f,5+i*3.f,0,.68f,2.46f,true);
            break;
        case 8:
            icon.startNewSubPath(2,15);icon.cubicTo(8,15,7,14,10,10);icon.cubicTo(13,6,12,5,18,5);
            break;
    }
    icon.applyTransform(juce::AffineTransform::scale(bounds.getWidth()/20,bounds.getHeight()/20)
                            .translated(bounds.getX(),bounds.getY()));
    g.strokePath(icon,juce::PathStrokeType(1.15f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
class EffectSlot final:public juce::Component,public juce::DragAndDropTarget {
    SpaceInfinityProcessor& p;int index,bodyHeight;juce::TextButton detail{"DETAIL"};juce::ToggleButton compare{"MATCH"};std::unique_ptr<WetEQPanel> eq;Knob output;float peak=0,heldPeak=0;int clip=0,peakHold=0;
public:
    juce::TextButton fold{"-"},earlier{"UP"},later{"DN"},remove{"x"};
    std::function<void()> onLayoutChanged;
    std::function<void(int,int)> onDrop;
    std::unique_ptr<Module> module;
    EffectSlot(SpaceInfinityProcessor& processor,int stage,std::unique_ptr<Module> body,int height):p(processor),index(stage),bodyHeight(height),output(p,"fxOutput"+juce::String(stage),"OUTPUT GAIN"),module(std::move(body)){
        detail.setClickingTogglesState(true);if(stage==0)detail.setButtonText("ADVANCED");detail.setName("FX detail view");detail.setTooltip("Show all controls and the wet EQ for this effect.");detail.onClick=[this]{resized();for(auto* parent=getParentComponent();parent;parent=parent->getParentComponent())if(auto* rack=dynamic_cast<StudioRack*>(parent)){rack->resized();break;}repaint();};compare.setName("FX comparison level match");compare.setToggleState(p.comparingEffectLevel(index),juce::dontSendNotification);compare.setTooltip("Temporary loudness comparison. Learns half a second of active input, then holds its trim. Not stored in presets; switch off before final level setting.");compare.onClick=[this]{p.compareEffectLevel(index,compare.getToggleState());};addAndMakeVisible(detail);addAndMakeVisible(compare);module->getProperties().set("materialVariant",stage%3);addAndMakeVisible(*module);addAndMakeVisible(output);if(stage==1||stage==7){eq=std::make_unique<WetEQPanel>(p,stage==1?"delayWet":"reverbWet");addAndMakeVisible(*eq);}setName(module->getName());}
    void configureHeader(){
        for(auto* button:{&fold,&earlier,&later,&remove})addAndMakeVisible(*button);
        fold.setName("Minimise effect");fold.setTooltip("Fold or expand this module. Audio keeps playing.");fold.onClick=[this]{p.collapsePresetEffect(index,!p.presetEffectCollapsed(index));if(onLayoutChanged)onLayoutChanged();};
        earlier.setName("Move effect earlier");later.setName("Move effect later");remove.setName("Remove effect");
        earlier.setTooltip("Move earlier in the audio chain");later.setTooltip("Move later in the audio chain");remove.setTooltip("Remove from the rack and bypass this effect. Settings are kept for re-adding.");
        earlier.onClick=[this]{p.movePresetEffect(index,-1);if(onLayoutChanged)onLayoutChanged();};later.onClick=[this]{p.movePresetEffect(index,1);if(onLayoutChanged)onLayoutChanged();};remove.onClick=[this]{p.setPresetEffectPresent(index,false);if(onLayoutChanged)onLayoutChanged();};
    }
    int bodySize()const{return detail.getToggleState()?juce::jmax(176,bodyHeight+(eq?110:0)):(index==1||index==2||index==4||index==5||index==6||index==7||index==8)?226:176;}
    int height()const{return p.presetEffectCollapsed(index)?30:bodySize()+30;}
    bool isInterestedInDragSource(const SourceDetails& d)override{return d.description.toString().startsWith("INFINITY:PRESET-FX:");}
    void itemDropped(const SourceDetails& d)override{if(onDrop)onDrop(d.description.toString().fromLastOccurrenceOf(":",false,false).getIntValue(),index);}
    void mouseDoubleClick(const juce::MouseEvent& e)override{
        if(e.y>=30||!e.mods.isLeftButtonDown())return;
        p.collapsePresetEffect(index,!p.presetEffectCollapsed(index));
        if(onLayoutChanged)onLayoutChanged();
    }
    void mouseDrag(const juce::MouseEvent& e)override{if(e.getMouseDownY()<30&&e.getDistanceFromDragStart()>5)if(auto* container=juce::DragAndDropContainer::findParentDragContainerFor(this))if(!container->isDragAndDropActive())container->startDragging("INFINITY:PRESET-FX:"+juce::String(index),this);}
    void resized()override{
        fold.setButtonText(p.presetEffectCollapsed(index)?"+":"-");fold.setBounds(getWidth()-128,3,28,24);earlier.setBounds(getWidth()-96,3,28,24);later.setBounds(getWidth()-64,3,28,24);remove.setBounds(getWidth()-32,3,28,24);
        const bool open=!p.presetEffectCollapsed(index);module->setVisible(open);output.setVisible(open);compare.setVisible(open);if(!open){detail.setVisible(false);if(eq)eq->setVisible(false);return;}
        const int bodyWidth=getWidth()-100;
        for(auto* child:module->getChildren())child->setVisible(true);
        module->setBounds(0,30,bodyWidth,detail.getToggleState()&&eq?bodyHeight:bodySize());module->resized();
        if(eq){eq->setVisible(detail.getToggleState());eq->setBounds(5,bodyHeight+30,bodyWidth-10,110);}
        detail.setVisible(index!=2&&index!=3);detail.setBounds(bodyWidth+10,33,80,23);compare.setBounds(bodyWidth+9,178,85,23);
        applyView();
        output.setBounds(bodyWidth+5,60,90,78);
    }
    void applyView(){
        module->getProperties().set("quickView",!detail.getToggleState());
        if(detail.getToggleState()||index==2||index==3)return;
        for(auto* child:module->getChildren())child->setVisible(child==&module->power);
        std::vector<int> selected;
        switch(index){
            case 0:selected=p.state.getRawParameterValue("compMode")->load()<.5f?std::vector<int>{0,1,2,13}:std::vector<int>{0,1,2,3,4,5};break;
            case 1:selected=p.state.getRawParameterValue("echoMode")->load()<.5f?std::vector<int>{9,4,10,11}:std::vector<int>{0,4,5,7};break;
            case 4:selected=p.state.getRawParameterValue("chorusEngine")->load()>.5f?std::vector<int>{0,1,2}:std::vector<int>{3,4,2};break;
            case 5:selected={0,1,3,5};break;
            case 6:selected={0,1,2,4};break;
            case 7:selected={0,1,2,3};break;
            case 8:selected={0,1,2,3};break;
        }
        const bool showReduction=index==0&&p.state.getRawParameterValue("compMode")->load()>.5f;
        const bool hasDisplay=index==1||index==4||index==5||index==6||index==7||index==8;const int start=hasDisplay?juce::jmin(285,module->getWidth()/3)+30:8;
        const int width=(getWidth()-100-start-8-(showReduction?240:0))/juce::jmax(1,int(selected.size()));
        for(size_t i=0;i<selected.size();++i){const auto at=size_t(selected[i]);if(at>=module->knobs.size())continue;auto& knob=*module->knobs[at];knob.setVisible(true);knob.setBounds(start+int(i)*width,58,width,86);}
        if(hasDisplay)for(auto* child:module->getChildren())if(dynamic_cast<studiofx::Display*>(child)||dynamic_cast<studiofx::StereoDisplay*>(child)||child->getName().startsWith("Distortion transfer curve")){
            child->setVisible(true);child->setBounds(12,40,juce::jmin(285,module->getWidth()/3),index==8?105:170);
        }
        if(!module->choices.empty()){module->choices[0]->setVisible(true);module->choices[0]->setBounds(module->getWidth()-185,4,175,22);}
        if(index==1&&p.state.getRawParameterValue("echoMode")->load()>.5f){module->choices[1]->setVisible(true);module->choices[1]->setBounds(start,160,130,23);}
        if(showReduction)if(auto* compressor=dynamic_cast<CompressorModule*>(module.get())){compressor->graph.setVisible(true);compressor->graph.setBounds(module->getWidth()-235,58,222,82);}
        int preset=0;for(auto* child:module->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child)){
            const auto text=button->getButtonText();if(index==8&&(text=="WARM"||text=="ACID"||text=="FUZZ")){button->setVisible(true);button->setBounds(12+preset++*87,148,80,23);}
            if(index==4&&p.state.getRawParameterValue("chorusEngine")->load()>.5f&&text.startsWith("I")){button->setVisible(true);const int modeWidth=(module->getWidth()-start-8)/4;button->setBounds(start+preset++*modeWidth,174,modeWidth-4,23);}
        }
    }
    void tick(bool visible=true){compare.setToggleState(p.comparingEffectLevel(index),juce::dontSendNotification);const float live=p.effectPeak(index);const bool clipped=p.effectClipping(index);peak=std::max(live,peak*.84f);if(live>=heldPeak){heldPeak=live;peakHold=16;}else if(peakHold>0)--peakHold;else heldPeak*=.94f;clip=clipped?40:std::max(0,clip-1);if(output.slider.getValue()<=-24&&live<.00001f){peak=0;heldPeak=0;peakHold=0;clip=0;}if(!visible)return;const float opacity=module->power.button.getToggleState()?1.f:.52f;for(auto* child:module->getChildren())if(child!=&module->power)child->setAlpha(opacity);module->resized();applyView();if(index==1)for(int i:{0,1})if(!module->knobs[size_t(i)]->isEnabled())module->knobs[size_t(i)]->slider.updateText();module->repaint();repaint();}
    void paint(juce::Graphics& g)override{
        HardwareTheme::module(g,getLocalBounds().toFloat());HardwareTheme::panelMetal(g,{1,1,float(getWidth()-2),28},3);
        const bool enabled=module->power.button.getToggleState();
        g.setColour(enabled?juce::Colour(0xff9ed3ed):instrument::colour(instrument::secondary));
        paintPresetEffectIcon(g,index,{28,6,18,18});
        g.setColour(instrument::colour(instrument::text));g.setFont(instrument::heading(10));
        g.drawText(module->title,53,2,getWidth()-285,26,juce::Justification::centredLeft);
        g.setColour(instrument::colour(instrument::secondary));
        for(int row=0;row<3;++row)for(int column=0;column<2;++column)g.fillEllipse(10.f+column*5,8.f+row*5,2.f,2.f);
        const auto headerMeter=juce::Rectangle<float>(float(getWidth()-217),12,65,6);
        g.setColour(juce::Colour(0xff0d1115));g.fillRoundedRectangle(headerMeter,2);
        const float headerLevel=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(peak,-60.f)+60)/60);
        g.setColour(clip?juce::Colour(0xffe67b64):juce::Colour(0xff69c5a2));
        g.fillRoundedRectangle(headerMeter.reduced(1).withWidth((headerMeter.getWidth()-2)*headerLevel),1.5f);
        if(p.presetEffectCollapsed(index))return;const int x=getWidth()-100;
        g.setColour(juce::Colour(0xff1b1d20));g.fillRoundedRectangle(float(x+2),32,96.f,float(getHeight()-34),3);
        g.setColour(juce::Colour(0xff3c4147));g.drawVerticalLine(x,37,float(getHeight()-7));
        g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::heading(9));if(!detail.isVisible())g.drawText("OUTPUT",x+6,35,88,20,juce::Justification::centred);
        const auto meter=juce::Rectangle<int>(x+14,144,72,7);HardwareTheme::display(g,meter.toFloat());
        const float db=juce::Decibels::gainToDecibels(peak,-60.0f);const float fill=juce::jlimit(0.0f,1.0f,(db+60)/60);
        for(int segment=0;segment<18;++segment){const bool lit=fill>float(segment)/18;g.setColour(juce::Colour(clip&&segment>15?0xffe67b64:segment>15?0xffc6a044:0xff76ceff).withAlpha(lit?.9f:.10f));g.fillRect(float(meter.getX()+segment*4),float(meter.getY()),3.f,7.f);}
        if(heldPeak>.00001f){const float held=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(heldPeak,-60.f)+60)/60);g.setColour(instrument::colour(instrument::text));g.drawVerticalLine(meter.getX()+juce::jmin(71,int(held*72)),float(meter.getY()-1),float(meter.getBottom()+1));}

        g.setColour(juce::Colour(clip?0xffe67b64:0xff9aa0a8));g.setFont(instrument::digital(9));g.drawText(clip?"CLIP":(peak>.00001f?juce::String(db,1):juce::String("-inf"))+" dBFS",x+4,156,92,16,juce::Justification::centred);
    }
};
class DistortionGraph final:public juce::Component {
    SpaceInfinityProcessor& p;int point=-1,curve=0;juce::RangedAudioParameter* editing=nullptr;
public:
    explicit DistortionGraph(SpaceInfinityProcessor& processor):p(processor){setName("Distortion transfer curve");}
    void paint(juce::Graphics& g)override{auto r=getLocalBounds().toFloat().reduced(5);HardwareTheme::display(g,r);g.setColour(juce::Colour(0xff3c4147));g.drawLine(r.getX(),r.getCentreY(),r.getRight(),r.getCentreY());studio::Distortion::Settings s;for(int i=0;i<9;++i){s.a[size_t(i)]=p.state.getRawParameterValue("distShape0_"+juce::String(i))->load();s.b[size_t(i)]=p.state.getRawParameterValue("distShape1_"+juce::String(i))->load();}const float amount=p.state.getRawParameterValue("distDrive")->load(),push=p.state.getRawParameterValue("distHot")->load()>.5f?std::exp2(amount*4):1;juce::Path path;for(int i=0;i<=256;++i){const float x=float(i)/128-1,y=studio::Distortion::shape(x*push,int(p.state.getRawParameterValue("distType")->load()),amount,s);const float px=r.getX()+i*r.getWidth()/256,py=r.getCentreY()-juce::jlimit(-1.0f,1.0f,y)*r.getHeight()*.43f;if(i==0)path.startNewSubPath(px,py);else path.lineTo(px,py);}g.setGradientFill(juce::ColourGradient(juce::Colour(0xff76ceff),r.getX(),0,juce::Colour(0xffceeeff),r.getRight(),0,false));g.strokePath(path,juce::PathStrokeType(2));const float level=p.distortionInputPeak();const bool active=p.state.getRawParameterValue("distEnabled")->load()>.5f;const auto statusBounds=r.toNearestInt().removeFromBottom(18);g.setColour(instrument::colour(instrument::well).withAlpha(.96f));g.fillRect(statusBounds);g.setFont(instrument::body(10));g.setColour(juce::Colour(active&&level>.7f?0xffc6a044:0xff8cbdd8));g.drawText(!active?"OFF":level>.00001f?"DRIVE LEVEL "+juce::String(juce::Decibels::gainToDecibels(level),1)+" dB  /  "+(level>.7f?"SATURATING":"LOW INPUT"):"PLAY A NOTE TO CHECK DRIVE",statusBounds,juce::Justification::centred);}
    void mouseDown(const juce::MouseEvent& e)override{const int type=int(p.state.getRawParameterValue("distType")->load());if(type==11||type==12){curve=e.mods.isShiftDown()?1:0;point=type==11?4+juce::jlimit(0,4,juce::roundToInt(std::abs(2*float(e.x)/getWidth()-1)*4)):juce::jlimit(0,8,juce::roundToInt(float(e.x)/getWidth()*8));editing=p.state.getParameter("distShape"+juce::String(curve)+"_"+juce::String(point));editing->beginChangeGesture();mouseDrag(e);}else{editing=p.state.getParameter("distDrive");editing->beginChangeGesture();initial=editing->getValue();}}
    void mouseDrag(const juce::MouseEvent& e)override{if(!editing)return;const float value=point>=0?juce::jlimit(-1.0f,1.0f,1-2*float(e.y)/getHeight()):juce::jlimit(0.0f,1.0f,initial-float(e.getDistanceFromDragStartY())/150);editing->setValueNotifyingHost(editing->convertTo0to1(value));repaint();}
    void mouseUp(const juce::MouseEvent&)override{if(editing)editing->endChangeGesture();editing=nullptr;point=-1;}
    ~DistortionGraph()override{if(editing)editing->endChangeGesture();}
private:float initial=0;
};
class DistortionModule final:public Module,private juce::Timer {
    DistortionGraph graph;juce::Label linkedFrequency;std::array<juce::TextButton,3> characters;
    void character(int index){const auto set=[&](const char* id,float value){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();};set("distEnabled",1);set("distHot",1);set("distHQ",1);set("distType",index==0?0:index==1?15:18);set("distInput",index==0?6:18);set("distDrive",index==0?.3f:index==1?.62f:.58f);set("distMix",index==0?.65f:index==1?.9f:.85f);set("distTone",index==0?8500:index==1?11000:6500);set("distFollowCutoff",index==1?1:0);set("distFilterPosition",index==1?2:index==0?0:1);set("distFilterMorph",index==1?0:1);set("distFrequency",index==2?80:70);set("distQ",.7071f);set("fxOutput8",index==0?-6:-12);}
    void sync(){if(bool(getProperties()["quickView"]))return;const bool linked=processor.state.getRawParameterValue("distFollowCutoff")->load()>.5f;knobs[4]->setVisible(!linked);linkedFrequency.setVisible(linked);choices[1]->setEnabled(!linked);if(linked)choices[1]->box.setText("Following MAIN (LP)",juce::dontSendNotification);else choices[1]->box.setSelectedItemIndex(int(processor.state.getRawParameterValue("distFilterPosition")->load()),juce::dontSendNotification);knobs[6]->setEnabled(!linked);if(linked)linkedFrequency.setText("MAIN CUTOFF x 4\n"+juce::String(juce::jlimit(20.0f,20000.0f,processor.filterDisplayCutoff()*4),0)+" Hz",juce::dontSendNotification);graph.repaint();}
    void timerCallback()override{if(isShowing())sync();}
public:
    explicit DistortionModule(SpaceInfinityProcessor& p):Module(p,"DISTORTION","distEnabled"),graph(p){choice("distType","Distortion character. X-Shapers support custom curves; Drive morphs between A and B.");choice("distFilterPosition","Off, pre-distortion or post-distortion filter.");for(const auto& c:std::array<std::pair<const char*,const char*>,7>{{{"distInput","INPUT"},{"distDrive","DRIVE"},{"distTone","TONE"},{"distMix","MIX"},{"distFrequency","FILTER FREQ"},{"distQ","RESONANCE"},{"distFilterMorph","LP / BP / HP"}}})knob(c.first,c.second);toggle("distHQ","HQ").button.setTooltip("Smooths analogue waveshaping. Digital crushers retain their stepped texture.");toggle("distHot","HOT RANGE").button.setTooltip("Expands Drive to 60 dB for aggressive saturation on quiet filtered sounds. Trim the finished level with OUTPUT GAIN.");toggle("distFollowCutoff","FOLLOW CUTOFF").button.setTooltip("A smooth post-distortion low-pass follows MAIN cutoff at four times its frequency. Keeps acid sweeps clear even with strong drive.");switches[2]->button.onClick=[this]{sync();};linkedFrequency.setFont(instrument::body(11));linkedFrequency.setJustificationType(juce::Justification::centred);linkedFrequency.setColour(juce::Label::textColourId,juce::Colour(0xff76ceff));addAndMakeVisible(linkedFrequency);for(int i=0;i<3;++i){characters[size_t(i)].setButtonText(juce::StringArray{"WARM","ACID","FUZZ"}[i]);characters[size_t(i)].setTooltip("Starting character with drive, tone, wet mix and output trim. Adjust OUTPUT GAIN for your sound.");characters[size_t(i)].onClick=[this,i]{character(i);};addAndMakeVisible(characters[size_t(i)]);}knobs[0]->slider.setTooltip("Gain BEFORE distortion. Turn this up until the transfer display reports SATURATING; trim the finished volume with OUTPUT GAIN.");knobs[2]->slider.setTooltip("Post-distortion high-frequency roll-off. Lower this to remove fizz without losing drive.");addAndMakeVisible(graph);graph.setName("Distortion transfer curve - drag Drive; in X-Shaper drag points, Shift edits B");sync();startTimerHz(25);}
    void resized()override{const int w=juce::jlimit(90,140,(getWidth()-380)/2);choices[0]->setBounds(10,35,w,25);choices[1]->setBounds(15+w,35,w,25);switches[1]->setBounds(getWidth()-172,35,100,25);switches[0]->setBounds(getWidth()-70,35,65,25);switches[2]->setBounds(getWidth()-365,35,185,25);graph.setBounds(10,66,juce::jmax(145,getWidth()/3-12),105);row({graph.getRight()+8,68,getWidth()-graph.getRight()-16,95},0,4);row({10,177,getWidth()-135,70},4,3);linkedFrequency.setBounds(knobs[4]->getBounds());for(int i=0;i<3;++i)characters[size_t(i)].setBounds(getWidth()-115,177+i*24,105,22);}
};
class ChorusModule final:public Module,private juce::Timer {
    std::array<juce::TextButton,4> modes;
    void timerCallback()override{if(isShowing())sync();}
    void sync(){if(bool(getProperties()["quickView"]))return;const bool modern=processor.state.getRawParameterValue("chorusEngine")->load()>.5f;for(int i=0;i<4;++i)modes[size_t(i)].setToggleState(modern&&int(processor.state.getRawParameterValue("dimensionMode")->load())==i,juce::dontSendNotification);for(int i=0;i<int(knobs.size());++i)knobs[size_t(i)]->setVisible(i==2||(modern?i<2:i>=3));}
public:
    explicit ChorusModule(SpaceInfinityProcessor& p):Module(p,"CHORUS","chorusEnabled"),graph(p,4){
        addAndMakeVisible(graph);
        choice("chorusEngine","Classic recalls the original chorus settings. Dimension offers four simple stereo voicings.").box.onChange=[this]{sync();resized();};
        knob("dimensionWidth","WIDTH");knob("dimensionTone","TONE");knob("chorus","DRY / WET");knob("chorusRate","RATE");knob("chorusDepth","DEPTH");knob("chorusDelay","DELAY");knob("chorusFeedback","FEEDBACK");
        for(int i:{0,1}){knobs[size_t(i)]->slider.textFromValueFunction=[](double value){return juce::String(value*100,0)+"%";};knobs[size_t(i)]->slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};knobs[size_t(i)]->slider.updateText();}
        const char* names[]{"I  GENTLE","II  WIDE","III  LUSH","IV  ENSEMBLE"};for(int i=0;i<4;++i){modes[size_t(i)].setButtonText(names[i]);modes[size_t(i)].setTooltip("Choose this Dimension voicing, then adjust Width, Tone and Dry/Wet. Output Gain sets the full stage level.");modes[size_t(i)].onClick=[this,i]{for(auto entry:{std::pair<const char*,float>{"chorusEngine",1},{"dimensionMode",float(i)}}){auto* value=processor.state.getParameter(entry.first);value->beginChangeGesture();value->setValueNotifyingHost(value->convertTo0to1(entry.second));value->endChangeGesture();}sync();resized();};addAndMakeVisible(modes[size_t(i)]);}
        sync();startTimerHz(15);
    }
    ~ChorusModule()override{stopTimer();}
    void resized()override{choices[0]->setBounds(getWidth()-180,3,172,23);graph.setBounds(12,40,juce::jmin(285,getWidth()/3),165);const int x=graph.getRight()+8,w=getWidth()-x-10;const bool modern=processor.state.getRawParameterValue("chorusEngine")->load()>.5f;
        if(modern)row({x,60,w,85},0,3);else{const int order[]{3,4,5,6,2};for(int i=0;i<5;++i)knobs[size_t(order[i])]->setBounds(x+i*w/5,60,w/5,85);}
        for(int i=0;i<4;++i)modes[size_t(i)].setBounds(x+i*w/4,174,w/4-4,25);
    }
    studiofx::StereoDisplay graph;
};
class ReverbModule final : public Module {
public:
    explicit ReverbModule(SpaceInfinityProcessor& p):Module(p,"REVERB","reverbEnabled"),graph(p){
        choice("reverbSpace","Room, hall or plate");knob("reverbSize","SIZE / DECAY");knob("reverbDamping","DARKEN");knob("reverbWidth","WIDTH");knob("reverb","DRY / WET");addAndMakeVisible(graph);
    }
    void resized()override{choices[0]->setBounds(getWidth()-180,4,170,22);graph.setBounds(12,40,juce::jmin(285,getWidth()/3),170);row({graph.getRight()+10,62,getWidth()-graph.getRight()-20,85},0,4);}
    studiofx::ReverbDisplay graph;
};
class PhaserModule final : public Module {
public:
    explicit PhaserModule(SpaceInfinityProcessor& p):Module(p,effectRows[3],effectEnableIds[3]),graph(p,6){
        for(const auto& control:effectControls)if(control.row==3)knob(control.id,control.label);
        addAndMakeVisible(graph);
    }
    void resized()override{
        graph.setBounds(12,40,juce::jmin(285,getWidth()/3),170);
        row({graph.getRight()+14,58,getWidth()-graph.getRight()-24,86},0,int(knobs.size()));
    }
private:
    studiofx::StereoDisplay graph;
};
}
struct StudioRack::Impl {
    explicit Impl(SpaceInfinityProcessor& p,std::function<void()> openGate):processor(p){
        add(std::make_unique<CompressorModule>(p),215);add(std::make_unique<DelayModule>(p),238);add(std::make_unique<ConvolverModule>(p),226);add(std::make_unique<RhythmModule>(p,std::move(openGate)),145);
        add(std::make_unique<ChorusModule>(p),226);add(std::make_unique<FlangerModule>(p),226);add(std::make_unique<PhaserModule>(p),226);add(std::make_unique<ReverbModule>(p),226);add(std::make_unique<DistortionModule>(p),252);
    }
    void add(std::unique_ptr<Module> m,int height){auto& processor=m->processor;auto slot=std::make_unique<EffectSlot>(processor,int(modules.size()),std::move(m),height);slot->configureHeader();content.addAndMakeVisible(*slot);modules.push_back(std::move(slot));}
    SpaceInfinityProcessor& processor;
    juce::Component content;std::vector<std::unique_ptr<EffectSlot>> modules;
    // Destroy the view before its non-owned native module prefix.
    std::unique_ptr<juce::Component> suite;
    int lastMask=-1,lastCollapsed=-1;std::array<int,9> lastOrder{};
};
StudioRack::StudioRack(SpaceInfinityProcessor& p):impl(std::make_unique<Impl>(p,[this]{if(onOpenGate)onOpenGate();})){
    impl->content.getProperties().set("infinityNativeEffects",true);
    impl->suite=p.suiteFx().createView(&impl->content,[this]{impl->processor.setPresetEffectPresent(0,true);auto* mode=impl->processor.state.getParameter("compMode");mode->beginChangeGesture();mode->setValueNotifyingHost(mode->convertTo0to1(2));mode->endChangeGesture();impl->processor.collapsePresetEffect(0,false);resized();},[this]{const int mask=impl->processor.presetFxPresence();for(int i=0;i<9;++i)if((mask&(1<<i))&&!impl->processor.presetEffectCollapsed(i))return false;return true;},[this](bool folded){const int mask=impl->processor.presetFxPresence();for(int i=0;i<9;++i)if(mask&(1<<i))impl->processor.collapsePresetEffect(i,folded);resized();});
    addAndMakeVisible(*impl->suite);
    for(auto& slot:impl->modules){slot->onLayoutChanged=[this]{resized();};slot->onDrop=[this](int from,int to){if(from<0||from>8||to<0||to>8||from==to)return;const auto order=impl->processor.presetFxOrder();const int target=int(std::find(order.begin(),order.end(),to)-order.begin());const int origin=int(std::find(order.begin(),order.end(),from)-order.begin());const int direction=target<origin?-1:1;for(int i=0;i<9;++i){const auto next=impl->processor.presetFxOrder();const int position=int(std::find(next.begin(),next.end(),from)-next.begin());if(direction>0?position>=target:position<=target)break;impl->processor.movePresetEffect(from,direction);}resized();};}
    setName("Main FX rack");startTimerHz(20);
}
StudioRack::~StudioRack(){stopTimer();}
void StudioRack::resized(){
    impl->suite->setBounds(getLocalBounds());
    const int mask=impl->processor.presetFxPresence();const auto order=impl->processor.presetFxOrder();int y=0,focusOrder=1;
    for(int stage:order){auto& slot=*impl->modules[size_t(stage)];const bool present=(mask&(1<<stage))!=0;slot.setVisible(present);slot.setBounds(0,y,1096,slot.height());slot.resized();if(!present)continue;slot.setExplicitFocusOrder(focusOrder++);y+=slot.height()+4;}
    impl->content.setSize(1096,y);impl->lastMask=mask;impl->lastOrder=order;impl->lastCollapsed=0;for(int i=0;i<9;++i)if(impl->processor.presetEffectCollapsed(i))impl->lastCollapsed|=1<<i;
}
void StudioRack::timerCallback(){if(!isShowing())return;int collapsed=0;for(int i=0;i<9;++i)if(impl->processor.presetEffectCollapsed(i))collapsed|=1<<i;if(impl->lastMask!=impl->processor.presetFxPresence()||impl->lastOrder!=impl->processor.presetFxOrder()||impl->lastCollapsed!=collapsed)resized();for(auto& m:impl->modules)m->tick(m->isShowing());}
juce::Component* StudioRack::module(int index)const{return index>=0&&index<int(impl->modules.size())?impl->modules[size_t(index)].get():nullptr;}

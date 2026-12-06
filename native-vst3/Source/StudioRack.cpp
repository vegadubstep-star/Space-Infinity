#include "StudioRack.h"
#include "StudioParameters.h"
#include "EffectControls.h"
#include "WorkflowControls.h"
#include "TimingReadout.h"
#include "FrequencySplitter.h"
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
    explicit CompressorModule(SpaceInfinityProcessor& p):Module(p,"COMPRESSOR","compEnabled"),graph(p){
        choice("compMode","Compressor mode");toggle("compLimit","PEAK CEILING");
        const char* ids[]{"compThreshold","compRatio","compAttack","compRelease","compGain","compMix","compXLow","compBelow","compXHigh","compLowGain","compMidGain","compHighGain","compOutput","compAmount"};
        const char* names[]{"THRESH","RATIO","ATTACK","RELEASE","GAIN","MIX","X-LOW","BELOW","X-HIGH","LOW","MID","HIGH","LEVEL","LEGACY DEPTH"};
        for(int i=0;i<14;++i)knob(ids[i],names[i]);addAndMakeVisible(graph);
    }
    void resized()override{choices[0]->setBounds(getWidth()-290,4,135,22);const int mode=int(processor.state.getRawParameterValue("compMode")->load());switches[0]->setVisible(mode!=0);switches[0]->setBounds(getWidth()-150,4,145,22);for(auto& k:knobs)k->setVisible(false);const auto place=[&](std::initializer_list<int> indices,int y,int width){int i=0;const int cell=width/int(indices.size());for(int index:indices){knobs[size_t(index)]->setVisible(true);knobs[size_t(index)]->setBounds(8+i++*cell,y,cell,77);}};if(mode==0)place({0,1,2,3,13},45,getWidth()-16);else{place({0,1,2,3,4,5},38,getWidth()-250);if(mode==2)place({6,7,8,9,10,11},126,getWidth()-16);}graph.setVisible(mode!=0);graph.setEnabled(mode==2);graph.setBounds(getWidth()-235,40,222,73);}
    CompGraph graph;
};
class DelayGraph final : public juce::Component {
public:
    explicit DelayGraph(SpaceInfinityProcessor& p):processor(p){}
    void paint(juce::Graphics& g)override{
        const auto r=getLocalBounds().toFloat().reduced(3);HardwareTheme::display(g,r);
        const float centre=value("echoFrequency"),span=std::exp2(.15f+value("echoBandwidth")*6);juce::Path curve;
        for(int i=0;i<=int(r.getWidth());++i){const float hz=20*std::pow(1000.0f,float(i)/r.getWidth());const float hp=hz/std::sqrt(hz*hz+(centre/span)*(centre/span));const float lp=centre*span/std::sqrt(hz*hz+centre*span*centre*span);
            const float yy=r.getBottom()-juce::jlimit(0.0f,1.0f,hp*lp)*(r.getHeight()-12);if(i==0)curve.startNewSubPath(r.getX(),yy);else curve.lineTo(r.getX()+i,yy);}
        auto fill=curve;fill.lineTo(r.getBottomRight());fill.lineTo(r.getBottomLeft());fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x7776ceff),0,r.getY(),juce::Colour(0x1076ceff),0,r.getBottom(),false));g.fillPath(fill);
        g.setColour(juce::Colour(0xffceeeff));g.strokePath(curve,juce::PathStrokeType(1.5f));
        if(spectrum){const auto scope=processor.outputScope(true);std::array<float,1024> bins{};for(int i=0;i<512;++i)bins[size_t(i)]=scope[size_t(i)]*(.5f-.5f*std::cos(juce::MathConstants<float>::twoPi*i/511));fft.performFrequencyOnlyForwardTransform(bins.data());
            juce::Path trace;for(int x=0;x<int(r.getWidth());++x){const float hz=20*std::pow(1000.0f,x/r.getWidth());const int bin=juce::jlimit(1,255,int(hz*512/(processor.getSampleRate()>0?processor.getSampleRate():48000.0)));
                const float db=juce::Decibels::gainToDecibels(bins[size_t(bin)]/128,-90.0f);const float y=r.getBottom()-juce::jlimit(0.0f,1.0f,(db+90)/90)*r.getHeight();if(x==0)trace.startNewSubPath(r.getX(),y);else trace.lineTo(r.getX()+x,y);}
            g.setColour(juce::Colour(0x99eecba0));g.strokePath(trace,juce::PathStrokeType(.8f));}
        g.setFont(instrument::body(9));g.setColour(juce::Colour(0xffc6d6e8));g.drawText(spectrum?"FILTER / OUTPUT SPECTRUM":"DRAG: FILTER FREQ / WIDTH",getLocalBounds().reduced(7).withHeight(12),juce::Justification::centredLeft);
    }
    void mouseDown(const juce::MouseEvent& e)override{for(const char* id:{"echoFrequency","echoBandwidth"})processor.state.getParameter(id)->beginChangeGesture();dragging=true;mouseDrag(e);}
    void mouseDrag(const juce::MouseEvent& e)override{if(!dragging)return;set("echoFrequency",20*std::pow(800.0f,juce::jlimit(0.0f,1.0f,float(e.x)/getWidth())));set("echoBandwidth",1-juce::jlimit(0.0f,1.0f,float(e.y)/getHeight()));repaint();}
    void mouseUp(const juce::MouseEvent&)override{finish();}
    void mouseDoubleClick(const juce::MouseEvent&)override{spectrum=!spectrum;repaint();}
    ~DelayGraph()override{finish();}
private:
    SpaceInfinityProcessor& processor;juce::dsp::FFT fft{9};bool spectrum=false,dragging=false;
    float value(const char* id){return processor.state.getRawParameterValue(id)->load();}
    void set(const char* id,float v){auto* p=processor.state.getParameter(id);p->setValueNotifyingHost(p->convertTo0to1(v));}
    void finish(){if(dragging)for(const char* id:{"echoFrequency","echoBandwidth"})processor.state.getParameter(id)->endChangeGesture();dragging=false;}
};
class DelayModule final : public Module {
public:
    explicit DelayModule(SpaceInfinityProcessor& p):Module(p,"STEREO DELAY","delayEnabled"),graph(p){
        choice("echoMode","Delay routing");choice("echoSyncL","Left BPM / milliseconds");choice("echoSyncR","Right BPM / milliseconds");toggle("echoLink","LINK");toggle("echoHQ","HQ");
        const char* ids[]{"echoTimeL","echoTimeR","echoOffsetL","echoOffsetR","delayFeedback","echoFrequency","echoBandwidth","echoMix","echoOutput","delayTime","delayTone","delay"};
        const char* names[]{"TIME L","TIME R","OFFSET L","OFFSET R","FEEDBACK","FREQ","Q / WIDTH","MIX","LEVEL","LEGACY TIME","LEGACY TONE","LEGACY MIX"};
        for(int i=0;i<12;++i)knob(ids[i],names[i]);addAndMakeVisible(graph);
    }
    void resized()override{choices[0]->setBounds(200,4,145,22);const bool legacy=processor.state.getRawParameterValue("echoMode")->load()<.5f,linked=processor.state.getRawParameterValue("echoLink")->load()>.5f;for(int i=0;i<12;++i)knobs[size_t(i)]->setVisible(legacy?(i==4||i>=9):i<9);for(auto& t:switches)t->setVisible(!legacy);choices[1]->setVisible(!legacy);choices[2]->setVisible(!legacy);graph.setVisible(!legacy);if(legacy){const int order[]{9,4,10,11},width=(getWidth()-16)/4;for(int i=0;i<4;++i)knobs[size_t(order[i])]->setBounds(8+i*width,45,width,78);return;}switches[0]->setBounds(getWidth()-155,4,75,22);switches[1]->setBounds(getWidth()-80,4,70,22);row({8,39,getWidth()-275,78},0,4);graph.setBounds(getWidth()-257,40,245,94);knobs[0]->setEnabled(processor.state.getRawParameterValue("echoSyncL")->load()<.5f);knobs[1]->setEnabled(!linked&&processor.state.getRawParameterValue("echoSyncR")->load()<.5f);knobs[3]->setEnabled(!linked);choices[2]->setEnabled(!linked);choices[1]->setBounds(12,121,110,22);choices[2]->setBounds(128,121,110,22);row({8,151,getWidth()-16,76},4,5);}
    DelayGraph graph;
};
class ConvolverModule final : public Module,public juce::FileDragAndDropTarget {
public:
    explicit ConvolverModule(SpaceInfinityProcessor& p):Module(p,"CONVOLVER","convolverEnabled"){
        choice("irPreset","Impulse library");choice("irSync","Pre-delay BPM / milliseconds");toggle("irMinimumPhase","MIN PHASE");toggle("irReverse","REVERSE");
        const char* ids[]{"irSize","irTone","irPredelay","irAttack","irDecay","irDamp","irGain","convolverMix","irOutput"};
        const char* names[]{"SIZE","TONE","PRE-DELAY","ATTACK","DECAY","DAMP","IR DRIVE","DRY / WET","WET LEVEL"};for(int i=0;i<9;++i)knob(ids[i],names[i]);
        for(auto* b:{&previous,&next,&load,&advanced})addAndMakeVisible(*b);
        advanced.setClickingTogglesState(true);advanced.onClick=[this]{resized();repaint();};previous.onClick=[this]{step(-1);};next.onClick=[this]{step(1);};load.onClick=[this]{open();};
        setName("CONVOLVER — drop a WAV impulse here; imported IR is embedded in presets");
    }
    bool isInterestedInFileDrag(const juce::StringArray& files)override{return files.size()==1&&files[0].endsWithIgnoreCase(".wav");}
    void filesDropped(const juce::StringArray& files,int,int)override{if(files.size())import(juce::File(files[0]));}
    void paint(juce::Graphics& g)override{Module::paint(g);const auto r=impulseArea().toFloat();HardwareTheme::display(g,r);
        const auto data=processor.impulseView();const bool loaded=processor.impulseName()!="DROP OR LOAD AN IMPULSE";juce::Path trace;trace.startNewSubPath(r.getX(),r.getBottom());
        for(int i=0;i<512;++i)trace.lineTo(r.getX()+r.getWidth()*i/511,r.getBottom()-juce::jlimit(0.0f,1.0f,(juce::Decibels::gainToDecibels(data[size_t(i)],-72.0f)+72)/72)*(r.getHeight()-18));
        if(loaded){auto fill=trace;fill.lineTo(r.getBottomRight());fill.closeSubPath();g.setGradientFill(juce::ColourGradient(juce::Colour(0x5576ceff),0,r.getY(),juce::Colour(0x1076ceff),0,r.getBottom(),false));g.fillPath(fill);g.setColour(HardwareTheme::activeLight());g.strokePath(trace,juce::PathStrokeType(1.1f));}else{g.setColour(instrument::colour(instrument::grid));g.drawHorizontalLine(int(r.getBottom()-3),r.getX()+3,r.getRight()-3);}
        g.setColour(instrument::colour(instrument::text));g.setFont(instrument::body(10));g.drawText(processor.impulseBuilding()?"PREPARING IMPULSE...":processor.impulseName(),impulseArea().reduced(5).withHeight(13),juce::Justification::centredLeft);
        g.drawText("IR saved inside your preset",12,150,getWidth()/3,17,juce::Justification::centredLeft);if(!advanced.getToggleState()){g.setColour(instrument::colour(instrument::secondary));g.drawText("Choose a space, set its size and decay, then blend with DRY / WET.",getWidth()/3+20,145,getWidth()*2/3-30,40,juce::Justification::centred);}
    }
    void resized()override{choices[0]->setBounds(150,4,175,22);previous.setBounds(330,4,24,22);next.setBounds(357,4,24,22);load.setBounds(386,4,77,22);
        const bool full=advanced.getToggleState();for(auto& k:knobs)k->setVisible(full);for(auto& t:switches)t->setVisible(full);choices[1]->setVisible(full);
        advanced.setBounds(12,202,juce::jmin(150,getWidth()/3-10),22);
        if(full){switches[0]->setBounds(getWidth()-230,4,115,22);switches[1]->setBounds(getWidth()-115,4,110,22);row({getWidth()/3+20,42,getWidth()*2/3-30,82},0,6);row({getWidth()/3+20,137,getWidth()*2/3-30,79},6,3);choices[1]->setBounds(12,176,getWidth()/3-10,24);}
        else{const int ids[]{0,1,2,4,7};const int x=getWidth()/3+20,width=getWidth()*2/3-30;for(int i=0;i<5;++i){auto& k=knobs[size_t(ids[i])];k->setVisible(true);k->setBounds(x+i*width/5,50,width/5,84);}}
    }
private:
    juce::TextButton previous{"<"},next{">"},load{"LOAD IR"},advanced{"ADVANCED"};std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> impulseArea()const{return {12,42,getWidth()/3-5,99};}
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
    explicit FlangerModule(SpaceInfinityProcessor& p):Module(p,"STEREO FLANGER","flangerEnabled"){
        choice("flangerMode","Legacy / smooth stereo flanger");
        const char* ids[]{"flangerRate","flangerDepth","flangerDelay","flangerFeedback","flangerStereo","flanger"};
        const char* names[]{"RATE","DEPTH","DELAY","FEEDBACK","STEREO","MIX"};for(int i=0;i<6;++i)knob(ids[i],names[i]);
    }
    void resized()override{choices[0]->setBounds(getWidth()-180,4,170,22);row({8,37,getWidth()-16,78},0,6);knobs[4]->setEnabled(processor.state.getRawParameterValue("flangerMode")->load()>.5f);}
};
class WetEQPanel final:public juce::Component {
    std::vector<std::unique_ptr<Knob>> controls;
public:
    WetEQPanel(SpaceInfinityProcessor& p,const juce::String& prefix){setName(prefix+" three-band wet EQ");for(int b=0;b<3;++b)for(int f=0;f<3;++f){const auto id=prefix+(b==0?"Low":b==1?"Mid":"High")+(f==0?"Freq":f==1?"Gain":"Q");auto k=std::make_unique<Knob>(p,id,f==0?"FREQUENCY":f==1?"GAIN":"Q");addAndMakeVisible(*k);controls.push_back(std::move(k));}}
    void resized()override{const int bandWidth=getWidth()/3;for(int i=0;i<9;++i)controls[size_t(i)]->setBounds((i/3)*bandWidth+(i%3)*bandWidth/3,28,bandWidth/3,76);}
    void paint(juce::Graphics& g)override{g.setColour(juce::Colour(0xff232629));g.fillRect(getLocalBounds());g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::heading(10));const int w=getWidth()/3;for(int b=0;b<3;++b){g.drawText(b==0?"WET EQ / LOW SHELF":b==1?"WET EQ / MID BELL":"WET EQ / HIGH SHELF",b*w+8,3,w-16,20,juce::Justification::centred);if(b)g.drawVerticalLine(b*w,7,float(getHeight()-6));}}
};
class EffectSlot final:public juce::Component {
    SpaceInfinityProcessor& p;int index,bodyHeight;juce::TextButton detail{"DETAIL"};juce::ToggleButton compare{"MATCH"};std::unique_ptr<WetEQPanel> eq;Knob output;float peak=0,heldPeak=0;int clip=0,peakHold=0;
public:
    std::unique_ptr<Module> module;
    EffectSlot(SpaceInfinityProcessor& processor,int stage,std::unique_ptr<Module> body,int height):p(processor),index(stage),bodyHeight(height),output(p,"fxOutput"+juce::String(stage),"OUTPUT GAIN"),module(std::move(body)){
        detail.setClickingTogglesState(true);if(stage==0)detail.setButtonText("ADVANCED");detail.setName("FX detail view");detail.setTooltip("Show all controls and the wet EQ for this effect.");detail.onClick=[this]{resized();for(auto* parent=getParentComponent();parent;parent=parent->getParentComponent())if(auto* rack=dynamic_cast<StudioRack*>(parent)){rack->resized();break;}repaint();};compare.setName("FX comparison level match");compare.setToggleState(p.comparingEffectLevel(index),juce::dontSendNotification);compare.setTooltip("Temporary loudness comparison. Learns half a second of active input, then holds its trim. Not stored in presets; switch off before final level setting.");compare.onClick=[this]{p.compareEffectLevel(index,compare.getToggleState());};addAndMakeVisible(detail);addAndMakeVisible(compare);module->getProperties().set("materialVariant",stage%3);addAndMakeVisible(*module);addAndMakeVisible(output);if(stage==1||stage==7){eq=std::make_unique<WetEQPanel>(p,stage==1?"delayWet":"reverbWet");addAndMakeVisible(*eq);}setName(module->getName());}
    int height()const{return detail.getToggleState()?juce::jmax(176,bodyHeight+(eq?110:0)):index==2?226:176;}
    void resized()override{
        const int bodyWidth=getWidth()-100;
        for(auto* child:module->getChildren())child->setVisible(true);
        module->setBounds(0,0,bodyWidth,detail.getToggleState()&&eq?bodyHeight:getHeight());module->resized();
        if(eq){eq->setVisible(detail.getToggleState());eq->setBounds(5,bodyHeight,bodyWidth-10,110);}
        detail.setVisible(index!=2&&index!=3);detail.setBounds(bodyWidth+10,3,80,23);compare.setBounds(bodyWidth+9,148,85,23);
        applyView();
        output.setBounds(bodyWidth+5,30,90,78);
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
        const int width=(getWidth()-100-16-(showReduction?240:0))/juce::jmax(1,int(selected.size()));
        for(size_t i=0;i<selected.size();++i){const auto at=size_t(selected[i]);if(at>=module->knobs.size())continue;auto& knob=*module->knobs[at];knob.setVisible(true);knob.setBounds(8+int(i)*width,58,width,86);}
        if(!module->choices.empty()){module->choices[0]->setVisible(true);module->choices[0]->setBounds(module->getWidth()-185,4,175,22);}
        if(index==1&&p.state.getRawParameterValue("echoMode")->load()>.5f){module->choices[1]->setVisible(true);module->choices[1]->setBounds(14,148,130,23);}
        if(showReduction)if(auto* compressor=dynamic_cast<CompressorModule*>(module.get())){compressor->graph.setVisible(true);compressor->graph.setBounds(module->getWidth()-235,58,222,82);}
        int preset=0;for(auto* child:module->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child)){
            const auto text=button->getButtonText();if(index==8&&(text=="WARM"||text=="ACID"||text=="FUZZ")){button->setVisible(true);button->setBounds(12+preset++*87,148,80,23);}
            if(index==4&&p.state.getRawParameterValue("chorusEngine")->load()>.5f&&text.startsWith("I")){button->setVisible(true);const int width=(module->getWidth()-16)/4;button->setBounds(8+preset++*width,148,width-4,23);}
        }
    }
    void tick(bool visible=true){compare.setToggleState(p.comparingEffectLevel(index),juce::dontSendNotification);const float live=p.effectPeak(index);const bool clipped=p.effectClipping(index);peak=std::max(live,peak*.84f);if(live>=heldPeak){heldPeak=live;peakHold=16;}else if(peakHold>0)--peakHold;else heldPeak*=.94f;clip=clipped?40:std::max(0,clip-1);if(output.slider.getValue()<=-24&&live<.00001f){peak=0;heldPeak=0;peakHold=0;clip=0;}if(!visible)return;const float opacity=module->power.button.getToggleState()?1.f:.52f;for(auto* child:module->getChildren())if(child!=&module->power)child->setAlpha(opacity);module->resized();applyView();if(index==1)for(int i:{0,1})if(!module->knobs[size_t(i)]->isEnabled())module->knobs[size_t(i)]->slider.updateText();module->repaint();repaint();}
    void paint(juce::Graphics& g)override{
        HardwareTheme::module(g,getLocalBounds().toFloat());const int x=getWidth()-100;
        g.setColour(juce::Colour(0xff1b1d20));g.fillRoundedRectangle(float(x+2),2,96.f,float(getHeight()-4),3);
        g.setColour(juce::Colour(0xff3c4147));g.drawVerticalLine(x,7,float(getHeight()-7));
        g.setColour(juce::Colour(0xff9aa0a8));g.setFont(instrument::heading(9));if(!detail.isVisible())g.drawText("OUTPUT",x+6,5,88,20,juce::Justification::centred);
        const auto meter=juce::Rectangle<int>(x+14,114,72,7);HardwareTheme::display(g,meter.toFloat());
        const float db=juce::Decibels::gainToDecibels(peak,-60.0f);const float fill=juce::jlimit(0.0f,1.0f,(db+60)/60);
        for(int segment=0;segment<18;++segment){const bool lit=fill>float(segment)/18;g.setColour(juce::Colour(clip&&segment>15?0xffe67b64:segment>15?0xffc6a044:0xff76ceff).withAlpha(lit?.9f:.10f));g.fillRect(float(meter.getX()+segment*4),float(meter.getY()),3.f,7.f);}
        if(heldPeak>.00001f){const float held=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(heldPeak,-60.f)+60)/60);g.setColour(instrument::colour(instrument::text));g.drawVerticalLine(meter.getX()+juce::jmin(71,int(held*72)),float(meter.getY()-1),float(meter.getBottom()+1));}

        g.setColour(juce::Colour(clip?0xffe67b64:0xff9aa0a8));g.setFont(instrument::digital(9));g.drawText(clip?"CLIP":(peak>.00001f?juce::String(db,1):juce::String("-inf"))+" dBFS",x+4,126,92,16,juce::Justification::centred);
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
    explicit ChorusModule(SpaceInfinityProcessor& p):Module(p,"CHORUS","chorusEnabled"){
        choice("chorusEngine","Classic recalls the original chorus settings. Dimension offers four simple stereo voicings.").box.onChange=[this]{sync();resized();};
        knob("dimensionWidth","WIDTH");knob("dimensionTone","TONE");knob("chorus","DRY / WET");knob("chorusRate","RATE");knob("chorusDepth","DEPTH");knob("chorusDelay","DELAY");knob("chorusFeedback","FEEDBACK");
        for(int i:{0,1}){knobs[size_t(i)]->slider.textFromValueFunction=[](double value){return juce::String(value*100,0)+"%";};knobs[size_t(i)]->slider.valueFromTextFunction=[](const juce::String& text){return text.getDoubleValue()/100;};knobs[size_t(i)]->slider.updateText();}
        const char* names[]{"I  GENTLE","II  WIDE","III  LUSH","IV  ENSEMBLE"};for(int i=0;i<4;++i){modes[size_t(i)].setButtonText(names[i]);modes[size_t(i)].setTooltip("Choose this Dimension voicing, then adjust Width, Tone and Dry/Wet. Output Gain sets the full stage level.");modes[size_t(i)].onClick=[this,i]{for(auto entry:{std::pair<const char*,float>{"chorusEngine",1},{"dimensionMode",float(i)}}){auto* value=processor.state.getParameter(entry.first);value->beginChangeGesture();value->setValueNotifyingHost(value->convertTo0to1(entry.second));value->endChangeGesture();}sync();resized();};addAndMakeVisible(modes[size_t(i)]);}
        sync();startTimerHz(15);
    }
    ~ChorusModule()override{stopTimer();}
    void resized()override{choices[0]->setBounds(getWidth()-156,3,148,23);auto buttons=juce::Rectangle<int>(8,36,getWidth()-16,25);for(int i=0;i<4;++i)modes[size_t(i)].setBounds(buttons.removeFromLeft(buttons.getWidth()/(4-i)).reduced(2,0));const bool modern=processor.state.getRawParameterValue("chorusEngine")->load()>.5f;if(modern)row({8,67,getWidth()-16,78},0,3);else{const int order[]{3,4,5,6,2},width=(getWidth()-16)/5;for(int i=0;i<5;++i)knobs[size_t(order[i])]->setBounds(8+i*width,67,width,78);}}
};
class BasicModule final : public Module {
public:
    BasicModule(SpaceInfinityProcessor& p,int row):Module(p,effectRows[size_t(row)],effectEnableIds[size_t(row)]){
        for(const auto& c:effectControls)if(c.row==row)knob(c.id,c.label);
        if(row==5){choice("reverbSpace","Choose a room, hall or plate, then adjust size and blend.");const char* names[]{"SIZE / DECAY","DARKEN","WIDTH","DRY / WET"};const char* tips[]{"Larger spaces have longer reverb tails.","Turn up to soften the high frequencies in the reverb tail.","Stereo spread of the reverb return.","Blend the reverb with your dry sound. Fully left gives dry sound; OUTPUT GAIN controls the entire stage."};for(int i=0;i<4;++i){knobs[size_t(i)]->label.setText(names[i],juce::dontSendNotification);knobs[size_t(i)]->slider.setTooltip(tips[i]);}}
    }
    void resized()override{const int width=getWidth()-(choices.empty()?12:145);row({8,37,width,75},0,int(knobs.size()));if(!choices.empty())choices[0]->setBounds(getWidth()-135,61,125,24);}
};
}
struct StudioRack::Impl {
    explicit Impl(SpaceInfinityProcessor& p,std::function<void()> openGate):suite(p.suiteFx().createView()){
        add(std::make_unique<CompressorModule>(p),215);add(std::make_unique<DelayModule>(p),238);add(std::make_unique<ConvolverModule>(p),226);add(std::make_unique<RhythmModule>(p,std::move(openGate)),145);
        add(std::make_unique<ChorusModule>(p),151);add(std::make_unique<FlangerModule>(p),122);add(std::make_unique<BasicModule>(p,3),119);add(std::make_unique<BasicModule>(p,5),119);add(std::make_unique<DistortionModule>(p),252);
        viewport.setViewedComponent(&content,false);viewport.setScrollBarsShown(true,false);viewport.setScrollBarThickness(10);
    }
    void add(std::unique_ptr<Module> m,int height){auto& processor=m->processor;auto slot=std::make_unique<EffectSlot>(processor,int(modules.size()),std::move(m),height);content.addAndMakeVisible(*slot);heights.push_back(slot->height());modules.push_back(std::move(slot));}
    std::unique_ptr<juce::Component> suite;juce::TextButton suiteTab{"FX RACK"},presetTab{"PRESET FX"};juce::Label routing;bool showSuite=true;
    juce::Component content;juce::Viewport viewport;std::vector<std::unique_ptr<EffectSlot>> modules;std::vector<int> heights;
};
StudioRack::StudioRack(SpaceInfinityProcessor& p):impl(std::make_unique<Impl>(p,[this]{if(onOpenGate)onOpenGate();})){addAndMakeVisible(impl->viewport);addAndMakeVisible(*impl->suite);for(auto* b:{&impl->suiteTab,&impl->presetTab}){addAndMakeVisible(*b);b->setClickingTogglesState(false);}addAndMakeVisible(impl->routing);impl->suiteTab.setName("SpaceStack FX view");impl->presetTab.setName("Preset FX view");impl->suiteTab.onClick=[this]{impl->showSuite=true;resized();};impl->presetTab.onClick=[this]{impl->showSuite=false;resized();};impl->routing.setText("SIGNAL FLOW: PRESET FX  >  FX RACK  >  MASTER",juce::dontSendNotification);impl->routing.setFont(instrument::body(10));impl->routing.setJustificationType(juce::Justification::centredRight);setName("Studio FX rack");startTimerHz(20);}
StudioRack::~StudioRack(){stopTimer();}
void StudioRack::resized(){auto area=getLocalBounds();auto top=area.removeFromTop(30);impl->suiteTab.setBounds(top.removeFromLeft(125).reduced(2));impl->presetTab.setBounds(top.removeFromLeft(105).reduced(2));impl->routing.setBounds(top.reduced(8,0));impl->suiteTab.setToggleState(impl->showSuite,juce::dontSendNotification);impl->presetTab.setToggleState(!impl->showSuite,juce::dontSendNotification);impl->suite->setBounds(area);impl->suite->setVisible(impl->showSuite);impl->viewport.setBounds(area);impl->viewport.setVisible(!impl->showSuite);int y=0,focusOrder=1;const int available=juce::jmax(1,getWidth()-13),width=juce::jmin(1040,available),left=(available-width)/2;
    for(const int stage:{8,3,0,4,5,6,1,7,2}){const auto i=size_t(stage);const int height=impl->modules[i]->height();impl->modules[i]->setBounds(left,y,width,height);impl->modules[i]->setExplicitFocusOrder(focusOrder++);y+=height+8;}impl->content.setSize(available,y);}
void StudioRack::timerCallback(){if(!isShowing())return;for(auto& m:impl->modules)m->tick(m->getBounds().intersects(impl->viewport.getViewArea()));}
juce::Component* StudioRack::module(int index)const{return index>=0&&index<int(impl->modules.size())?impl->modules[size_t(index)].get():nullptr;}

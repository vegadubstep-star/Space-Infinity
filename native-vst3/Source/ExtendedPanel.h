#pragma once
#include "PluginProcessor.h"
#include "WorkflowControls.h"
#include "EnvelopeControls.h"
class ExtendedPanel final : public juce::Component,private juce::Timer {
    using SliderBinding=juce::AudioProcessorValueTreeState::SliderAttachment;
    using ChoiceBinding=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonBinding=juce::AudioProcessorValueTreeState::ButtonAttachment;
    class TableCanvas final : public juce::Component {
    public:
        SpaceInfinityProcessor& processor;int frame=0,last=-1;float lastValue=0;
        std::array<float,infinity::Wavetable::points> data{};
        explicit TableCanvas(SpaceInfinityProcessor& p):processor(p){reload();}
        void reload(){frame=juce::jlimit(0,processor.tableFrameCount()-1,frame);data=processor.tableFrame(frame);repaint();}
        void paint(juce::Graphics& g) override {
            g.fillAll(juce::Colour(0xff14181a));g.setColour(juce::Colour(0xff3b4347));g.drawHorizontalLine(getHeight()/2,0,float(getWidth()));
            juce::Path path;for(size_t i=0;i<data.size();++i){const float x=float(i)*getWidth()/float(data.size()-1),y=(1-data[i])*getHeight()*.5f;if(i==0)path.startNewSubPath(x,y);else path.lineTo(x,y);}
            g.setColour(juce::Colour(0xff76ceff));g.strokePath(path,juce::PathStrokeType(1.5f));
        }
        void mouseDown(const juce::MouseEvent& e) override {last=-1;draw(e);}
        void mouseDrag(const juce::MouseEvent& e) override {draw(e);}
        void mouseUp(const juce::MouseEvent&) override {processor.editTableFrame(frame,data);reload();}
        void draw(const juce::MouseEvent& e){
            const int point=juce::jlimit(0,int(data.size())-1,int(e.position.x/getWidth()*float(data.size()-1)));
            const float value=juce::jlimit(-1.0f,1.0f,1-2*e.position.y/getHeight());
            if(last>=0&&last!=point){const int lo=std::min(point,last),hi=std::max(point,last);for(int i=lo;i<=hi;++i)data[size_t(i)]=lastValue+(value-lastValue)*float(i-last)/float(point-last);}
            data[size_t(point)]=value;last=point;lastValue=value;repaint();
        }
    };
    class EnvelopeCanvas final:public EnvelopeView {public:explicit EnvelopeCanvas(SpaceInfinityProcessor& p):EnvelopeView(p,false){}};
    SpaceInfinityProcessor& processor;
    std::array<juce::Component,9> pages;
    juce::TabbedComponent tabs{juce::TabbedButtonBar::TabsAtTop};
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::unique_ptr<SliderBinding>> sliders;
    std::vector<std::unique_ptr<ChoiceBinding>> choices;
    std::vector<std::unique_ptr<ButtonBinding>> buttons;
    TableCanvas table;
    EnvelopeCanvas envelope;EnvelopeView ampEnvelope;
    juce::Slider frame;
    juce::ComboBox frameSize;
    juce::Label status;juce::Label* labState=nullptr;std::vector<juce::Component*> pitchExtras;bool showPitchDetails=false;
    std::unique_ptr<juce::FileChooser> chooser;
    template<class T> T& own(int page){auto item=std::make_unique<T>();auto& ref=*item;pages[size_t(page)].addAndMakeVisible(ref);controls.push_back(std::move(item));return ref;}
    void label(int page,const juce::String& text,juce::Rectangle<int> area){auto& l=own<juce::Label>(page);l.setText(text,juce::dontSendNotification);l.setBounds(area);l.setColour(juce::Label::textColourId,juce::Colour(0xffdbd6df));}
    void slider(int page,const char* id,const char* name,int x,int y,int width=350){
        label(page,name,{x,y,145,26});auto& s=own<ModSlider>(page);s.initialiseModulation(processor,id);s.setBounds(x+145,y,width-145,27);
        s.setSliderStyle(juce::Slider::LinearHorizontal);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,65,23);
        sliders.push_back(std::make_unique<SliderBinding>(processor.state,id,s));
        s.setNumDecimalPlacesToDisplay(3);
        const auto* p=processor.state.getParameter(id);s.setDoubleClickReturnValue(true,p->convertFrom0to1(p->getDefaultValue()));if(juce::String(id).containsIgnoreCase("attack")||juce::String(id).containsIgnoreCase("release"))configureTimeKnob(s);
    }
    ModSlider& knob(int page,const char* id,const char* name,int x,int y,int width,const char* unit=""){
        auto& caption=own<juce::Label>(page);caption.setText(name,juce::dontSendNotification);caption.setFont(instrument::body(11));caption.setBounds(x,y,width,20);caption.setJustificationType(juce::Justification::centred);caption.setColour(juce::Label::textColourId,juce::Colour(0xffdbd6df));
        auto& s=own<ModSlider>(page);s.setName(name);s.initialiseModulation(processor,id);s.setBounds(x+(width-80)/2,y+21,80,page==7?68:78);
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,18);
        sliders.push_back(std::make_unique<SliderBinding>(processor.state,id,s));const auto suffix=juce::String(unit);
        s.textFromValueFunction=[suffix](double value){return suffix=="%"?juce::String(value*100,0)+"%":juce::String(value,suffix=="s"?3:2)+(suffix.isEmpty()?juce::String{}:" "+suffix);};
        s.valueFromTextFunction=[suffix](const juce::String& text){return text.getDoubleValue()/(suffix=="%"?100:1);};s.updateText();
        const auto* p=processor.state.getParameter(id);s.setDoubleClickReturnValue(true,p->convertFrom0to1(p->getDefaultValue()));if(juce::String(id).containsIgnoreCase("attack")||juce::String(id).containsIgnoreCase("release")||juce::String(id).containsIgnoreCase("decay"))configureTimeKnob(s);return s;
    }
    void choice(int page,const char* id,juce::StringArray names,int x,int y,int width){auto& c=own<juce::ComboBox>(page);c.addItemList(names,1);c.setBounds(x,y,width,26);choices.push_back(std::make_unique<ChoiceBinding>(processor.state,id,c));}
    juce::TextButton& action(int page,const char* text,juce::Rectangle<int> area,std::function<void()> callback){auto& b=own<juce::TextButton>(page);b.setButtonText(text);b.setBounds(area);b.onClick=std::move(callback);return b;}
    void showResult(const juce::Result& result,const juce::String& success){status.setText(result.wasOk()?success:result.getErrorMessage(),juce::dontSendNotification);}
    void updateFrames(){const int count=processor.tableFrameCount();frame.setRange(1,std::max(2,count),1);frame.setEnabled(count>1);frame.setValue(table.frame+1,juce::dontSendNotification);table.reload();}
    void chooseTable(bool save){
        chooser=std::make_unique<juce::FileChooser>(save?"Export wavetable (512 samples per frame)":"Import wavetable WAV",juce::File{},"*.wav");
        const int flags=(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode)|juce::FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(flags,[safe=juce::Component::SafePointer<ExtendedPanel>(this),save](const juce::FileChooser& c){
            if(!safe||c.getResult()==juce::File{})return;
            const auto result=save?safe->processor.exportWavetable(c.getResult()):safe->processor.importWavetable(c.getResult(),safe->frameSize.getSelectedId());
            safe->showResult(result,save?"Wavetable exported (512 samples/frame).":"Wavetable loaded into oscillator A.");safe->table.frame=0;safe->updateFrames();
        });
    }
    void chooseImpulse(){
        chooser=std::make_unique<juce::FileChooser>("Load impulse response",juce::File{},"*.wav");
        const juce::Component::SafePointer<ExtendedPanel> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
            [safe](const juce::FileChooser& c){
                if(safe!=nullptr&&c.getResult()!=juce::File{})
                    safe->showResult(safe->processor.importImpulse(c.getResult()),"Impulse loaded: "+c.getResult().getFileName());
            });
    }
    void timerCallback() override {envelope.repaint();ampEnvelope.repaint();if(labState){const bool digital=processor.state.getRawParameterValue("engineMode")->load()>.5f,on=processor.state.getRawParameterValue("analogueLabEnabled")->load()>.5f;labState->setText(digital?"Digital mode bypasses the Lab. Switch LAB ON to hear it.":!on?"Lab bypassed. Switch LAB ON or choose a starting setting.":"Lab on - choose a starting point, then turn a knob.",juce::dontSendNotification);}}
public:
    explicit ExtendedPanel(SpaceInfinityProcessor& p):processor(p),table(p),envelope(p),ampEnvelope(p,true){
        setSize(730,465);addAndMakeVisible(tabs);
        const int visiblePages[]{0,3,7,8,1};const char* names[]{"EXPRESSION","WAVETABLE","ANALOG LAB","PITCH","SIGNATURE"};
        for(int i=0;i<5;++i)tabs.addTab(names[i],juce::Colour(0xff2a2d31),&pages[size_t(visiblePages[i])],false);
        knob(0,"ampVelocity","VELOCITY TO VOLUME",30,55,300,"%");label(0,"VELOCITY TO FILTER is beside the MAIN filter response. Formant and Morph filters show their shape control there instead.",{370,55,300,115});
        label(0,"Amp/filter envelopes and contours are on MAIN. Portamento is beside the main-page voicing selector.\nConvolver controls and impulse import are in the FX rack.",{25,210,680,90});
        label(0,"OUTPUT SAFETY",{25,320,145,26});choice(0,"outputSafety",{"Soft saturation","Clean headroom"},175,320,255);
        pages[3].addAndMakeVisible(table);table.setBounds(15,100,690,180);
        frame.setSliderStyle(juce::Slider::LinearHorizontal);frame.setTextBoxStyle(juce::Slider::TextBoxRight,false,60,24);frame.setBounds(80,55,230,27);
        frame.onValueChange=[this]{table.frame=juce::jlimit(0,processor.tableFrameCount()-1,int(frame.getValue())-1);table.reload();};pages[3].addAndMakeVisible(frame);
        label(3,"Frame",{15,55,60,27});pages[3].addAndMakeVisible(frameSize);frameSize.addItem("Import: 512 points",512);frameSize.addItem("Import: 1024 points",1024);frameSize.addItem("Import: 2048 points",2048);frameSize.setName("Import frame size");frameSize.setTooltip("Match the frame size of the WAV you import. This does not change playback quality or CPU use.");frameSize.setSelectedId(2048);frameSize.setBounds(335,55,185,27);
        action(3,"IMPORT",{15,10,105,28},[this]{chooseTable(false);});action(3,"EXPORT",{130,10,105,28},[this]{chooseTable(true);});
        action(3,"DUPLICATE",{245,10,110,28},[this]{processor.addTableFrame(table.frame);table.frame=processor.tableFrameCount()-1;updateFrames();});
        action(3,"DELETE FRAME",{365,10,130,28},[this]{processor.removeTableFrame(table.frame);table.frame=juce::jlimit(0,processor.tableFrameCount()-1,table.frame);updateFrames();});
        action(3,"SINE",{535,55,75,27},[this]{for(size_t i=0;i<table.data.size();++i)table.data[i]=float(std::sin(2*infinity::pi*double(i)/table.data.size()));processor.editTableFrame(table.frame,table.data);table.reload();});
        action(3,"SAW",{620,55,75,27},[this]{for(size_t i=0;i<table.data.size();++i)table.data[i]=2*float(i)/float(table.data.size())-1;processor.editTableFrame(table.frame,table.data);table.reload();});
        label(3,"Use WT POS on the oscillator to scan frames.",{15,305,690,26});
        action(3,"USE ON OSC A",{15,350,155,28},[this]{auto* wave=processor.state.getParameter("wave");wave->setValueNotifyingHost(wave->convertTo0to1(30));processor.state.getParameter("source")->setValueNotifyingHost(0);});
        label(3,"Draw, then release to apply. Up to 64 frames, 512 points each.\nChoose Custom Wavetable on either oscillator. Saves with project.",{185,345,520,50});updateFrames();
        const auto set=[this](const char* id,float value){auto* a=processor.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();};
        action(1,"ORIGINAL",{15,16,210,30},[set]{set("signatureVoicing",0);set("bodyDensity",0);});
        action(1,"BALANCED",{260,16,210,30},[set]{set("engineMode",0);set("signatureVoicing",.65f);});
        action(1,"FULL",{505,16,210,30},[set]{set("engineMode",0);set("signatureVoicing",1);});
        knob(1,"signatureVoicing","SIGNATURE SOUND",15,84,220,"%").setTooltip("A/B the original synth tone at 0%. Balanced is 65%. Active only on synthesised voices in Analogue mode.");
        knob(1,"bodyDensity","BODY DENSITY",250,84,220,"%").setTooltip("Restores the complementary oscillator's power through the mix and adds restrained low-mid weight. It leaves the sub under its shared note envelope.");
        label(1,"Warm harmonic colour and a stronger centre. BODY DENSITY compensates the oscillator mix without extra voices.",{495,77,210,120});
        label(1,"Signature is audible in Analogue mode. Body Density acts on synth oscillator mixing; original sample playback is unchanged.",{15,240,690,52});
        const auto sweep=[set](float amount,float time){set("pitchEnvAmount",amount);set("pitchEnvAttack",0);set("pitchEnvDecay",time);set("pitchEnvVelocity",0);};
        action(8,"OFF",{20,15,100,28},[sweep]{sweep(0,.09f);});
        action(8,"PUNCH",{135,15,120,28},[sweep]{sweep(3,.065f);});
        action(8,"DROP",{270,15,120,28},[sweep]{sweep(12,.3f);});
        action(8,"RISE",{405,15,120,28},[sweep]{sweep(-12,.45f);});
        knob(8,"pitchEnvAmount","SWEEP",15,70,215,"st").setTooltip("Start above (+) or below (-) the played note, then return to it. Zero turns the sweep off.");
        knob(8,"pitchEnvDecay","TIME",245,70,215,"s").setTooltip("How quickly the pitch sweep reaches the played note. Shift-drag for fine adjustment.");
        knob(8,"midiBendRange","MIDI WHEEL RANGE",475,70,215,"st").setTooltip("Range of an incoming MIDI wheel, bounded by the up/down stops on MAIN.");
        label(8,"Above (+) or below (-)\nthe played note",{20,179,225,40});
        label(8,"Short: punch\nLong: a smooth slide",{250,179,225,40});
        label(8,"The main wheel returns\nto centre when released",{480,179,225,40});
        auto& details=action(8,"DETAILS",{580,225,110,26},[this]{showPitchDetails=!showPitchDetails;for(auto* c:pitchExtras)c->setVisible(showPitchDetails);});details.setClickingTogglesState(true);details.setName("Pitch details");
        const auto firstDetail=controls.size();
        knob(8,"pitchEnvAttack","SWEEP ATTACK",15,255,215,"s");knob(8,"pitchEnvVelocity","VELOCITY RESPONSE",245,255,215,"%");knob(8,"concertPitch","A4 TUNING",475,255,215,"Hz");
        for(size_t i=firstDetail;i<controls.size();++i){pitchExtras.push_back(controls[i].get());controls[i]->setVisible(false);}
        label(8,"For note-to-note glide, use Mono / Legato and PORTAMENTO on MAIN.",{20,365,690,26});
        const auto activate=[this,set]{set("engineMode",0);set("analogueLabEnabled",1);if(processor.state.getRawParameterValue("analogueLabRange")->load()<1)set("analogueLabRange",1);};
        auto& lab=own<juce::ToggleButton>(7);lab.setButtonText("LAB ON");lab.setBounds(15,10,120,28);lab.setName("Analogue Lab on");buttons.push_back(std::make_unique<ButtonBinding>(processor.state,"analogueLabEnabled",lab));lab.onClick=[this,activate]{if(processor.state.getRawParameterValue("analogueLabEnabled")->load()>.5f)activate();};
        labState=&own<juce::Label>(7);labState->setBounds(145,10,565,40);labState->setColour(juce::Label::textColourId,juce::Colour(0xff76ceff));
        const auto labPreset=[set,activate](int preset){activate();for(auto id:{"labVoiceStereo","analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift","analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling"})set(id,0);set("analogueLabRange",1);set("labWarmth",preset==0?0:preset==1?.65f:.8f);set("labMovement",preset==0?0:preset==1?.12f:.5f);set("labVariation",preset==0?0:preset==1?.25f:.7f);};
        action(7,"NEUTRAL",{15,65,160,30},[labPreset]{labPreset(0);});action(7,"WARM",{190,65,160,30},[labPreset]{labPreset(1);});action(7,"VINTAGE",{365,65,160,30},[labPreset]{labPreset(2);});
        knob(7,"labWarmth","WARMTH",15,130,220,"%").onDragStart=activate;
        knob(7,"labMovement","MOVEMENT",255,130,220,"%").onDragStart=activate;
        knob(7,"labVariation","VARIATION",495,130,220,"%").onDragStart=activate;
        label(7,"Rich harmonics and rounded edges.\nKeeps loudness balanced.",{25,235,210,75});
        label(7,"Subtle drift.\nAdds life to oscillator layers.",{265,235,210,75});
        label(7,"Voice and filter character.\nEach note feels less uniform.",{505,235,210,75});
        knob(7,"analogueOscDrift","PITCH DRIFT",14,297,168,"%").onDragStart=activate;
        knob(7,"analogueFilterSpread","CUTOFF TOLERANCE",190,297,168,"%").onDragStart=activate;
        knob(7,"analogueEnvSpread","ENVELOPE TOLERANCE",366,297,168,"%").onDragStart=activate;
        knob(7,"labVoiceStereo","VOICE STEREO",542,297,168,"%").onDragStart=activate;
        addAndMakeVisible(status);status.setBounds(15,433,700,27);status.setColour(juce::Label::textColourId,juce::Colour(0xffd8c8a7));startTimerHz(15);timerCallback();
    }
    void selectTab(int index){const int pages[]{0,3,7,8,1};for(int i=0;i<5;++i)if(pages[i]==index){tabs.setCurrentTabIndex(i);return;}tabs.setCurrentTabIndex(0);}
    void resized() override {tabs.setBounds(0,0,730,425);}
};

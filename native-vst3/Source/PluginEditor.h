#pragma once
#include "PluginProcessor.h"
#include "PopupScope.h"
#include "HardwareTheme.h"
#include "MainWorkbench.h"
#include "RhythmPages.h"
#include "FilterDisplay.h"
#include "SamplerControls.h"
#include "StereoOutputMeter.h"
#include "TranceArpPanel.h"
#include "HelpTooltipWindow.h"
class ModulationBadge;
class StudioRack;
class KeyboardFocusPolicy;
class SamplerDisplay;
class PresetSelector final : public juce::ComboBox {
public:
    std::function<void()> beforeOpen;
    void showPopup() override {if(beforeOpen)beforeOpen();juce::ComboBox::showPopup();}
};
class SpaceInfinityEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::DragAndDropTarget, private juce::Timer, public PopupHost {
public:
    explicit SpaceInfinityEditor(SpaceInfinityProcessor&);
    ~SpaceInfinityEditor() override;
    void paint(juce::Graphics&) override;
    void dismissPopupsFor(juce::Component*) override;
    void visibilityChanged() override {if(!isShowing())closePopup();}
    void resized() override;
    void fitToScreen();
    bool isInterestedInDragSource(const juce::DragAndDropTarget::SourceDetails& d) override {return d.description.toString().startsWith("INFINITY:");}
    void itemDragMove(const juce::DragAndDropTarget::SourceDetails&) override;
    void itemDropped(const juce::DragAndDropTarget::SourceDetails&) override {}
private:
    std::unique_ptr<KeyboardFocusPolicy> keyboardFocusPolicy;
    float interfaceScale=1;
    juce::Point<float> interfaceOffset;
    juce::AffineTransform interfaceTransform()const{return juce::AffineTransform::scale(interfaceScale).translated(interfaceOffset.x,interfaceOffset.y);}
    juce::Point<float> toLogical(juce::Point<float> point)const{return (point-interfaceOffset)/interfaceScale;}
    int layoutWidth()const{return 1280;}
    int layoutHeight()const{return 868;}
    juce::Rectangle<int> layoutBounds()const{return {0,0,layoutWidth(),layoutHeight()};}
    juce::TextButton fitButton{"FIT"},inspectButton{"MOD"},helpButton{"HELP ON"},compareButton{"COMPARE"},keepCompareButton{"KEEP"},sampleAssistButton{"ASSIST"};
    void timerCallback() override;
    HelpTooltipWindow controlTips{this,650};
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void drawMotionAt(juce::Point<int>);
    int draggedMacro=-1, hoverTarget=0;
    int targetAt(juce::Point<int>) const;
    juce::Rectangle<int> targetBounds(int) const;
    void assignMacro(int macro,int target,bool inverted);
    juce::Rectangle<int> motionGraph;
    int lastMotionPoint=-1;
    float lastMotionValue=0.0f;
    std::array<bool,17> motionGestures{};
    float meterPeak=0.0f,logoLevel=0.0f,meterHeldPeak=0.0f;
    int clipHold=0,meterPeakHold=0;
    HardwareTheme hardwareLook;
    juce::Image hardwareFace;
    float hardwareFaceScale=0;
    bool cachedFxPage=false;
    SpaceInfinityProcessor& processor;
    std::unique_ptr<StudioRack> studioRack;
    std::unique_ptr<filterui::FilterDisplay> filterDisplay;
    std::unique_ptr<filterui::ToneControl> filterToneControl;
    std::array<std::unique_ptr<samplerui::Controls>,2> samplerControls;
    juce::TextButton lifeButton{"VOICE+"};
    bool sampledOctaveBindings=false,layerOctaveBindings=false;
    void updateSamplerOctaves();
    void updateSourceControls();
    std::unique_ptr<rhythmui::GatePage> gatePage;
    struct FxSourceButton final:ModSourceButton {
        juce::String getTooltip()override{
            return description.startsWith("INFINITY:LFO:")
                ?"Drag onto any compatible control. Click to edit this LFO; drag the destination’s coloured depth indicator to adjust depth."
                :description=="INFINITY:ENV:0"?"Drag the amp envelope onto a compatible control. Click to edit the envelope."
                :"Drag onto any compatible control. Click to select this macro; use the adjacent slider to hear it.";
        }
    };
    std::array<FxSourceButton,3> pageLfoSources;std::array<FxSourceButton,4> pageMacroSources;
    FxSourceButton pageEnvSource;
    std::array<PrecisionSlider,4> pageMacroAmounts;
    void refreshFxSources();
    std::array<juce::TextButton,2> unisonButtons;
    std::array<juce::ComboBox,2> warpModes,unisonModes;
    std::array<ModSlider,2> warpAmounts;
    juce::TextButton gateTab{"GATE"},arpTab{"ARP"};
    std::unique_ptr<arpui::Panel> arpPanel;
    int auxiliaryPage=0;
    void showPage(int page);
    std::unique_ptr<MainWorkbench> workbench;
    std::unique_ptr<EnvelopePane> filterEnvelope;
    std::unique_ptr<SubPanel> subPanel;
    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;std::array<juce::Label,3> samplerLabels;
    MasterReadout masterReadout;
    StereoOutputMeter stereoOutputMeter;
    ModSlider melt;juce::Label meltLabel;
    std::array<ModSlider,2> oscillatorGains,wtPositions,oscillatorPans;
    std::array<juce::Label,2> gainLabels;
    std::array<juce::ToggleButton,4> filterRoutes;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> routeBindings;
    std::unique_ptr<SamplerDisplay> sampleDisplay,liveDisplay;
    juce::Image infinityLogo,logoShadow,logoLight,orbitalBrand;
    // Popups borrow the processor and look-and-feel, so their lifetime must
    // end before the editor and processor that they refer to are destroyed.
    std::unique_ptr<PopupSurface> popupContent;
    std::unique_ptr<juce::CallOutBox> popup;
    juce::Rectangle<float> popupAnchor;
    void openPopup(std::unique_ptr<juce::Component>,juce::Rectangle<int>,bool physical=false);
    void closePopup();
    void refreshPresetMenu();
    void openPresetManager();
    juce::String displayedPresetKey;
    juce::TextButton bankButton{"BANK"};
    PresetSelector presets;
    juce::ComboBox waveform, waveform2, source, layerSource, motionShape, motionBars;
    ModSlider motionDepth, noiseLevel, analogueCharacter;
    juce::Label analogueLabel,preDriveLabel,portamentoLabel;
    ModSlider preDrive,portamento,sampleGainKnob,samplePanKnob;
    juce::Label sampleGainLabel,samplePanLabel;
    juce::TextButton samplePitchButton{"PITCH"};
    juce::ToggleButton sampleOsc{"+ OSC B"};
    juce::TextButton sampleGrains{"GRAINS"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sampleGainBinding,samplePanBinding;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sampleOscBinding;
    juce::ComboBox analogueOn;
    juce::TextButton analogueLabButton{"LAB"},pitchSettings{"PITCH"};
    NoiseSoundChoice noiseType;
    juce::Label noiseHeader,noiseLevelLabel;
    juce::Rectangle<int> noiseBounds;
    juce::TextButton noiseOpen{"NOISE"},subOpen{"SUB"};
    std::array<ModSlider,4> oscillatorSliders,unisonTone;
    std::array<ModSlider,3> octaveControls;
    std::array<ModSlider,2> semitoneControls;
    // Attachments must be destroyed before the sliders they listen to.
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,3> octaveBindings;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,2> semitoneBindings;
    std::array<ModSlider,2> unisonSliders;
    std::array<juce::Slider,4> macros;

    int selectedLfo=0, selectedSource=0;
    std::array<juce::Rectangle<int>,3> lfoTabs;
    juce::Rectangle<int> envelopeTab, envelopeGraph;
    int envelopeDrag=-1;
    float envelopeDragDuration=1.0f;
    juce::ComboBox lfoSync,lfoMode;
    juce::ToggleButton lfoPower{"LFO ON"},vibratoPower{"VIBRATO"},longEnvelope{"LONG x3"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lfoPowerBinding,vibratoPowerBinding,longEnvelopeBinding;
    juce::Slider lfoSpeed;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfoBarsBinding,lfoSyncBinding,lfoModeBinding;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoSpeedBinding;
    // SliderAttachment borrows its Slider. Declare the points first so reverse
    // member destruction detaches all listeners before destroying the controls.
    std::array<juce::Slider,17> motionPoints;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,17> lfoPointBindings;
    std::array<std::unique_ptr<ModulationBadge>,28> modulationBadges;
    void bindLfoControls();
    void updateLfoRateVisibility();
    void refreshModulationIndicators();
    int routeSourceForTarget(int target) const;
    std::pair<juce::RangedAudioParameter*,juce::RangedAudioParameter*> routeForTarget(int target,bool select);
    std::array<juce::Point<float>,3> envelopeNodes() const;
    float envelopeDuration() const;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> motionDepthAttachment;
    juce::ComboBox delaySync, delayMode, reverbSpace, sampleLoop, sampleReverse, filterMode, voiceMode;
    std::array<ModSlider,2> sampleTrim;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,2> trimAttachments;
    ModSlider sampleRoot, compAmount;
    SpringPitchWheel pitchWheel;std::array<ModSlider,2> pitchLimits;juce::Label sourceHeader;
    void updatePitchLimits();
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> fxChoices;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> compAttachment, pitchAttachment;
    juce::ToggleButton osc1{"OSC 1"}, osc2{"OSC 2"};
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,2> oscAttachments;
    juce::TextButton warpA{"WARP"}, warpB{"WARP"};
    std::array<juce::Slider,28> rackControls;
    std::array<juce::Label,28> rackLabels;
    std::array<juce::ToggleButton,6> rackEnabled;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,6> rackPower;
    std::array<juce::TextButton,2> previousWave,nextWave;
    juce::TextButton extendedButton{"ENGINES"};
    juce::TextButton mainTab{"MAIN"}, fxTab{"FX"};
    std::vector<juce::Component*> mainControls;
    bool fxPage=false;
    void updatePage();
    juce::TextButton eqButton{"EQ"};
    juce::TextButton previousPreset{"<"}, nextPreset{">"};
    juce::TextButton undoButton{"Undo"}, redoButton{"Redo"};
    juce::TextButton polishedSaveButton{"SAVE POLISHED"},polishedFolderButton{"FOLDER"};
    juce::Label polishedStatus;
    std::unique_ptr<juce::FileChooser> polishedFolderChooser;
    void choosePolishedFolder(bool exportAfterSelection);
    void savePolishedPreset();
    juce::TextButton importButton{"IMPORT CLEAN"};
    std::unique_ptr<juce::FileChooser> sampleChooser;
    juce::Label title, subtitle;
    std::array<ModSlider,17> knobs;
    std::array<juce::Label,17> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttachment, sourceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rootAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpaceInfinityEditor)
};


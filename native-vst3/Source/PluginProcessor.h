#pragma once
#include "RealtimeMediaMailbox.h"
#include "LatestMoveMailbox.h"
#include "RealtimeKeyboardBridge.h"
#include "PackedStereoScope.h"
#include "ExactExp2Cache.h"
#include "OscillatorPhaseBank.h"
#include "CircuitVoicing.h"
#include "SignatureVoicing.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "PostVoiceSoA.h"
#endif
#include "SparseOscWork.h"
#include "MusicalTail.h"
#include "SampleDirectionFade.h"
#include "VoiceExtensions.h"
#include "VoiceState.h"
#include "StackGeometryCache.h"
#include "TruePeakSafety.h"
#include "SpaceStackFx.h"
#include "FilterLevelMatch.h"
#include "LowWeight.h"
#include "DimensionChorus.h"
#include "CharacterFilters.h"
#include "SampleBlend.h"
#include "SampleFidelity.h"
#include "AnalogueResponse.h"
#include "SampleAssist.h"
#include "SampleMap.h"
#include "TranceArp.h"
#include <unordered_map>
#include "OscillatorMelt.h"
#include <JuceHeader.h>

namespace infinity::mastergain {
inline constexpr float legacyMaximum=1.2f;
inline constexpr float maximum=1.7782794100389228f; // +5 dB
// Preserve the existing modulation range at old saved gain values. Extra
// headroom is explicitly dialled in, rather than scaling existing presets.
inline float extension(float base) noexcept { return juce::jmax(1.0f,base/legacyMaximum); }
inline float flexible(float value,float offset,float factor) noexcept {
    return juce::jlimit(0.0f,1.0f,value/factor/legacyMaximum+offset)*legacyMaximum*factor;
}
inline float output(float value,float legacyModulation,float factor) noexcept {
    return juce::jlimit(0.0f,legacyMaximum,value/factor+0.5f*legacyModulation)*factor;
}
}
#include "AnalogueCircuit.h"
#include "ExtendedEngine.h"
#include "PresetLibrary.h"
#include "SampleSources.h"
#include "FactorySampleZones.h"
#include "StudioEffects.h"
#include "RhythmFX.h"
#include "DistortionFX.h"
#include "StudioEQ.h"
#include "WorkflowDSP.h"
#include "ManualUnison.h"
#include "SaturationLevelMatch.h"
#include "DelayRepeatShaper.h"
namespace infinity {class CustomTableQuality;}
class ImpulseWorker;
class SpaceInfinityProcessor : public juce::AudioProcessor {
public:
    static constexpr int processingOversampling=4;
    // Existing native offline stress fixtures inspect live/releasing notes
    // after processBlock; no added real-time work or state changes.
    std::array<int,2> activeVoiceCountsForTesting() const noexcept {
        std::array<int,2> result{};
        for(const auto& v:voices)if(v.active){++result[0];if(v.released)++result[1];}
        return result;
    }
    // Native regression only; holds the non-audio media writer lock.
    template<class F> void withSampleLockForTesting(F&& function){
        const juce::SpinLock::ScopedLockType lock(sampleLock);function();
    }

    // Benchmark-only: choose before prepareToPlay. Production remains 4x.
    // Diagnostic-only: choose before prepareToPlay, never during processing.
    // The released path and all saved presets remain at 4x.
    void useEconomyOversamplingForTesting(bool enabled) noexcept { diagnosticRenderRate=enabled?2:processingOversampling; }
    void useRateArchitectureForTesting(int multiplier) noexcept {
        diagnosticRenderRate=multiplier==1?1:multiplier==2?2:processingOversampling;
    }
    int rateArchitectureForTesting() const noexcept {return renderOversampling;}
    void useFigBugBasicForTesting(bool enabled) noexcept {diagnosticFigBugBasic=enabled;figBugTapSamples=0;figBugTapSamplesByOscillator={};}
    std::array<uint64_t,2> figBugTapSamplesByOscillatorForTesting() const noexcept{return figBugTapSamplesByOscillator;}
    uint64_t figBugTapSamplesForTesting() const noexcept{return figBugTapSamples;}
    int figBugActiveNotesForTesting()const noexcept {int n=0;for(const auto& v:voices)n+=v.active;return n;}
    // Test-only, set before prepare; not a host or preset parameter.
    void useNativeEdgeQualityForTesting(bool enabled) noexcept {diagnosticNativeEdges=enabled;}
    void useRawTriangleSlopeForTesting(bool enabled) noexcept {diagnosticRawTriangleSlope=enabled;}
    void useRawTriangleVectorForTesting(bool enabled) noexcept {diagnosticRawTriangleVector=enabled;}
    void usePreparedNativeEdgeForTesting(bool enabled) noexcept {diagnosticPreparedNativeEdge=enabled;}
    void useCompactWideForTesting(bool enabled) noexcept {diagnosticCompactWide=enabled;}
    void useCompactMixedForTesting(bool enabled) noexcept {diagnosticCompactMixed=enabled;}
    void useNoteDependenciesForTesting(bool enabled) noexcept {diagnosticNoteDependencies=enabled;}
    void useAttackDependencyForTesting(bool enabled) noexcept {diagnosticAttackDependency=enabled;}
    void useGuardedLegacyLodForTesting(bool enabled) noexcept {diagnosticGuardedLegacyLod=enabled;}
    void useLegacyDependenciesForTesting(bool enabled) noexcept {diagnosticLegacyDependencies=enabled;}
    void countLegacyDependenciesForTesting(bool enabled) noexcept {diagnosticCountLegacyDependencies=enabled;}
    std::array<uint64_t,4> legacyDependenciesCountsForTesting() const noexcept {return diagnosticLegacyDependenciesCalls;}
    void resetLegacyDependenciesCountsForTesting() noexcept {diagnosticLegacyDependenciesCalls.fill(0);}
    void countGuardedLegacyLodForTesting(bool enabled) noexcept {diagnosticCountLegacyLod=enabled;}
    std::array<uint64_t,5> guardedLegacyLodCountsForTesting() const noexcept {return diagnosticLegacyLodCalls;}
    void resetGuardedLegacyLodCountsForTesting() noexcept {diagnosticLegacyLodCalls.fill(0);}
    void useCompactVectorForTesting(bool enabled) noexcept {diagnosticCompactVector=enabled;}
    void useCompactNativeMipForTesting(bool enabled) noexcept {diagnosticCompactMip=enabled;}
    void useAdjacentNativeEdgeForTesting(bool enabled) noexcept {diagnosticAdjacentNativeEdge=enabled;}
    bool nativeEdgeQualityRequestedForTesting() const noexcept {return diagnosticRenderRate==1&&diagnosticNativeEdges;}
    // QA: compare placement of the same onset ramp before prepareToPlay.
    void useCircuitOnsetForTesting(bool enabled) noexcept {diagnosticCircuitOnset=enabled;}
    // Native regression harness: not a plug-in parameter or saved setting.
    void useAdaptiveReleaseBudgetForTesting(bool enabled){adaptiveReleaseBudget.store(enabled,std::memory_order_relaxed);}
    void useWarmEnsembleForTesting(bool enabled) noexcept {warmEnsembleProbe.store(enabled?1:0,std::memory_order_relaxed);}
    void useWarmEnsembleVariantForTesting(int variant) noexcept {warmEnsembleProbe.store(juce::jlimit(0,10,variant),std::memory_order_relaxed);}
    void useSharedUnisonReadsForTesting(bool enabled){sharedUnisonReads.store(enabled,std::memory_order_relaxed);}
    void useSparseUnisonForTesting(bool enabled){useSparseUnison.store(enabled,std::memory_order_relaxed);sparseOscWork.rendered=0;}
    uint64_t sparseUnisonFramesForTesting() const noexcept{return sparseOscWork.rendered;}
    // Diagnostic only, selected outside the callback. 0: ordinary candidate;
    // 1: prior kernels, 2: candidate kernels with counts.
    void useCandidate13ForTesting(int mode) noexcept {
        candidate13Probe.store(mode,std::memory_order_relaxed);
        candidate13StackFrames=candidate13TapFrames=0;
    }
    std::array<uint64_t,2> candidate13CountsForTesting() const noexcept {
        return {candidate13StackFrames,candidate13TapFrames};
    }
    bool refinedSoundEnabled()const{return studioSignalFlow.load(std::memory_order_relaxed)&&refinedSound.load(std::memory_order_relaxed);}
    juce::MidiKeyboardState keyboardState;
    void refreshKeyboardDisplay(){realtimeKeyboard.refreshDisplay();}
    explicit SpaceInfinityProcessor(const juce::File& presetDirectory={},bool installIncludedBanks=false);
    ~SpaceInfinityProcessor() override;
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto input=layout.getMainInputChannelSet();
        return layout.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()
            &&(input.isDisabled()||input==juce::AudioChannelSet::mono()||input==juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override {return true;}
    const juce::String getName() const override {return "Infinity";}
    bool acceptsMidi() const override {return true;}
    bool producesMidi() const override {return false;}
    bool isMidiEffect() const override {return false;}
    double getTailLengthSeconds() const override;
    float envelopeTimeScale(bool amplitude) const {
        return param("padEnvelopeRange")>.5f?12.f:amplitude&&param("ampLong")>.5f?3.f:1.f;
    }
    int getNumPrograms() override {return 1;}
    int getCurrentProgram() override {return 0;}
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override {return "Custom";}
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    juce::UndoManager parameterUndo;
    juce::AudioProcessorValueTreeState state;
    void loadPreset(int index);
    SpaceStackFx& suiteFx() noexcept {return *spaceStack;}
    bool suiteProcessing()const noexcept {return spaceStack&&spaceStack->hasContent();}
    void syncSuiteLatency();
    PresetLibrary& presetBank() noexcept {return *library;}
    juce::Result loadBankPreset(int index);
    juce::Result ensureBundledPresets(bool repair=false);
    juce::String bundledPresetError;
    juce::Result saveNewPreset(const juce::String& name);
    juce::Result replaceBankPreset(int index);
    juce::Result exportPreset(const juce::File&,bool overwrite=false);
    juce::File polishedPresetFolder() const;
    juce::Result setPolishedPresetFolder(const juce::File&);
    juce::Result exportPolishedPreset();
    juce::File presetExportFolder() const {return lastPresetExportFolder.isDirectory()?lastPresetExportFolder:library->folder();}
    juce::String selectedPresetKey() const {return state.state.getProperty("presetKey").toString();}

    static juce::String eqId(int band,const char* field);
    static constexpr std::array<float,7> eqFrequencies{60,120,250,500,1000,3000,8000};
    static juce::StringArray oscillatorWaves(bool follow=false);
    static float oscillatorFrameSample(double phase,int wave,float position,double phaseIncrement=0,bool bandlimited=false,bool forceTable=false,float lodHint=-1);
    static float oscillatorSample(double phase,int wave);
    static float warpedSample(double phase,int wave,int mode,float amount,float modulator);
    static juce::StringArray filterNames(bool originalOnly=false);
    int filterSelection() const {const int extra=int(param("characterFilterMode"));return extra>0?extra+6:int(param("filterMode"));}
    float filterDisplayCutoff() const noexcept {return displayedFilterCutoff.load(std::memory_order_relaxed);}
    float filterDisplayResonance() const noexcept {return displayedFilterResonance.load(std::memory_order_relaxed);}
    float filterDisplayVowel() const noexcept {return displayedFilterVowel.load(std::memory_order_relaxed);}
    float filterDisplayMorph() const noexcept {return displayedFilterMorph.load(std::memory_order_relaxed);}
    float takeOutputPeak() noexcept { return outputPeak.exchange(0.0f); }
    std::array<float,2> takeOutputChannelPeaks() noexcept {return {outputChannelPeaks[0].exchange(0.f,std::memory_order_relaxed),outputChannelPeaks[1].exchange(0.f,std::memory_order_relaxed)};}
    void loadMotionShape(int index);
    infinity::trancearp::Settings arpSettings()const;
    void loadArpPattern(int index);
    void writeArpPhrase(const infinity::trancearp::Phrase& phrase);
    float arpNoteGate(int step)const;
    void setArpNoteGate(int step,float factor);
    void generateArpVariation();
    int arpPlayingStep()const{return tranceArp.displayStep.load(std::memory_order_relaxed);}
    int arpPlayingRoot()const{return tranceArp.displayRoot.load(std::memory_order_relaxed);}
    static juce::StringArray motionNames();
    static juce::StringArray macroNames();
    static juce::StringArray macroTargets();
    static juce::String macroRouteId(int macro,int slot,bool depth);
    static juce::String modulationRouteId(int source,int slot,bool depth);
    static juce::String lfoParameterId(int lfo,const char* field);
    static juce::String lfoPointId(int lfo,int point);
    void loadLfoShape(int lfo,int index);
    void enableLfoCurve(int lfo);
    studio::EditableCurve lfoCurve(int lfo) const;
    float lfoCurveValue(int lfo,double phase) const;
    float lfoDisplayPhase(int index) const noexcept {return displayedLfoPhase[size_t(index)].load();}
    static juce::String motionPointId(int index);
    juce::Result importSample(const juce::File&,bool cleanStart=false);
    int importedSampleRegions()const {const juce::SpinLock::ScopedLockType lock(sampleLock);return int(importedRegions.size());}
    sampleassist::Suggestion analyseSample();
    bool applySampleSuggestion(const sampleassist::Suggestion&,bool root,bool loop);
    void auditionOriginalSample(bool on){sampleOriginal.store(on&&state.getRawParameterValue("source")->load()>0);}
    bool auditioningOriginalSample()const{return sampleOriginal.load();}
    void captureComparisonBaseline();
    bool compareOriginalPreset(bool original);
    bool comparingOriginalPreset()const{return comparisonOriginal;}
    void keepComparedPreset();
    static juce::StringArray sourceNames();
    static const juce::StringArray& presetNames();
    static juce::String presetCategory(int index);
    static juce::String presetCreator(int index);
    static juce::String presetTags(int index);
    juce::Result hybridisePresets(int parentA,int parentB,float blend);
    const juce::MidiBuffer& generatedNotes() const noexcept {return receivedMidi;}
    juce::Result importWavetable(const juce::File&,int frameSize);
    juce::Result captureWavetableFromSample(const juce::File& wav={});
    juce::Result exportWavetable(const juce::File&);
    std::array<float,infinity::Wavetable::points> tableFrame(int index);
    int tableFrameCount();
    std::shared_ptr<const infinity::Wavetable> wavetableForDisplay() const {
        return std::atomic_load(&displayWavetable);
    }
    void editTableFrame(int index,const std::array<float,infinity::Wavetable::points>&);
    void addTableFrame(int copyFrom);
    void removeTableFrame(int index);
    juce::Result importImpulse(const juce::File&);
    struct SampleView {std::array<float,512> low{},high{};int samples=0,channels=0;double rate=0;float onset=0;};
    bool sampleView(int source,SampleView&,double from=0,double to=1);
    float nearestSampleZero(int source,float position,double searchMs=5);
    std::array<float,1024> outputScope(bool fullRate=false,int channel=-1) const;
    std::array<float,2> outputScopeLevels()const;
    float samplePlayhead() const {return displayedSamplePosition.load();}
    std::array<float,3> compressorLevels() const;
    std::array<float,3> compressorReduction() const;
    std::array<float,512> impulseView() const;
    bool impulseBuilding() const {return irBusy.load();}
    juce::String impulseName() const;
    double hostBpm() const {return displayedBpm.load();}
    void useGateCurveFromSteps();
    void loadGatePreset(int);
    float distortionInputPeak()const{return distortion.drivenInputPeak();}
    void compareEffectLevel(int stage,bool on){if(stage>=0&&stage<9)fxCompare[size_t(stage)].store(on);}
    bool comparingEffectLevel(int stage)const{return fxCompare[size_t(stage)].load();}
    float effectPeak(int stage) {return fxPeak[size_t(stage)].exchange(0); }
    bool effectClipping(int stage) {return fxClip[size_t(stage)].exchange(false);}
    static constexpr std::array<int,9> defaultPresetFxOrder{8,3,0,4,5,6,1,7,2};
    std::array<int,9> presetFxOrder() const;
    void movePresetEffect(int stage,int direction);
    int presetFxPresence() const;
    void replacePresetEffectsWithRack();
    void setPresetEffectPresent(int stage,bool present);
    bool presetEffectCollapsed(int stage) const {return stage>=0&&stage<9&&(presetFxCollapsed.load()&(1<<stage))!=0;}
    void collapsePresetEffect(int stage,bool collapsed);
    void watchEffectScope(int stage,bool on){if(stage>=0&&stage<9)effectScopeViewers[size_t(stage)].fetch_add(on?1:-1);}
    std::array<std::array<float,512>,2> effectStereoScope(int stage) const;
    float impulseSeconds() const {return displayedImpulseSeconds.load();}
    juce::StringArray flexibleTargets() const;
    std::vector<std::pair<int,juce::String>> availableFlexibleTargets() const;
    void assignFlexibleMacro(int macro,int slot,int target);
    void assignFlexibleSource(int source,int slot,int target);
    static int flexibleRouteIndex(int source,int slot){return source==10?160+slot:source==9?144+slot:source<3?(slot<3?source*3+slot:105+source*13+slot-3):source<6?9+(source-3)*16+slot:57+(source-6)*16+slot;}
    static juce::String flexibleDepthId(int source,int slot){if(source==10)return "freeMacroDepth3_"+juce::String(slot);if(source==9)return "ampFlexDepth_"+juce::String(slot);return juce::String(source<3?"freeMacroDepth":source<6?"lfoFlexDepth":"performanceFlexDepth")+juce::String(source<3?source:source<6?source-3:source-6)+"_"+juce::String(slot);}
    static juce::String flexibleTargetId(int source,int slot){if(source==10)return "freeMacroTarget3_"+juce::String(slot);if(source==9)return "ampFlexTarget_"+juce::String(slot);return juce::String(source<3?"freeMacroTarget":source<6?"lfoFlexTarget":"performanceFlexTarget")+juce::String(source<3?source:source<6?source-3:source-6)+"_"+juce::String(slot);}
    static juce::String modulationPolarityId(int source,int slot,bool legacy=false){if(legacy)return source>=4&&source<8?"modPolarity"+juce::String(source)+"_"+juce::String(slot):juce::String{};return source==9?"ampFlexPolarity_"+juce::String(slot):source>=3&&source<6?"lfoFlexPolarity"+juce::String(source-3)+"_"+juce::String(slot):juce::String{};}
    int flexibleSourceTarget(int source,int slot)const{return flexibleRoute[size_t(flexibleRouteIndex(source,slot))].load();}
    int flexibleTargetIndex(const juce::String& id)const {for(size_t i=0;i<flexibleTargetList.size();++i)if(flexibleTargetList[i].id==id)return int(i);return -1;}
    bool dropModulation(const juce::String&,const juce::String&);
    bool hasFlexibleModulationRoutes()const noexcept{return flexibleAssigned.load(std::memory_order_relaxed);}
    juce::String modulationDepthFor(const juce::String&,const juce::String&)const;
    int flexibleMacroTarget(int macro,int slot) const {return flexibleRoute[size_t(flexibleRouteIndex(macro==3?10:macro,slot))].load();}
    float effectiveParameter(const char* id) const {return param(id);}
    void selectGateShape(int);int gateEditorShape()const{return gateEditingSlot.load();}
    studio::EditableCurve activeGateCurve()const;juce::String gateShapeState()const;void restoreGateShapes();void resetGateShapes();std::array<studio::EditableCurve,12> gateShapesForAudio();
    float gatePhaseView()const{return gateViewPhase.load();}
    static int legacyTargetIndex(const juce::String&);
    int gateStep() const {return displayedGateStep.load();}
private:
    infinity::RealtimeKeyboardBridge realtimeKeyboard{keyboardState};
    std::atomic<int> warmEnsembleProbe{0}; // native evaluation only; not persisted
    bool useAvx2Saw=false; // capability checked during construction
    std::unique_ptr<SpaceStackFx> spaceStack;bool suiteForChunk=false;float suiteMasterTarget=.65f;
    juce::AudioBuffer<float> suiteSidechain;juce::MidiBuffer suiteMidi;
    juce::File lastPresetExportFolder;
    juce::MemoryBlock comparisonBaseline,comparisonEdited;
    bool comparisonOriginal=false,comparisonSwitching=false;
    std::atomic<bool> sampleOriginal{false};
    std::unordered_map<const std::atomic<float>*,float> originalSampleOverrides;
    friend class ImpulseWorker;
    std::unique_ptr<juce::Thread> impulseWorker;
    void rebuildImpulse();
    void startImpulseWorker();
    juce::CriticalSection impulseSourceLock;
    juce::CriticalSection impulsePreparationLock;
    std::atomic<unsigned> impulseRequest{0},impulseCompleted{0};
    std::atomic<bool> irBusy{false};
    std::array<std::atomic<float>,512> displayedImpulse{};
    std::atomic<double> displayedBpm{120};
    studio::Compressor studioCompressor;
    studio::Delay studioDelay;studio::DelayRepeatShaper repeatShaper;infinity::SaturationLevelMatch saturationLevelMatch;
    studio::Rhythm rhythm;
    mutable juce::SpinLock gateShapeLock;std::array<studio::EditableCurve,12> storedGateShapes{},audioGateShapes{};std::atomic<int> gateEditingSlot{0};std::atomic<bool> gateShapeTransfer{false};
    std::atomic<int> displayedGateStep{0};
    juce::AudioBuffer<float> sidechainHigh;
    std::array<std::atomic<float>,3> compLevels{},compReduction{};
    infinity::PackedStereoScope scopeStereo;
    std::atomic<unsigned> scopeWrite{0};
    std::atomic<float> displayedSamplePosition{-1};
    juce::SmoothedValue<float> echoWet,irLevel,studioCompWet,reverbDryGain;
    std::unique_ptr<PresetLibrary> library;
    infinity::TruePeakSafety outputSafetyLimiter;
    juce::dsp::Oversampling<float> oversampling{2,2,juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,true,true};
    std::unique_ptr<juce::dsp::Oversampling<float>> economyOversampling;
    bool diagnosticNativeEdges=false;
    bool diagnosticRawTriangleSlope=true;
    bool diagnosticRawTriangleVector=true;
    bool diagnosticPreparedNativeEdge=true;
    bool diagnosticAdjacentNativeEdge=true;
    bool diagnosticCompactMip=false;
    bool diagnosticCompactVector=true;
    bool diagnosticCompactWide=true;
    bool diagnosticCompactMixed=true;
    bool diagnosticNoteDependencies=true;
    bool diagnosticAttackDependency=true;
    bool diagnosticGuardedLegacyLod=false;
    bool diagnosticLegacyDependencies=false;
    bool diagnosticCountLegacyDependencies=false;
    std::array<uint64_t,4> diagnosticLegacyDependenciesCalls{};
    bool diagnosticCountLegacyLod=false;
    std::array<uint64_t,5> diagnosticLegacyLodCalls{};
    const float* preparedCompactMip=nullptr;
    bool diagnosticCircuitOnset=true;
    int diagnosticRenderRate=processingOversampling;
    bool diagnosticFigBugBasic=true;
    uint64_t figBugTapSamples=0;
    std::array<uint64_t,2> figBugTapSamplesByOscillator{};
    std::array<infinity::UnisonRateRamp,2> figBugRateRamps;
    int renderOversampling=processingOversampling;
    juce::dsp::Oversampling<float>& activeOversampler() noexcept {return economyOversampling?*economyOversampling:oversampling;}
    juce::MidiBuffer highRateMidi;
    int maximumHostBlock=512;
    void renderBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&);
    infinity::Wavetable wavetable;
    std::shared_ptr<const infinity::Wavetable> displayWavetable;
    struct TableRenderState {
        std::shared_ptr<const infinity::Wavetable> table;
        std::shared_ptr<const infinity::CustomTableQuality> quality;
    };
    TableRenderState writerRenderTable; // Non-audio; serialized by sampleLock.
    void publishRenderTable(std::shared_ptr<const infinity::Wavetable>,
                            std::shared_ptr<const infinity::CustomTableQuality>&,
                            bool samplesChanged=false);
    uint64_t tableRevision=0;
    void modifyTable(const std::function<bool(infinity::Wavetable&)>&);
    void installOscillatorATable(const infinity::Wavetable&);
    std::atomic<bool> studioSignalFlow{true};
    std::atomic<bool> refinedSound{true};
    std::atomic<bool> circuitVoicing{true};
    std::atomic<bool> expressionRevision{true};
    infinity::FilterLevelMatch filterLevelMatch;
    infinity::LowWeight lowWeight;
    juce::SmoothedValue<float> coreDrive,inputDriveSmoothing;
    std::array<std::atomic<bool>,9> fxCompare{};
    std::array<infinity::EffectLevelMatch,9> fxComparisons;
    std::array<double,9> fxInputEnergy{};
    void beginEffect(int,const juce::AudioBuffer<float>&);
    bool levelMatchActive=false;double levelMatchEnergy=0,levelMatchReference=0,levelMatchGain=1;int levelMatchSamples=0;
    studio::Distortion distortion;
    juce::MidiBuffer inputMidi,receivedMidi,arpeggiatedMidi;
    infinity::trancearp::Engine tranceArp;
    juce::dsp::Convolution convolver;
    juce::AudioBuffer<float> convolutionDry;
    juce::SmoothedValue<float> convolutionWet;
    bool convolutionHasHistory=false;
    juce::MemoryBlock impulseBytes;
    struct PreparedImpulse {juce::AudioBuffer<float> audio;double sampleRate=44100;};
    infinity::LatestMoveMailbox<PreparedImpulse> impulseMailbox;
    juce::Result queueImpulse(const juce::MemoryBlock&);
    struct EqState { float z1=0.0f,z2=0.0f; };
    std::array<std::array<std::array<EqState,4>,7>,2> eqState{};
    struct EqCoefficientCache {
        double sampleRate = 0.0;
        float frequency = 0.0f, q = 0.0f, gain = 0.0f;
        int mode = -1, stages = 0;
        std::array<std::array<float, 5>, 4> coefficients{};
    };
    std::array<EqCoefficientCache, 7> eqCoefficientCache{};
    std::array<std::array<std::atomic<float>*,3>,7> eqParameters{};
    std::array<std::atomic<float>*,7> eqTypes{},eqSlopes{};
    std::array<std::atomic<float>*,16> gateParameters{};
    std::atomic<float> outputPeak{0.0f};
    std::array<std::atomic<float>,2> outputChannelPeaks{};
    uint32_t freeNoiseState=0x57a3c9e1u;float freeNoiseMemory=0;
    struct WaveformOverview {std::array<float,8192> low{},high{};};
    struct Sample {
        std::shared_ptr<juce::AudioBuffer<float>> audio=std::make_shared<juce::AudioBuffer<float>>();
        double sampleRate = 0;
        int embeddedRoot=-1;
        SampleView view;
        std::shared_ptr<const WaveformOverview> overview;
    };
    static juce::Result decodeSample(const juce::MemoryBlock&, Sample&,bool keepStereo=false);
    Sample choirAh, choirOoh, importedSample;
    std::array<Sample,16> extraSamples;
    std::array<Sample,factorySampleZones.size()> factorySamples;
    struct MappedAsset {Sample sample;std::shared_ptr<const juce::MemoryBlock> bytes;};
    struct SampleArchive {
        juce::MemoryBlock wave;
        std::vector<std::shared_ptr<const juce::MemoryBlock>> mappedWaves;
        std::vector<infinity::samplemap::Region> regions;
    };
    static std::shared_ptr<const SampleArchive> makeSampleArchive(juce::MemoryBlock,
        const std::vector<MappedAsset>&,const std::vector<infinity::samplemap::Region>&);
    std::vector<MappedAsset> importedAssets;
    std::vector<infinity::samplemap::Region> importedRegions;
    juce::Result readSampleMap(const juce::File&,std::vector<MappedAsset>&,std::vector<infinity::samplemap::Region>&);
    juce::Result readFactorySampleMap(const juce::String&,std::vector<MappedAsset>&,std::vector<infinity::samplemap::Region>&);
    juce::Result restoreSampleMap(const juce::XmlElement&,std::vector<MappedAsset>&,std::vector<infinity::samplemap::Region>&);
    static void saveSampleMap(juce::XmlElement&,const SampleArchive&);
    using Voice = infinity::InfinityHotVoice;
    void updateSampleVoice(Voice&);
    int factoryZoneForSource(int source,int note,float velocity,
                             const std::vector<infinity::samplemap::Region>* regions=nullptr)const;
    int rootForSource(int source,int zone,int importedRoot)const;
    const Sample& sampleForSource(int source,int zone=-1) const {
        if(userSample(source)&&!importedRegions.empty()){const int selected=zone>=0?zone:juce::jmax(0,infinity::samplemap::select(importedRegions,60,.7f));if(selected<int(importedRegions.size()))return importedAssets[size_t(importedRegions[size_t(selected)].asset)].sample;}
        if(source>=21){const int selected=zone>=0?zone:factoryZoneForSource(source,60,.7f);if(selected>=0&&selected<int(factorySamples.size()))return factorySamples[size_t(selected)];}
        return source==1?choirAh:source==2?choirOoh:source>=5&&source<21?extraSamples[size_t(source-5)]:importedSample;
    }
    static bool userSample(int source) noexcept {return source==3||source==4;}
    std::shared_ptr<const SampleArchive> sampleArchive;
    // Project saves take only this lock. Audio never waits for serialization.
    juce::CriticalSection mediaSnapshotLock;
    mutable juce::SpinLock sampleLock;
    unsigned sampleRevision = 0; // Non-audio, protected by sampleLock.
    struct SampleRenderState {
        Sample imported;
        std::vector<MappedAsset> assets;
        std::vector<infinity::samplemap::Region> regions;
        unsigned revision=0;
    };
    struct MediaRenderState {
        std::shared_ptr<const SampleRenderState> sample;
        TableRenderState table;
    };
    std::shared_ptr<const SampleRenderState> writerSampleMedia;
    std::unique_ptr<infinity::RealtimeMediaMailbox<MediaRenderState>> mediaMailbox;
    const MediaRenderState* renderMedia=nullptr; // Audio thread exclusively.
    void publishMediaSnapshot(bool samplesChanged);
    const Sample& audioSampleForSource(int source,int zone=-1) const {
        const auto& media=*renderMedia->sample;
        if(userSample(source)&&!media.regions.empty()){
            const int selected=zone>=0?zone:juce::jmax(0,infinity::samplemap::select(media.regions,60,.7f));
            if(selected<int(media.regions.size()))return media.assets[size_t(media.regions[size_t(selected)].asset)].sample;
        }
        if(source>=21){const int selected=zone>=0?zone:factoryZoneForSource(source,60,.7f,&media.regions);
            if(selected>=0&&selected<int(factorySamples.size()))return factorySamples[size_t(selected)];}
        return source==1?choirAh:source==2?choirOoh:source>=5&&source<21?extraSamples[size_t(source-5)]:media.imported;
    }
    juce::SmoothedValue<float> airCutoffSmoothing,airFilterMix,pinkNoiseMix;
    juce::SmoothedValue<double,juce::ValueSmoothingTypes::Multiplicative> sampleTuneRatio;
    std::array<float,4> pinkNoisePoles{};
    // Resident experimental phase cache; never allocated in renderBlock.
    infinity::experiments::SparseOscWork<24> sparseOscWork;
    std::atomic<int> candidate13Probe{0};
    uint64_t candidate13StackFrames=0,candidate13TapFrames=0;
    std::atomic<bool> useSparseUnison{true}; // diagnostic candidate only; native parity and timing gates required
    std::array<Voice,24> voices{};
    std::array<infinity::InfinitySampleVoice,24> sampleVoiceState{};
    std::atomic<bool> sharedUnisonReads{true},adaptiveReleaseBudget{false};
#if defined(__x86_64__) || defined(_M_X64)
    infinity::postsoa::Bank postVoiceBank;
#endif
    std::unique_ptr<std::array<std::array<infinity::CharacterFilter,2>,24>> characterFilters=std::make_unique<std::array<std::array<infinity::CharacterFilter,2>,24>>();
    std::atomic<float> displayedFilterCutoff{8000},displayedFilterResonance{.12f},displayedFilterVowel{0},displayedFilterMorph{0};
    std::array<juce::SmoothedValue<float>,10> liveGains;
    std::array<juce::SmoothedValue<float>,2> tableScanSmoothing;bool tableScanPrimed=false;
    std::array<infinity::UnisonRateRamp,2> unisonRateRamps;
    std::array<infinity::UnisonTargetCache,2> unisonTargetCaches;
    infinity::StackGeometryBank unisonGeometry;
    juce::SmoothedValue<float> globalDetuneSmoothing;
    bool detunePrimed=false;
    std::array<juce::SmoothedValue<float>,10> analogueDetails;
    std::array<juce::SmoothedValue<float>,5> sourcePans;AnalogueDrift boardDrift;
    std::atomic<bool> resetVoicesRequested{false};
    std::array<std::atomic<float>,16> arpNoteGates{};
    void retireVoice(Voice&);
    std::array<std::atomic<float>*,4> macroValues{};
    std::array<std::array<std::atomic<float>*,3>,8> macroRoutes{}, macroDepths{};
    std::array<std::array<std::atomic<float>*,3>,4> dynamicPolarities{};
    std::array<std::array<std::atomic<float>*,17>,3> designerPoints{};
    std::array<std::array<std::atomic<float>*,4>,3> designerControls{};
    std::array<std::atomic<float>*,3> designerEnabled{};
    std::array<double,3> designerPhase{},designerAge{};
    std::array<float,3> designerMemory{};
    std::array<std::array<std::atomic<float>*,10>,3> designerAdvanced{};
    std::array<std::atomic<float>*,3> designerCurveEnabled{},designerCurveCount{},designerBendRange{};
    std::array<std::array<std::atomic<float>*,3>,16> arpStepParameters{};
    std::array<std::atomic<float>*,4> freeMacroParameters{};
    std::array<std::array<std::atomic<float>*,33>,3> designerX{},designerY{},designerBend{};
    std::array<std::atomic<float>,3> displayedLfoPhase{};
    double sr=44100, lfoPhase=0, hostChunkSeconds=0; uint64_t clock=0;
    juce::dsp::Chorus<float> chorus, flanger;
    studio::DimensionChorus dimensionChorus;juce::SmoothedValue<float> oscillatorMeltAmount;
    juce::dsp::Phaser<float> phaser;
    bool flangerActive=false, phaserActive=false;
    juce::Reverb reverb;
    juce::dsp::LinkwitzRileyFilter<float> crossoverLow, crossoverHigh, alignLow;
    std::array<juce::dsp::Compressor<float>,3> bandCompressors;
    juce::SmoothedValue<float> delaySamples, delayWet, bandMix;
    float delayToneL=0,delayToneR=0;
    double delayBpm=120;
    float midiBendPosition=0,previousOutputGain=.65f;
    juce::SmoothedValue<float> pitchBend, analogueAmount, analogueCutoff, analogueResonance,analogueLabRange,labMakeup,labVoiceStereo;
    juce::SmoothedValue<float> signatureAmount,bodyDensityAmount;
    infinity::SignatureCoefficients signatureCoefficients;
    juce::dsp::DelayLine<float,juce::dsp::DelayLineInterpolationTypes::Linear> delayL{192000},delayR{192000};
    struct HeldNote { uint64_t order=0; float velocity=0.0f; };
    std::array<HeldNote,16*128> heldNotes{};
    std::array<bool,16> sustainPedal{};
    std::array<bool,16*128> pedalHeld{};
    uint64_t noteOrder=0;
    bool monoGlideValid=false;
    double monoGlidePitch=0,monoGlideIdle=0;
    int monoGlideChannel=1,monoGlideSource=0;
    int voiceMode=0;
    void selectMonoNote(int source,int root,bool retrigger);
    void noteOn(int,float,int,int,int); void noteOff(int,int);
    struct FlexibleTarget {juce::String id,name;juce::RangedAudioParameter* parameter=nullptr;std::atomic<float>* raw=nullptr;std::atomic<float>* suiteOffset=nullptr;};
    std::vector<FlexibleTarget> flexibleTargetList;std::array<std::atomic<int>,176> flexibleRoute;std::atomic<bool> flexibleAssigned{false},flexibleActive{false};
    // Stable pointer lookup, allocated once off the audio thread. Only active
    // routes for this parameter are walked, in the original clamp order.
    std::unordered_map<const std::atomic<float>*,std::unique_ptr<std::atomic<int>>> flexibleHeads;
    std::array<std::atomic<int>,176> flexibleNext{};
    std::array<std::atomic<int>*,176> changedFlexibleHeads{};int changedFlexibleCount=0;
    struct FlexibleValue {std::atomic<int> target{-1};std::atomic<float> offset{0};};std::array<FlexibleValue,176> flexibleValue{};
    std::array<std::atomic<float>*,176> changedSuiteOffsets{};int changedSuiteCount=0;
    std::array<std::atomic<float>*,176> flexibleDepth{}, flexiblePolarity{};
    std::atomic<float> gateViewPhase{0};std::array<std::array<std::atomic<float>*,33>,3> gateCurveParameters{};
    std::array<std::array<std::atomic<float>*,9>,2> wetEQParameters{};
    std::array<std::atomic<float>*,9> fxOutputParameters{};
    studio::WetEQ delayWetEQ,reverbWetEQ;studio::SmoothFlanger smoothFlanger;juce::AudioBuffer<float> workflowDry;
    std::array<juce::SmoothedValue<float>,9> fxGain;std::array<std::atomic<float>,9> fxPeak;std::array<std::atomic<bool>,9> fxClip;
    static constexpr uint64_t defaultFxOrderBits=0x271654038ULL;
    std::atomic<uint64_t> presetFxOrderBits{defaultFxOrderBits};uint64_t appliedPresetFxOrder=defaultFxOrderBits;
    std::atomic<int> presetFxMask{-1},presetFxCollapsed{0};juce::SmoothedValue<float> presetFxTransition;
    std::array<std::array<std::array<std::atomic<float>,512>,2>,9> effectScopeRing{};
    std::array<std::atomic<unsigned>,9> effectScopeHead{};std::array<std::atomic<int>,9> effectScopeViewers{};std::atomic<float> displayedImpulseSeconds{0};
    void restorePresetFxLayout(const juce::XmlElement&);
    void initialiseWorkflow();void prepareWorkflow(double);void updateFlexibleRoutes();void restoreFlexibleRoutes();void clearFlexibleRoutes();void configureWetEQ();void finishEffect(int,juce::AudioBuffer<float>&,bool);
    float param(const char* id) const {return readParameter(state.getRawParameterValue(id));}
    float readParameter(const std::atomic<float>* raw) const {
        if(sampleOriginal.load(std::memory_order_relaxed)){const auto found=originalSampleOverrides.find(raw);return found!=originalSampleOverrides.end()?found->second:raw->load();}
        float value=raw->load();if(!flexibleActive.load(std::memory_order_relaxed))return value;
        const auto found=flexibleHeads.find(raw);if(found==flexibleHeads.end())return value;
        int route=found->second->load(std::memory_order_relaxed);
        for(int visited=0;route>=0&&route<176&&visited<176;++visited){
            const auto& v=flexibleValue[size_t(route)];const int index=v.target.load(std::memory_order_relaxed);
            if(index>=0){const auto& t=flexibleTargetList[size_t(index)];if(t.raw==raw){
                if(t.suiteOffset)return t.parameter->convertFrom0to1(juce::jlimit(0.f,1.f,t.parameter->convertTo0to1(value)+t.suiteOffset->load(std::memory_order_relaxed)));
                const float offset=v.offset.load(std::memory_order_relaxed);if(offset!=0){
                    if(t.id=="gain")value=infinity::mastergain::flexible(value,offset,infinity::mastergain::extension(raw->load()));
                    else value=t.parameter->convertFrom0to1(juce::jlimit(0.f,1.f,t.parameter->convertTo0to1(value)+offset));
                }
            }}route=flexibleNext[size_t(route)].load(std::memory_order_relaxed);
        }return value;
    }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpaceInfinityProcessor)
};



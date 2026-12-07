#pragma once
#include <JuceHeader.h>
class SpaceInfinityProcessor;
// The owner's actual SpaceStack implementation, isolated behind a native facade.
class SpaceStackFx {
public:
    static void appendParameters(juce::AudioProcessorValueTreeState::ParameterLayout&);
    static std::unique_ptr<juce::LookAndFeel_V4> createHardwareSkin();
    static juce::Font hardwareFont(float height,float tracking=.085f,bool bold=false);
    static void paintHardwarePanel(juce::Graphics&,juce::Rectangle<float>);
    static void paintHardwareDisplay(juce::Graphics&,juce::Rectangle<float>);
    static void paintHardwareTexture(juce::Graphics&,juce::Rectangle<float>,float);
    static void paintHardwareCarbon(juce::Graphics&,juce::Rectangle<float>);
    explicit SpaceStackFx(juce::AudioProcessorValueTreeState&);
    ~SpaceStackFx();
    void prepare(double,int);
    void beginBlock(juce::AudioPlayHead*);
    void process(juce::AudioBuffer<float>&,const juce::AudioBuffer<float>&,juce::MidiBuffer&,int);
    bool hasContent() const noexcept;
    int latency() const noexcept;
    double tail() const noexcept;
    int parameterCount() const;
    void reset();
    void save(juce::MemoryBlock&);
    bool restore(const juce::MemoryBlock&);
    std::unique_ptr<juce::Component> createView(juce::Component* existingEffects=nullptr, std::function<void()> addMultiband={}, std::function<bool()> foldExisting={}, std::function<void(bool)> setFoldExisting={});
    void setModulationHost(SpaceInfinityProcessor*);
    std::atomic<float>* modulationOffset(const juce::String&);
    bool modulationTargetAvailable(const juce::String&) const;
    std::function<void()> onStructureChange;
    void addEffect(int type,int duplicateSlot=-1);
    void moveEffect(int slot,int position);
    void removeEffect(int slot);
    std::vector<std::pair<int,int>> order() const;
    bool loadFactory(int);
    juce::StringArray effectNames() const;
    juce::Result verifyDirectSource(juce::String& details);
    juce::Result exportVisualFrames(const juce::File&,const juce::File& referenceStates={});
private:
    struct Impl;std::unique_ptr<Impl> impl;
};

#pragma once
#include <JuceHeader.h>
// The owner's actual SpaceStack implementation, isolated behind a native facade.
class SpaceStackFx {
public:
    static void appendParameters(juce::AudioProcessorValueTreeState::ParameterLayout&);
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
    std::unique_ptr<juce::Component> createView();
    std::function<void()> onStructureChange;
    void addEffect(int type,int duplicateSlot=-1);
    void moveEffect(int slot,int position);
    void removeEffect(int slot);
    std::vector<std::pair<int,int>> order() const;
    bool loadFactory(int);
    juce::StringArray effectNames() const;
    juce::Result verifyDirectSource(juce::String& details);
private:
    struct Impl;std::unique_ptr<Impl> impl;
};

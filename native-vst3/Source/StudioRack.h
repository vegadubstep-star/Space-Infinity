#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

class SpaceInfinityProcessor;

class StudioRack final:public juce::Component {
public:
    explicit StudioRack(SpaceInfinityProcessor&);
    void resized()override;

private:
    std::unique_ptr<juce::Component> rack;
};

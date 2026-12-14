#include "StudioRack.h"
#include "PluginProcessor.h"
#include "SpaceStackFx.h"

StudioRack::StudioRack(SpaceInfinityProcessor& processor):rack(processor.suiteFx().createView()){
    addAndMakeVisible(*rack);
    setName("Main FX rack");
}

void StudioRack::resized(){
    rack->setBounds(getLocalBounds());
}

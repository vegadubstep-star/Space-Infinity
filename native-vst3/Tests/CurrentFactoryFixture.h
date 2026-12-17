#pragma once
#include "../Source/PluginProcessor.h"
#include <stdexcept>
namespace currentfactoryfixture {
inline juce::File root(){return juce::File(juce::String(SPACE_INFINITY_TEST_PRESET_ROOT));}
inline void install(SpaceInfinityProcessor& p){
    int imported=0;auto r=p.presetBank().importBank(root().getChildFile("Space-Infinity-Factory-Batch.zip"),imported,nullptr,true);
    if(r.failed()||imported!=119)throw std::runtime_error(("Current factory fixture: "+r.getErrorMessage()+"; imported "+juce::String(imported)).toStdString());
}
}

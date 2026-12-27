#pragma once
#include "PluginProcessor.h"
#include <cmath>
// The colour reflects the actual assigned primary cutoff destination, not the
// label, current macro position, filter 2, or inactive zero-depth route.
inline bool mainCutoffMacroAssigned(SpaceInfinityProcessor& p,int knob){
    if(knob<0||knob>=7)return false;
    auto val=[&](const juce::String& key){const auto* a=p.state.getRawParameterValue(key);return a?a->load():0.f;};
    if(knob<3)for(int slot=0;slot<3;++slot)
        if(int(val(p.macroRouteId(knob,slot,false)))==1&&std::abs(val(p.macroRouteId(knob,slot,true)))>1.e-6f)return true;
    const int source=knob<3?knob+6:knob==6?10:knob-3;
    const int cutoff=p.flexibleTargetIndex("cutoff");
    if(cutoff<0)return false;
    for(int slot=0;slot<16;++slot)
        if(p.flexibleSourceTarget(source,slot)==cutoff&&std::abs(val(p.flexibleDepthId(source,slot)))>1.e-6f)return true;
    return false;
}

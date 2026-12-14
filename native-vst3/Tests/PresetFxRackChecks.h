#pragma once
#include "SectionPreviews.h"

#include <stdexcept>
namespace presetrackchecks {
inline void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
inline void put(SpaceInfinityProcessor& p,const char* id,float v){auto* param=p.state.getParameter(id);require(param!=nullptr,"missing FX parameter");param->setValueNotifyingHost(param->convertTo0to1(v));}
inline std::vector<float> render(SpaceInfinityProcessor& p){
    p.prepareToPlay(48000,128);std::vector<float> result;
    for(int n=0;n<240;++n){juce::AudioBuffer<float> audio(2,128);juce::MidiBuffer midi;if(!n)for(int note:{48,55,60})midi.addEvent(juce::MidiMessage::noteOn(1,note,.85f),0);if(n==120)midi.addEvent(juce::MidiMessage::allNotesOff(1),0);p.processBlock(audio,midi);for(int i=0;i<128;++i){require(std::isfinite(audio.getSample(0,i)),"reordered rack produced non-finite audio");result.push_back(audio.getSample(0,i));}}
    return result;
}
inline int run(const juce::File& captures){try{
    const auto temporary=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Preset-Fx-Rack",{});
    struct Cleanup {juce::File path;~Cleanup(){path.deleteRecursively();}} cleanup{temporary};
    auto p=std::make_unique<SpaceInfinityProcessor>(temporary,true);p->loadPreset(0);
    require(p->presetFxOrder()==SpaceInfinityProcessor::defaultPresetFxOrder,"old preset order changed");
    for(int i=0;i<9;++i)p->setPresetEffectPresent(i,false);
    require(p->presetFxPresence()==0,"removed effect remains present");
    p->setPresetEffectPresent(8,true);p->setPresetEffectPresent(7,true);put(*p,"gain",.08f);put(*p,"distDrive",.55f);put(*p,"distMix",1);put(*p,"distInput",15);put(*p,"reverb",.6f);put(*p,"reverbSize",.8f);
    put(*p,"engineMode",1);put(*p,"osc1PhaseReset",1);put(*p,"osc1Rand",0);put(*p,"osc2Enabled",0);put(*p,"osc1Unison",1);put(*p,"noiseLevel",0);put(*p,"analogueLabEnabled",0);
    const auto measure=[&]{juce::MemoryBlock state;p->getStateInformation(state);auto fresh=std::make_unique<SpaceInfinityProcessor>(temporary,true);fresh->setStateInformation(state.getData(),int(state.getSize()));return render(*fresh);};
    const auto before=measure(),repeatRender=measure();require(before==repeatRender,"routing fixture is not deterministic");p->movePresetEffect(7,-1);const auto order=p->presetFxOrder();require(order[0]==7,"reorder skipped wrong visible module");const auto after=measure();double difference=0;for(size_t i=0;i<before.size();++i)difference+=std::abs(before[i]-after[i]);require(difference>1,"reordering is cosmetic: audio path did not change");
    p->collapsePresetEffect(7,true);juce::MemoryBlock saved;p->getStateInformation(saved);p->loadPreset(0);p->setStateInformation(saved.getData(),int(saved.getSize()));
    require(p->presetFxOrder()==order&&p->presetFxPresence()==((1<<7)|(1<<8))&&p->presetEffectCollapsed(7),"rack layout did not recall");
    auto xml=juce::AudioProcessor::getXmlFromBinary(saved.getData(),int(saved.getSize()));xml->setAttribute("presetFxOrder","8,8,0,4,5,6,1,7,2");juce::MemoryBlock corrupt;juce::AudioProcessor::copyXmlToBinary(*xml,corrupt);p->setStateInformation(corrupt.getData(),int(corrupt.getSize()));require(p->presetFxOrder()==SpaceInfinityProcessor::defaultPresetFxOrder,"invalid routing was not rejected");
    p->loadPreset(0);
    for(int i:{1,4,7})p->setPresetEffectPresent(i,true);
    auto& modern=p->suiteFx();
    for(int type:{9,10,1,12})modern.addEffect(type);
    auto modules=modern.order();
    require(modules.size()==4&&modules.front().second==9,"modern rack did not add its delay");
    modern.moveEffect(modules[1].first,0);
    modules=modern.order();
    require(modules.front().second==10&&modules[1].second==9,"modern rack reorder did not move reverb before delay");
    modern.removeEffect(modules.back().first);
    require(modern.order().size()==3,"modern rack did not remove flanger");
    const auto layout=modern.order();
    juce::MemoryBlock modernState;p->getStateInformation(modernState);p->loadPreset(0);
    p->setStateInformation(modernState.getData(),int(modernState.getSize()));
    require(modern.order()==layout,"modern rack module order did not recall");
    auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());
    StudioRack rack(*p);rack.setLookAndFeel(&editor->getLookAndFeel());rack.setSize(1040,900);rack.setVisible(true);
    sectionpreviews::settle();
    require(sectionpreviews::named(rack,"SpaceStack native effects suite")!=nullptr,"modern FX rack missing");
    require(sectionpreviews::named(rack,"FX detail view")==nullptr,"legacy preset effects are still in the FX page");
    const auto noOldTabs=[&](auto&& self,juce::Component& component)->bool{if(auto* button=dynamic_cast<juce::Button*>(&component))if(button->getButtonText()=="EXTRA FX"||button->getButtonText()=="PRESET FX")return false;for(auto* child:component.getChildren())if(!self(self,*child))return false;return true;};require(noOldTabs(noOldTabs,rack),"duplicate standard/advanced FX tabs remain");
    if(captures!=juce::File{}){
        captures.createDirectory();
        require(sectionpreviews::capture(rack,captures,"Modern_Effects_Rack",1),"could not save FX capture");
    }
    rack.setLookAndFeel(nullptr);
    std::cout<<"Legacy project DSP recall and modern rack add, remove, reorder and recall passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Preset FX rack: "<<e.what()<<'\n';return 136;}}
}

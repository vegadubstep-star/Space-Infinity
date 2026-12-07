#pragma once
#include "SectionPreviews.h"
#include "../Source/StudioFxDisplays.h"
#include <stdexcept>
namespace presetrackchecks {
inline void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
inline void put(SpaceInfinityProcessor& p,const char* id,float v){auto* param=p.state.getParameter(id);require(param!=nullptr,"missing FX parameter");param->setValueNotifyingHost(param->convertTo0to1(v));}
inline bool putEnabled(SpaceInfinityProcessor& p,int stage){constexpr const char* ids[]{"compEnabled","delayEnabled","convolverEnabled","gateEnabled","chorusEnabled","flangerEnabled","phaserEnabled","reverbEnabled","distEnabled"};return p.state.getRawParameterValue(ids[stage])->load()>.5f;}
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
    p->loadPreset(0);for(int i=0;i<9;++i)p->setPresetEffectPresent(i,true);put(*p,"gain",.04f);put(*p,"gateDepth",0);put(*p,"release",1);put(*p,"echoMode",2);put(*p,"irPreset",2);put(*p,"flanger",.35f);put(*p,"chorus",.4f);
    auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());StudioRack rack(*p);rack.setLookAndFeel(&editor->getLookAndFeel());rack.setSize(1040,900);rack.setVisible(true);sectionpreviews::settle();
    {auto* target=dynamic_cast<juce::DragAndDropTarget*>(rack.module(1));require(target,"rack module has no reorder drop target");juce::DragAndDropTarget::SourceDetails drag{juce::var("INFINITY:PRESET-FX:7"),nullptr,{10,10}};require(target->isInterestedInDragSource(drag),"rack rejects its own drag handle");target->itemDropped(drag);const auto reordered=p->presetFxOrder();require(std::find(reordered.begin(),reordered.end(),7)<std::find(reordered.begin(),reordered.end(),1),"drag reorder did not move reverb before delay");}
    for(auto entry:std::array<std::pair<int,const char*>,5>{{{1,"Repeat timing display"},{7,"Reverb decay display"},{2,"Convolver impulse display"},{4,"Chorus modulation display"},{5,"Flanger modulation display"}}}){
        auto* slot=rack.module(entry.first);auto* graph=sectionpreviews::named(*slot,entry.second);require(graph&&graph->isVisible(),"quick view hides its visualiser");
        if(entry.first==4||entry.first==5){p->watchEffectScope(entry.first,true);render(*p);p->watchEffectScope(entry.first,false);const auto trace=p->effectStereoScope(entry.first);float peak=0;for(auto& ch:trace)for(float v:ch)peak=std::max(peak,std::abs(v));require(peak>1.e-6f,"stereo display has no real stage audio");}
        sectionpreviews::settle();const auto image=slot->createComponentSnapshot(slot->getLocalBounds());require(image.isValid(),"effect capture failed");
        if(captures!=juce::File{}){captures.createDirectory();require(sectionpreviews::capture(*slot,captures,juce::String(entry.second).replaceCharacter(' ','_'),1.5f),"could not save FX capture");}
        auto* fold=dynamic_cast<juce::Button*>(sectionpreviews::named(*slot,"Minimise effect"));require(fold,"missing fold control");const int expanded=slot->getHeight();fold->onClick();require(slot->getHeight()==30&&slot->getHeight()<expanded&&putEnabled(*p,entry.first),"folding bypassed effect or failed to minimise");fold->onClick();
        auto* remove=dynamic_cast<juce::Button*>(sectionpreviews::named(*slot,"Remove effect"));remove->onClick();require(!slot->isVisible()&&!(p->presetFxPresence()&(1<<entry.first)),"remove did not hide/bypass effect");p->setPresetEffectPresent(entry.first,true);rack.resized();require(slot->isVisible(),"adding did not restore effect");
    }
    auto* delay=rack.module(1);auto* repeat=sectionpreviews::named(*delay,"Repeat timing display");const auto first=repeat->createComponentSnapshot(repeat->getLocalBounds());put(*p,"delayFeedback",.8f);const auto changed=repeat->createComponentSnapshot(repeat->getLocalBounds());bool changedPixel=false;for(int y=0;y<first.getHeight()&&!changedPixel;++y)for(int x=0;x<first.getWidth();++x)if(first.getPixelAt(x,y)!=changed.getPixelAt(x,y)){changedPixel=true;break;}require(changedPixel,"feedback changes do not update repeat display");
    // Drag the real first-repeat handles, independently, including link release.
    auto* dots=dynamic_cast<studiofx::DelayDisplay*>(repeat);require(dots,"delay dots have no timing editor");
    const auto mouse=[&](juce::Point<float> at,juce::Point<float> start,juce::ModifierKeys mods){const auto now=juce::Time::getCurrentTime();return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),at,mods,1,0,0,0,0,dots,dots,now,start,now,1,at!=start);};
    put(*p,"echoMode",1);put(*p,"echoLink",0);put(*p,"echoSyncL",0);put(*p,"echoSyncR",0);put(*p,"echoOffsetL",1);put(*p,"echoOffsetR",1);put(*p,"echoTimeL",.22f);put(*p,"echoTimeR",.37f);
    for(int channel=0;channel<2;++channel){const float untouched=p->state.getRawParameterValue(channel?"echoTimeL":"echoTimeR")->load();auto at=dots->tapPosition(channel);const juce::ModifierKeys mods(juce::ModifierKeys::leftButtonModifier);dots->mouseDown(mouse(at,at,mods));dots->mouseDrag(mouse(at.translated(13,0),at,mods));dots->mouseUp(mouse(at.translated(13,0),at,mods));require(std::abs(p->state.getRawParameterValue(channel?"echoTimeL":"echoTimeR")->load()-untouched)<1e-6f,"dragging one dot changes the other channel");require(p->state.getRawParameterValue(channel?"echoTimeR":"echoTimeL")->load()>(channel?.37f:.22f),"repeat-dot drag does not change timing");}
    put(*p,"echoLink",1);put(*p,"echoSyncL",4);auto at=dots->tapPosition(1);const juce::ModifierKeys mods(juce::ModifierKeys::leftButtonModifier);dots->mouseDown(mouse(at,at,mods));dots->mouseDrag(mouse(at.translated(20,0),at,mods));dots->mouseUp(mouse(at.translated(20,0),at,mods));require(p->state.getRawParameterValue("echoLink")->load()<.5f&&p->state.getRawParameterValue("echoSyncR")->load()>.5f,"synced right dot does not release link/snap to beats");
    juce::MemoryBlock times;p->getStateInformation(times);const auto rightSync=p->state.getRawParameterValue("echoSyncR")->load(),rightOffset=p->state.getRawParameterValue("echoOffsetR")->load();p->loadPreset(0);p->setStateInformation(times.getData(),int(times.getSize()));require(p->state.getRawParameterValue("echoSyncR")->load()==rightSync&&p->state.getRawParameterValue("echoOffsetR")->load()==rightOffset,"dot timing not saved/recalled");
    const auto noOldTabs=[&](auto&& self,juce::Component& component)->bool{if(auto* button=dynamic_cast<juce::Button*>(&component))if(button->getButtonText()=="EXTRA FX"||button->getButtonText()=="PRESET FX")return false;for(auto* child:component.getChildren())if(!self(self,*child))return false;return true;};require(noOldTabs(noOldTabs,rack),"duplicate standard/advanced FX tabs remain");
    const auto dryBefore=p->presetFxPresence();for(int i=0;i<9;++i)p->collapsePresetEffect(i,true);rack.resized();require(p->presetFxPresence()==dryBefore,"fold all changed the audio chain");if(captures!=juce::File{})sectionpreviews::capture(rack,captures,"Folded_Preset_Rack",1);
    rack.setLookAndFeel(nullptr);std::cout<<"Preset FX rack: audible order, validated recall, add/remove, fold without bypass, responsive graphs and actual chorus/flanger stage taps passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"Preset FX rack: "<<e.what()<<'\n';return 136;}}
}

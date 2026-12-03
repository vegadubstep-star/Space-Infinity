#pragma once
#include "../Source/PluginEditor.h"
#include "../Source/ExtendedPanel.h"
#include "../Source/StudioRack.h"
#include <iostream>
namespace sectionpreviews {
inline juce::Component* named(juce::Component& c,const juce::String& name){if(c.getName()==name)return &c;for(auto* child:c.getChildren())if(auto* match=named(*child,name))return match;return nullptr;}
inline void settle(){juce::Thread::sleep(60);juce::Timer::callPendingTimersSynchronously();}
inline bool capture(juce::Component& c,const juce::File& folder,const juce::String& name,float scale=1.5f){const auto file=folder.getChildFile(name+".png");file.deleteFile();auto stream=file.createOutputStream();return stream&&juce::PNGImageFormat{}.writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,scale),*stream);}
inline int render(const juce::File& folder){
    if(folder.createDirectory().failed())return 200;
    auto p=std::make_unique<SpaceInfinityProcessor>();p->loadPreset(0);
    const auto set=[&](const char* id,float value){auto* a=p->state.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(value));};
    set("attack",.05f);set("ampHold",.08f);set("ampDecay",.45f);set("ampSustain",.65f);set("release",.28f);set("filterAttack",.02f);set("filterHold",.04f);set("filterDecay",.35f);set("filterSustain",.3f);set("filterRelease",.35f);set("filterEnvAmount",2.4f);set("cutoff",2500);set("osc1Unison",7);set("osc2Unison",3);
    p->dropModulation("INFINITY:LFO:0","cutoff");p->prepareToPlay(48000,256);
    // Select demonstrated effect engines before constructing their control layouts.
    set("compMode",2);set("echoMode",2);
    auto editor=std::unique_ptr<juce::AudioProcessorEditor>(p->createEditor());editor->setSize(1280,760);editor->setVisible(true);
    const auto sound=[&]{juce::AudioBuffer<float> block(2,256);for(int n=0;n<120;++n){juce::MidiBuffer notes;if(n==0){notes.addEvent(juce::MidiMessage::allSoundOff(1),0);for(int key:{48,55,60})notes.addEvent(juce::MidiMessage::noteOn(1,key,.8f),1);}p->processBlock(block,notes);}settle();};
    sound();if(!capture(*editor,folder,"01_Main"))return 201;
    for(const auto& detail:std::array<std::pair<const char*,const char*>,5>{{{"Amp envelope editor","40_Amp_Envelope"},{"Filter envelope editor","41_Filter_Envelope"},{"LFO 1 editor","42_LFO_1"},{"LFO 2 editor","43_LFO_2"},{"Sub oscillator","44_Sub_Oscillator"}}})if(auto* c=named(*editor,detail.first))if(!capture(*c,folder,detail.second,2))return 202;
    const auto page=[&](const char* text,const char* file){for(auto* child:editor->getChildren())if(auto* button=dynamic_cast<juce::TextButton*>(child))if(button->getButtonText()==text){button->onClick();settle();return !file||!*file||capture(*editor,folder,file);}return false;};
    set("gain",.04f);set("compMode",2);set("echoMode",2);set("distEnabled",1);set("distFilterPosition",1);set("distDrive",.35f);set("chorusEnabled",1);set("delayEnabled",1);set("reverbEnabled",1);sound();
    if(!page("FX","02_FX_Overview"))return 203;
    for(auto* child:editor->getChildren())if(auto* b=dynamic_cast<juce::TextButton*>(child))if(b->getButtonText()=="OPEN 7-BAND EQ"){b->onClick();settle();if(auto* eq=named(*editor,"Seven-band EQ"))if(!capture(*eq,folder,"28_Seven_Band_EQ"))return 209;}
    if(!page("GATE","03_Gate"))return 203;
    StudioRack rack(*p);rack.setLookAndFeel(&editor->getLookAndFeel());rack.setSize(1000,2200);rack.setVisible(true);settle();
    const char* fx[]{"20_Compressor","21_Delay_and_Wet_EQ","22_Convolver","","23_Chorus","24_Flanger","25_Phaser","26_Reverb_and_Wet_EQ","27_Distortion"};
    for(int i=0;i<9;++i)if(i!=3)if(auto* c=rack.module(i))if(!capture(*c,folder,fx[i]))return 204;
    rack.setLookAndFeel(nullptr);
    ExtendedPanel engine(*p);engine.setLookAndFeel(&editor->getLookAndFeel());engine.setVisible(true);
    const int tabs[]{0,3,7,8};const char* names[]{"10_Engine_Expression","11_Engine_Wavetable","12_Engine_Analogue_Lab","13_Engine_Pitch"};
    for(int i=0;i<4;++i){engine.selectTab(tabs[i]);settle();if(!capture(engine,folder,names[i]))return 205;}engine.setLookAndFeel(nullptr);
    if(!page("MAIN",""))return 206;
    {UnisonPanel unison(*p,0);unison.setLookAndFeel(&editor->getLookAndFeel());if(!capture(unison,folder,"45_Unison_Settings",2))return 210;unison.setLookAndFeel(nullptr);}
    {EnvelopeContourPanel contours(*p);contours.setLookAndFeel(&editor->getLookAndFeel());if(!capture(contours,folder,"46_Envelope_Curves"))return 211;contours.setLookAndFeel(nullptr);}
    for(auto* child:editor->getChildren())if(auto* b=dynamic_cast<juce::TextButton*>(child))if(b->getButtonText()=="WARP"){b->onClick();settle();if(auto* warp=named(*editor,"Oscillator 1 warp settings"))if(!capture(*warp,folder,"47_Warp_Settings",2))return 212;break;}
    if(auto* host=dynamic_cast<PopupHost*>(editor.get()))host->dismissPopupsFor(nullptr);
    set("source",27);set("sampleLoop",1);set("sampleCloudMix",.25f);sound();if(!capture(*editor,folder,"05_Sampler_and_Granular"))return 207;
    set("sampleOscEnabled",1);set("osc2Enabled",1);sound();page("MAIN","");if(auto* c=named(*editor,"Granular blend controls"))if(c->isVisible())return 213;if(!capture(*editor,folder,"06_Sampler_with_Oscillator"))return 208;
    folder.getChildFile("README.txt").replaceWithText("SPACE INFINITY — section pictures\nActual native component captures, 2 December 2026.\nRestored local UI: silver controls, charcoal panels, cyan signals and reconstructed no-loop vector wordmark.\nThese are pictures of an unreleased working version, not a Windows installer.\n01–06: pages (no sequencer); 10–13: engine panels; 20–27: individual effects; 40–44: main-page details.\nPreset/dynamics values in these images are demonstration settings.\n");
    std::cout<<"Captured section pictures into "<<folder.getFullPathName()<<std::endl;return 0;
}
}

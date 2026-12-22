#pragma once
#include "../Source/PluginProcessor.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace warmEnsemble0928 {
inline int run(const juce::File& dir){
 try {
    auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("Infinity-Warm-Probe",{});
    struct Cleanup{juce::File path;~Cleanup(){path.deleteRecursively();}} cleanup{folder};
    folder.createDirectory();dir.createDirectory();
    auto p=std::make_unique<SpaceInfinityProcessor>(folder,false);
    auto set=[&](const char* id,float value){auto* q=p->state.getParameter(id);if(!q)throw std::runtime_error(id);q->setValueNotifyingHost(q->convertTo0to1(value));};
    auto measure=[&](int rate,int note,int shape,int count,int oscillators,int notes,float blend,int variant,float width=.9f,float detune=.75f,float random=0.f){
        p->loadPreset(0);p->suiteFx().reset();p->useWarmEnsembleVariantForTesting(variant);
        for(auto id:{"compEnabled","delayEnabled","chorusEnabled","reverbEnabled","convolverEnabled","eqEnabled","gateEnabled","pumpEnabled","distEnabled","flangerEnabled","phaserEnabled","noiseLevel","subEnabled","osc1Stack","osc2Stack","osc1Warp","osc2Warp","osc1Rand","osc2Rand","osc1WTSpread","osc2WTSpread","wavetableScan","osc2WTPos","pitchEnvAmount","lfodepth","soundLife","vibratoEnabled","lowWeight","bodyDensity","oscMelt","osc1DriftCents","osc2DriftCents","masterOctave","osc1Octave","osc2Octave","osc1Semitone","osc2Semitone","osc1Tune","osc2Tune","osc1Pan","osc2Pan","filterEnvAmount","filterVelocity","ampVelocity","presetTrim","presetReferenceGain","drive","filterInputDrive"})set(id,0);
        for(auto id:{"osc1Enabled","osc1PhaseReset","osc2PhaseReset","manualUnison","modernUnison","ensembleUnison","cleanVCO","ampTimed","padEnvelopeRange","declickEnabled"})set(id,1);
        set("osc2Enabled",oscillators==2?1:0);set("mix",oscillators==2?.5f:0.f);
        set("source",0);set("voiceMode",0);set("engineMode",0);set("signatureVoicing",.65f);
        set("wave",float(shape));set("osc2Wave",0); // Follow A: both oscillators use the same selected shape.
        set("osc1Unison",float(count));set("osc2Unison",float(count));
        for(auto id:{"osc1Detune","osc2Detune"})set(id,detune);
        for(auto id:{"osc1Width","osc2Width"})set(id,width);
        for(auto id:{"osc1Rand","osc2Rand"})set(id,random);
        for(auto id:{"osc1Blend","osc2Blend"})set(id,blend);
        for(auto id:{"osc1Range","osc2Range"})set(id,36.f);
        set("gain",.12f);set("attack",.025f);set("release",.65f);set("ampSustain",1);set("cutoff",12000);
        constexpr int block=256;p->prepareToPlay(rate,block);
        juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;midi.ensureSize(4096);
        const int frames=rate*(notes>1?3:2);
        const int intervals[]{0,3,7,10,12,15,19,22};
        const char* variantNames[]{"legacy","fixedphase","balanced","wide","balanced-phase","wide-phase","phase-only","body-side-gentle","body-side-wide","body-side-mid","opposite-B-side","pair-flat-B","pair-alternate-B"};
        auto file=dir.getChildFile(juce::String(variantNames[variant])+"-"+juce::String(rate)+"-"+juce::String(note)+"-"+juce::String(shape)+"-"+juce::String(count)+"-"+juce::String(oscillators)+"-"+juce::String(notes)+"-"+juce::String(int(blend*100))+"-"+juce::String(int(width*100))+"-"+juce::String(int(detune*100))+"-"+juce::String(int(random*100))+".wav");
        auto stream=file.createOutputStream();juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(format.createWriterFor(stream.get(),rate,2,24,{},0));if(writer)stream.release();}
        if(!writer)throw std::runtime_error("warm probe writer");
        for(int start=0;start<frames;start+=block){
            midi.clear();
            if(start==0)for(int i=0;i<notes;++i)midi.addEvent(juce::MidiMessage::noteOn(1,note+intervals[i],.8f),0);
            if(notes>1&&start<=rate*2&&rate*2<start+block)
                for(int i=0;i<notes;++i)midi.addEvent(juce::MidiMessage::noteOff(1,note+intervals[i]),rate*2-start);
            p->processBlock(audio,midi);
            const int n=std::min(block,frames-start);
            for(int i=0;i<n;++i)for(int c=0;c<2;++c)if(!std::isfinite(audio.getSample(c,i)))throw std::runtime_error("nonfinite warm probe");
            if(!writer->writeFromAudioSampleBuffer(audio,0,n))throw std::runtime_error("warm probe write");
        }
        p->releaseResources();
    };
    for(int variant:{0,7,8,9,10,11,12}){
        for(int note:{45,57,69})for(int oscillators:{1,2})measure(48000,note,0,16,oscillators,1,.75f,variant);
        for(int shape:{1,37})measure(48000,57,shape,16,2,1,.75f,variant);
        for(int count:{8,12})measure(48000,57,0,count,2,1,.75f,variant);
        for(float blend:{0.f,1.f})measure(48000,57,0,16,2,1,blend,variant);
        for(int rate:{44100,96000})measure(rate,45,0,16,2,8,.75f,variant);
        // Additional mono collapse, no/max detune and randomized phase checks.
        measure(48000,57,0,16,2,1,.75f,variant,0.f);
        measure(48000,57,0,16,2,1,.75f,variant,.9f,0.f);
        measure(48000,57,0,16,2,1,.75f,variant,.9f,1.f);
        measure(48000,57,0,16,2,1,.75f,variant,.9f,.75f,.5f);
    }
    p->useWarmEnsembleForTesting(false);
    return 0;
 }catch(const std::exception& e){std::cerr<<"warm ensemble experiment: "<<e.what()<<'\n';return 1;}
}
}

#pragma once
#include "../Source/PluginProcessor.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <future>
#include <iostream>
#include <thread>
namespace mediaContention {
inline int run(){
    const auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getNonexistentChildFile("Infinity-media-contention",{});
    struct Cleanup{juce::File folder;~Cleanup(){folder.deleteRecursively();}} cleanup{folder};
    if(folder.createDirectory().failed())return 1;
    const auto fixture=folder.getChildFile("test.wav");
    {
        juce::AudioBuffer<float> wav(2,48000);
        for(int i=0;i<wav.getNumSamples();++i){
            const float value=.3f*std::sin(float(i)*.041f);
            wav.setSample(0,i,value);wav.setSample(1,i,value);
        }
        juce::WavAudioFormat fmt;
        auto stream=fixture.createOutputStream();
        std::unique_ptr<juce::AudioFormatWriter> writer;
        if(stream){writer.reset(fmt.createWriterFor(stream.get(),48000,2,24,{},0));if(writer)stream.release();}
        if(!writer||!writer->writeFromAudioSampleBuffer(wav,0,wav.getNumSamples()))return 1;
    }
    const auto render=[&](bool contend){
        // Separate fresh processors and folders, with identical stock settings.
        const auto child=folder.getChildFile(contend?"contended":"reference");
        if(child.createDirectory().failed())return -1.;
        auto p=std::make_unique<SpaceInfinityProcessor>(child,false);
        if(p->importSample(fixture,true).failed())return -1.;
        p->prepareToPlay(48000,256);
        auto audioThread=[&](){
            juce::AudioBuffer<float> buffer(2,256);juce::MidiBuffer midi;midi.ensureSize(4096);
            double energy=0;
            for(int b=0;b<32;++b){
                midi.clear();
                if(b==0)midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),0);
                p->processBlock(buffer,midi);
                for(int ch=0;ch<2;++ch)for(int n=0;n<256;++n){
                    const double sample=buffer.getSample(ch,n);
                    if(!std::isfinite(sample))return -1.;
                    energy+=sample*sample;
                }
            }
            return energy;
        };
        if(!contend)return audioThread();
        std::future<double> future;
        bool blocked=false;
        // This is a deliberately held *GUI/writer* lock, not a bank change.
        // Old try-lock behavior discarded note-ons; a true read-only snapshot
        // must render identically even though the writer lock remains held.
        p->withSampleLockForTesting([&]{
            future=std::async(std::launch::async,audioThread);
            blocked=future.wait_for(std::chrono::seconds(5))!=std::future_status::ready;
        });
        const double energy=future.get();
        return blocked?-1.:energy;
    };
    const double reference=render(false),contended=render(true);
    std::cout<<"sample note reference energy "<<reference<<"; writer-lock-held energy "<<contended<<'\n';
    if(reference<=1.e-5||contended<=1.e-5||std::abs(contended/reference-1.)>.002){
        std::cerr<<"Sample audio lost or changed under unrelated writer lock\n";return 1;
    }
    return 0;
}
}

#pragma once
#include "PluginProcessor.h"
#include "VisualStyle.h"

class SampleAssistPanel final:public juce::Component,private juce::Timer {
    SpaceInfinityProcessor& p;
    struct Worker:juce::Thread {
        SpaceInfinityProcessor& p;sampleassist::Suggestion result;std::atomic<bool> done{false};
        explicit Worker(SpaceInfinityProcessor& processor):Thread("Sample pitch and loop analysis"),p(processor){}
        void run()override{result=p.analyseSample();done.store(true,std::memory_order_release);}
    };
    std::unique_ptr<Worker> worker;sampleassist::Suggestion suggestion;
    juce::Label title,pitch,loop,status;juce::TextButton analyse{"ANALYSE SAMPLE"},applyRoot{"APPLY ROOT"},applyLoop{"APPLY LOOP"},reference{"ORIGINAL / PROCESSED"};
    void begin(){if(worker)worker->waitForThreadToExit(-1);worker.reset();worker=std::make_unique<Worker>(p);analyse.setEnabled(false);applyRoot.setEnabled(false);applyLoop.setEnabled(false);status.setText("Analysing pitch stability and stereo loop seams...",juce::dontSendNotification);worker->startThread();}
    void timerCallback()override{if(!worker||!worker->done.load(std::memory_order_acquire))return;suggestion=worker->result;worker->waitForThreadToExit(-1);worker.reset();analyse.setEnabled(true);
        const bool pitched=suggestion.note>=0&&suggestion.confidence>=.8f;pitch.setText(pitched?"Suggested root: "+juce::MidiMessage::getMidiNoteName(suggestion.note,true,true,4)+"  ("+juce::String(suggestion.cents,1)+" cents, "+juce::String(juce::roundToInt(suggestion.confidence*100))+"% confidence)":"No stable single-note pitch found. Keep the current root.",juce::dontSendNotification);
        SpaceInfinityProcessor::SampleView sample;p.sampleView(suggestion.source,sample);const double seconds=sample.rate>0?sample.samples/sample.rate:0;
        loop.setText(suggestion.loop?"Loop suggestion: "+juce::String(suggestion.start*seconds,3)+"–"+juce::String(suggestion.end*seconds,3)+" s, "+juce::String(suggestion.fadeMs,1)+" ms crossfade":"No reliable sustained loop found. Trim manually or keep one-shot playback.",juce::dontSendNotification);
        const bool mapped=(suggestion.source==3||suggestion.source==4)&&p.importedSampleRegions()>0;
        applyRoot.setEnabled(!mapped&&pitched&&(suggestion.source==3||suggestion.source==4));applyLoop.setEnabled(!mapped&&suggestion.loop&&suggestion.source<21);status.setText(mapped?"Mapped instrument: roots and loops come from its SFZ regions. Use trim, transpose and loop fade to adjust the whole instrument.":"Suggestions do not change your sound until applied. Play notes to compare the original sample.",juce::dontSendNotification);
    }
public:
    explicit SampleAssistPanel(SpaceInfinityProcessor& processor):p(processor){setName("Sampler Assist");setSize(610,250);title.setText("SAMPLER ASSIST",juce::dontSendNotification);title.setFont(instrument::heading(17));title.setBounds(12,6,580,28);pitch.setBounds(12,44,585,36);loop.setBounds(12,86,585,44);status.setBounds(12,134,585,45);status.setFont(instrument::body(12));for(auto* l:{&title,&pitch,&loop,&status})addAndMakeVisible(*l);analyse.setBounds(12,188,165,35);applyRoot.setBounds(184,188,115,35);applyLoop.setBounds(306,188,115,35);reference.setBounds(428,188,170,35);for(auto* b:{&analyse,&applyRoot,&applyLoop,&reference})addAndMakeVisible(*b);
        analyse.onClick=[this]{begin();};const auto apply=[this](bool root){if(p.applySampleSuggestion(suggestion,root,!root))status.setText(root?"Root applied. Use the Root knob for further adjustment.":"Loop and crossfade applied. Original sample data are preserved.",juce::dontSendNotification);else {status.setText("The sample has changed. Analyse the current sample first.",juce::dontSendNotification);applyRoot.setEnabled(false);applyLoop.setEnabled(false);}};applyRoot.onClick=[apply]{apply(true);};applyLoop.onClick=[apply]{apply(false);};applyRoot.setTooltip("Apply the detected MIDI root to an imported WAV. Factory multisamples retain their mapped roots.");reference.setClickingTogglesState(true);reference.onClick=[this]{p.auditionOriginalSample(reference.getToggleState());reference.setButtonText(p.auditioningOriginalSample()?"ORIGINAL ON":"PROCESSED");};reference.setTooltip("Audition the sample at the current played pitch, with a neutral envelope and FX bypassed. The output safety remains active. Closing this panel restores processed playback.");startTimerHz(12);begin();
    }
    ~SampleAssistPanel()override{stopTimer();if(worker)worker->waitForThreadToExit(-1);worker.reset();p.auditionOriginalSample(false);}
    void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff22272b));}
};

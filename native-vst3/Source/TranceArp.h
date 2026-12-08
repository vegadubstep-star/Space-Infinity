#pragma once
#include <JuceHeader.h>
#include <limits>
#include "TranceArpPatterns.h"

namespace infinity::trancearp {
struct Phrase {std::array<int,16> notes{};std::array<float,16> velocity{},gates{};};
inline Phrase original(int preset){const auto& p=patterns[size_t(juce::jlimit(0,99,preset))];return {p.notes,p.velocity,p.gates};}
inline uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
// Anchors remain stable; other notes move within the source phrase's scale.
inline Phrase variation(Phrase input,int preset,uint32_t seed,float amount){
    const auto& scale=patterns[size_t(juce::jlimit(0,99,preset))].scale;amount=juce::jlimit(0.f,1.f,amount);
    for(int i=1;i<16;++i){if(i%4==0)continue;const auto h=hash(seed+uint32_t(i)*2654435761u);
        if(float(h&65535)/65535.f>=amount)continue;
        const int direction=(h&0x10000)?1:-1;const int target=input.notes[size_t(i)]+direction*(2+int((h>>18)%4));int best=0,distance=100;
        for(int octave=-2;octave<=2;++octave)for(int degree:scale){const int candidate=12*octave+degree;if(candidate< -24||candidate>24)continue;const int d=std::abs(candidate-target);if(d<distance){best=candidate;distance=d;}}
        input.notes[size_t(i)]=best;
        if((h&0x700000)==0)input.velocity[size_t(i)]=0;else if(input.velocity[size_t(i)]==0)input.velocity[size_t(i)]=.65f;
        else input.velocity[size_t(i)]=juce::jlimit(.35f,1.f,input.velocity[size_t(i)]+direction*.08f);
    }return input;
}
struct Settings {bool enabled=false,latch=false,host=true,custom=false,chord=false,pitchClassChord=false;int preset=0,rate=2,order=0,octaves=1,length=16;float gate=.65f,swing=0;uint32_t seed=1;Phrase phrase;};
struct Clock {bool known=false,playing=false;double ppq=0,bpm=120;};
class Engine {
public:
    std::atomic<int> displayStep{-1},displayRoot{60};
    void reset(){displayStep.store(-1,std::memory_order_relaxed);displayRoot.store(60,std::memory_order_relaxed);held={};physical={};pedal={};dirty=true;pending={};nextOff=std::numeric_limits<int64_t>::max();running=false;previousEnabled=false;previousLatch=false;timeline=0;counter=0;previousClock={};haveClock=false;expectedPpq=0;lastOctaves=0;priorRate=-1;priorHost=false;priorSwing=-1;}
    void process(const juce::MidiBuffer& input,juce::MidiBuffer& output,int samples,double sr,const Settings& incoming,Clock clock){
        output.clear();if(samples<=0)return;Settings cfg=incoming;cfg.length=juce::jlimit(1,16,cfg.length);cfg.octaves=juce::jlimit(1,4,cfg.octaves);cfg.preset=juce::jlimit(0,99,cfg.preset);cfg.swing=juce::jlimit(0.f,.5f,cfg.swing);cfg.gate=juce::jlimit(.05f,.95f,cfg.gate);
        if(!cfg.custom)cfg.phrase=original(cfg.preset);
        if(!std::isfinite(clock.bpm)||clock.bpm<=0)clock.bpm=120;if(!std::isfinite(clock.ppq))clock.known=false;
        clock.bpm=juce::jlimit(1.,1000.,clock.bpm);const double beatsPerSample=clock.bpm/(60*juce::jmax(1.,sr));
        static constexpr double divisions[]{1.,.5,.25,.125,1./3,1./6};const double division=divisions[juce::jlimit(0,5,cfg.rate)];
        const bool host=cfg.host&&clock.known&&clock.playing;
        if(running&&(host!=priorHost||cfg.rate!=priorRate||cfg.swing!=priorSwing)){stop(output,0);running=false;}priorHost=host;priorRate=cfg.rate;priorSwing=cfg.swing;
        const bool discontinuity=cfg.enabled&&haveClock&&clock.known&&previousClock.known&&((previousClock.playing&&!clock.playing)||(clock.playing&&previousClock.playing&&std::abs(clock.ppq-expectedPpq)>1.e-4));
        if(discontinuity){stop(output,0);if(!clock.playing){held={};physical={};pedal={};dirty=true;}running=false;}
        if(previousLatch&&!cfg.latch){for(size_t i=0;i<held.size();++i)if(!physical[i]&&!pedal[i/128])held[i]=0;dirty=true;}
        if(previousEnabled!=cfg.enabled){stop(output,0);running=false;counter=0;
            for(int i=0;i<2048;++i)if(held[size_t(i)]>0){if(cfg.enabled)output.addEvent(juce::MidiMessage::noteOff(i/128+1,i%128),0);else if(physical[size_t(i)]||pedal[size_t(i/128)])output.addEvent(juce::MidiMessage::noteOn(i/128+1,i%128,held[size_t(i)]),0);else held[size_t(i)]=0;}
            dirty=true;
        }
        if(lastOctaves!=cfg.octaves){dirty=true;lastOctaves=cfg.octaves;}
        if(!cfg.enabled){displayStep.store(-1,std::memory_order_relaxed);for(const auto metadata:input)track(metadata.getMessage(),false);output.addEvents(input,0,samples,0);timeline+=samples;finishClock(clock,beatsPerSample,samples,cfg);return;}
        auto next=input.begin();
        for(int sample=0;sample<samples;++sample){const int64_t now=timeline+sample;
            while(next!=input.end()&&(*next).samplePosition<=sample){const auto message=(*next).getMessage();++next;
                if(message.isNoteOnOrOff()||message.isSustainPedalOn()||message.isSustainPedalOff())track(message,cfg.latch);
                else if(message.isAllNotesOff()||message.isAllSoundOff()||(message.isController()&&message.getControllerNumber()==121)){clearChannel(message.getChannel());stop(output,sample,message.getChannel());output.addEvent(message,sample);}
                else output.addEvent(message,sample);
            }
            if(dirty)rebuild(cfg.octaves);
            if(count==0){stop(output,sample);running=false;displayStep.store(-1,std::memory_order_relaxed);continue;}
            displayRoot.store(tones[0].note,std::memory_order_relaxed);
            const double beat=clock.ppq+sample*beatsPerSample;
            if(!running){counter=0;running=true;nextSample=double(now);if(host)align(beat,division,cfg.swing);}
            if(now>=nextOff){for(auto& note:pending)if(note.note>=0&&now>=note.off){output.addEvent(juce::MidiMessage::noteOff(note.channel,note.note),sample);note.note=-1;}updateNextOff();}
            const bool due=host?beat+1.e-11>=nextBeat:double(now)+1.e-9>=nextSample;
            if(!due)continue;
            const int64_t tick=counter++;const int baseStep=int(tick%cfg.length);const int cycle=int(tick/cfg.length);
            int step=baseStep;if(cfg.order==1)step=cfg.length-1-step;else if(cfg.order==2&&(cycle&1))step=cfg.length-1-step;else if(cfg.order==3)step=int(hash(cfg.seed+uint32_t(tick))%uint32_t(cfg.length));
            const double interval=division*((tick&1)?1-cfg.swing:1+cfg.swing),duration=interval/beatsPerSample;
            displayStep.store(step,std::memory_order_relaxed);
            if(cfg.phrase.velocity[size_t(step)]>0){const auto& root=tones[0];int note=juce::jlimit(0,127,root.note+cfg.phrase.notes[size_t(step)]+12*(cycle%cfg.octaves));Tone chosen=root;
                if(cfg.chord){int best=0,distance=1000,selected=note;for(int n=0;n<count;++n){
                    const auto& tone=tones[size_t(n)];
                    if(cfg.pitchClassChord){
                        // Keep each authored octave contour while restricting
                        // every pitch class to the played chord, including inversions.
                        for(int oct=-11;oct<=11;++oct){const int candidate=tone.note+12*oct;if(candidate<0||candidate>127)continue;const int d=std::abs(candidate-note);if(d<distance){best=n;selected=candidate;distance=d;}}
                    }else {const int d=std::abs(tone.note-note);if(d<distance){best=n;selected=tone.note;distance=d;}}
                }chosen=tones[size_t(best)];note=selected;}
                const float velocity=juce::jlimit(1.f/127,1.f,chosen.velocity*cfg.phrase.velocity[size_t(step)]);
                // Lengths can overlap different pitches for legato. Retrigger
                // an identical pitch cleanly so no later off kills its new note.
                for(auto& old:pending)if(old.note==note&&old.channel==chosen.channel){output.addEvent(juce::MidiMessage::noteOff(old.channel,old.note),sample);old.note=-1;}
                auto* slot=&pending[0];for(auto& candidate:pending)if(candidate.note<0){slot=&candidate;break;}else if(candidate.off<slot->off)slot=&candidate;
                if(slot->note>=0)output.addEvent(juce::MidiMessage::noteOff(slot->channel,slot->note),sample);
                const float factor=cfg.phrase.gates[size_t(step)]>0?cfg.phrase.gates[size_t(step)]:patterns[size_t(cfg.preset)].gates[size_t(step)];
                const float bounded=std::isfinite(factor)?juce::jlimit(.01f,32.f,factor):1.f;
                *slot={note,chosen.channel,now+juce::jmax<int64_t>(1,int64_t(std::llround(duration*cfg.gate*bounded)))};updateNextOff();
                output.addEvent(juce::MidiMessage::noteOn(chosen.channel,note,velocity),sample);
            }
            if(host){nextBeat+=interval;}else nextSample+=duration;
        }
        timeline+=samples;finishClock(clock,beatsPerSample,samples,cfg);
    }
private:
    struct Tone {int note=0,channel=1;float velocity=0;};
    std::array<float,2048> held{};std::array<bool,2048> physical{};std::array<bool,16> pedal{};std::array<Tone,8192> tones{};int count=0,lastOctaves=0;
    int priorRate=-1;bool priorHost=false;float priorSwing=-1;
    bool dirty=true,running=false,previousEnabled=false,previousLatch=false,haveClock=false;
    struct Pending {int note=-1,channel=1;int64_t off=0;};std::array<Pending,64> pending{};
    int64_t timeline=0,counter=0,nextOff=std::numeric_limits<int64_t>::max();double nextSample=0,nextBeat=0,expectedPpq=0;Clock previousClock;
    void updateNextOff(){nextOff=std::numeric_limits<int64_t>::max();for(const auto& note:pending)if(note.note>=0)nextOff=std::min(nextOff,note.off);}
    void stop(juce::MidiBuffer& output,int sample,int channel=0){if(nextOff==std::numeric_limits<int64_t>::max())return;for(auto& note:pending)if(note.note>=0&&(channel==0||note.channel==channel)){output.addEvent(juce::MidiMessage::noteOff(note.channel,note.note),sample);note.note=-1;}updateNextOff();}
    void finishClock(Clock c,double step,int samples,const Settings& s){previousClock=c;expectedPpq=c.ppq+step*samples;haveClock=true;previousEnabled=s.enabled;previousLatch=s.latch;}
    void align(double beat,double division,float swing){const double pair=std::floor(beat/(2*division)),even=pair*2*division,odd=even+division*(1+swing);
        if(beat<=even+1.e-11){nextBeat=even;counter=int64_t(pair)*2;}else if(beat<=odd+1.e-11){nextBeat=odd;counter=int64_t(pair)*2+1;}else{nextBeat=even+division*2;counter=int64_t(pair)*2+2;}
        // Negative pre-roll still starts a valid phrase position.
        counter=juce::jmax<int64_t>(0,counter);
    }
    void clearChannel(int channel){for(int note=0;note<128;++note){held[size_t((channel-1)*128+note)]=0;physical[size_t((channel-1)*128+note)]=false;}pedal[size_t(channel-1)]=false;dirty=true;}
    void track(const juce::MidiMessage& message,bool latch){const int channel=message.getChannel();if(channel<1||channel>16)return;
        if(message.isAllNotesOff()||message.isAllSoundOff()||(message.isController()&&message.getControllerNumber()==121)){clearChannel(channel);return;}
        if(message.isController()&&message.getControllerNumber()==64){const bool down=message.getControllerValue()>=64;pedal[size_t(channel-1)]=down;if(!down&&!latch)for(int n=0;n<128;++n){const auto index=size_t((channel-1)*128+n);if(!physical[index])held[index]=0;}dirty=true;return;}
        if(!message.isNoteOnOrOff())return;const auto index=size_t((channel-1)*128+message.getNoteNumber());
        if(message.isNoteOn()){if(latch&&std::none_of(physical.begin(),physical.end(),[](bool v){return v;}))held={};physical[index]=true;held[index]=message.getFloatVelocity();}
        else{physical[index]=false;if(!latch&&!pedal[size_t(channel-1)])held[index]=0;}dirty=true;
    }
    void rebuild(int octaves){count=0;for(int i=0;i<2048;++i)if(held[size_t(i)]>0)for(int octave=0;octave<octaves;++octave){const int note=i%128+octave*12;if(note<=127)tones[size_t(count++)]={note,i/128+1,held[size_t(i)]};}
        std::sort(tones.begin(),tones.begin()+count,[](const Tone& a,const Tone& b){return a.note==b.note?a.channel<b.channel:a.note<b.note;});dirty=false;
    }
};
}

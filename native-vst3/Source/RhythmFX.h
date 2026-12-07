#pragma once
#include "WorkflowDSP.h"
#include <JuceHeader.h>
#include <array>
#include <cmath>
namespace studio {
inline constexpr std::array<const char*,29> gateNames{{"Classic 16ths","Classic 8ths","Offbeat Trance","Offbeat Stabs","Trance Gallop","Double Gallop","Anthem Hold and Chop","Syncopated Anthem","Hard Trance Chopper","Dotted Trance","Triplet Trance","Half-Bar Hold","Alternating Accents","Breakdown to Stutter","Quarter Pump","Euro Offbeat Lift","Doublet Drive","Rave Answer","Makina Chops","Anthem Lift","SC Smooth Quarter","SC Tight Quarter","SC Long Kick","SC Fast Recovery","SC Dotted Bounce","SC Half Time","SC Soft Pad","SC Offbeat Bass","Classic Trance Gate"}};
inline constexpr std::array<int,20> gatePresetRates{{1,2,2,2,2,2,2,2,1,2,2,2,1,2,2,2,2,2,1,2}};
inline constexpr std::array<std::array<float,16>,20> gatePatterns{{
    {{1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0}},
    {{1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0}},
    {{0,0,1,1,0,0,1,1,0,0,1,1,0,0,1,1}},
    {{0,0,1,0,0,0,1,0,0,0,1,0,0,0,1,0}},
    {{1,0,1,1,0,1,1,0,1,0,1,1,0,1,1,0}},
    {{1,0,1,1,0,1,0,0,1,0,1,1,0,1,0,0}},
    {{1,1,1,0,1,0,1,0,1,1,1,0,1,0,1,0}},
    {{1,0,0,1,0,1,0,1,1,0,1,0,0,1,0,1}},
    {{1,0,1,0,1,1,0,1,1,0,1,0,0,1,0,1}},
    {{1,1,0,1,1,0,1,1,0,1,1,0,1,1,0,0}},
    {{1,0,0,1,0,0,1,0,0,1,0,0,1,0,0,1}},
    {{1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0}},
    {{1,0,0.55f,0,1,0,0.55f,0,1,0,0.55f,0,1,0,0.55f,0}},
    {{1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,0}},
    {{0,0.1f,0.4f,0.8f,0,0.1f,0.4f,0.8f,0,0.1f,0.4f,0.8f,0,0.1f,0.4f,0.8f}},
    {{0,0,0,1,0,0,0,1,0,0,0,1,0,0,0,1}},
    {{1,1,0,0,1,0,1,0,1,1,0,0,1,0,1,0}},
    {{0,1,0,1,1,0,1,0,0,1,1,0,1,0,0,1}},
    {{1,0,1,1,0,0,1,0,1,0,1,1,0,0,1,0}},
    {{1,1,1,0,1,0,0,1,1,1,0,1,1,0,1,0}},
}};
inline constexpr std::array<float,16> classicTranceGate{{1,1,0,0,1,1,0,0,1,1,1,1,1,1,0,0}};
class Rhythm {
public:
    struct Settings {bool gate=false,pump=false,curveMode=false,retrigger=false,noteGate=false;float phase=0,pwm=.5f,smooth=2;
        bool multi=false,sync=true,filterOn=false,velocityPWM=false,pitchRate=false,midiShapes=false;
        std::array<studio::EditableCurve,12> curves{};int volumeSource=0,cutSource=0,resSource=0,panSource=0,filterType=0;
        float cutDepth=0,resDepth=0,panDepth=0,filterCutoff=20000,filterRes=.1f,hz=2;int curveRate=4;studio::EditableCurve curve;int split=0,rate=2,pumpRate=2,sidechain=0;
        float stepWidth=1,delay=0,fade=0;int stepCount=16;float swing=0,depth=1,pumpDepth=.7f,attack=3,release=35,pumpAttack=3,pumpRelease=180,threshold=-24,ratio=8,low=180,high=2600;
        std::array<float,16> steps=gatePatterns[0];};
    void prepare(double rate){sr=rate;juce::dsp::ProcessSpec spec{sr,512,2};lo.prepare(spec);hi.prepare(spec);align.prepare(spec);align.setType(juce::dsp::LinkwitzRileyFilterType::allpass);gateGain=1;pumpGain=1;detector=0;beat=0;freePhase=0;age=0;held.fill(false);heldCount=0;filterMemory={};routeMemory={1,1,1};filterBlend=panAmount=0;lastVelocity=1;lastNote=60;midiSources.fill(-1);}
    void configure(const Settings& value,double tempo){s=value;s.pwm=juce::jlimit(.1f,.9f,s.pwm);s.smooth=juce::jlimit(.1f,50.0f,s.smooth);s.curve.count=juce::jlimit(2,33,s.curve.count);bpm=juce::jlimit(20.0,400.0,tempo);
        if(s.gate&&!lastGate)age=0;lastGate=s.gate;
        lo.setCutoffFrequency(juce::jlimit(20.0f,float(sr*.2),s.low));
        const float high=juce::jlimit(s.low*1.25f,float(sr*.44),s.high);hi.setCutoffFrequency(high);align.setCutoffFrequency(high);}
    void setBeat(double ppq){beat=ppq;}
    void midi(const juce::MidiMessage& m){if(m.isAllNotesOff()||m.isAllSoundOff()){held.fill(false);heldCount=0;}else if(m.isNoteOnOrOff()){const int key=(m.getChannel()-1)*128+m.getNoteNumber();if(m.isNoteOn()){if(!held[size_t(key)])++heldCount;held[size_t(key)]=true;if(heldCount==1)age=0;lastVelocity=m.getFloatVelocity();lastNote=m.getNoteNumber();if(s.midiShapes&&lastNote<48)midiSources[size_t(lastNote/12)]=lastNote%12;if(s.retrigger){beat=0;freePhase=0;}}else if(held[size_t(key)]){held[size_t(key)]=false;--heldCount;}}}
    void advance(int samples){beat+=samples*bpm/(60*sr)*pitchScale();freePhase+=samples*s.hz/sr*pitchScale();freePhase-=std::floor(freePhase);if(beat>1000000)beat-=1000000;displayPhase=phaseAtBeat();}
    std::array<float,2> process(float l,float r,float external){
        static constexpr double lengths[]{.0625,.125,.25,.5,1,2,4};
        const double step=lengths[size_t(juce::jlimit(0,6,s.rate))];
        const double pair=std::floor(beat/(step*2));
        const int index=(int(pair)*2+(beat-pair*step*2>=step*(1+juce::jlimit(0.0f,.5f,s.swing))?1:0))%juce::jlimit(1,16,s.stepCount);displayStep=juce::jlimit(0,15,index);
        const float cycle=phaseAtBeat();displayPhase=cycle;
        const double stepPhase=(beat-pair*step*2)/step;const double local=stepPhase<1+s.swing?stepPhase/(1+s.swing):(stepPhase-1-s.swing)/(1-s.swing);
        const float level=s.curveMode?curveValue(s.volumeSource,2,cycle):(local<s.stepWidth?s.steps[size_t(displayStep)]:0);
        const float fade=age<s.delay?0:s.fade>0?juce::jlimit(0.0f,1.0f,float((age-s.delay)/s.fade)):1;age+=1/sr;const float depth=s.depth*fade;
        const float target=s.gate?1-depth+depth*(s.noteGate&&heldCount==0?0:level):1;
        const float gc=std::exp(-1.0f/(float(sr)*juce::jmax(.0002f,(s.curveMode?s.smooth:(target<gateGain?s.release:s.attack))*.001f)));
        gateGain=target+gc*(gateGain-target);
        float desired=1;
        if(s.pump){
            if(s.sidechain==1){
                const float peak=std::abs(external),c=std::exp(-1.0f/(float(sr)*juce::jmax(.0001f,(peak>detector?s.pumpAttack:s.pumpRelease)*.001f)));
                detector=peak+c*(detector-peak);const float db=juce::Decibels::gainToDecibels(detector,-120.0f);
                desired=juce::Decibels::decibelsToGain(juce::jmin(0.0f,(s.threshold-db)*(1-1/juce::jmax(1.0f,s.ratio))));
                desired=1-s.pumpDepth+s.pumpDepth*desired;
            }else{
                const double cycle=lengths[size_t(juce::jlimit(0,6,s.pumpRate))]*4;
                double phase=std::fmod(beat,cycle);if(phase<0)phase+=cycle;
                desired=1-s.pumpDepth*std::exp(-float(phase*60/bpm)/juce::jmax(.01f,s.pumpRelease*.001f));
            }
        }
        const float pc=std::exp(-1.0f/(float(sr)*juce::jmax(.0002f,s.pumpAttack*.001f)));
        pumpGain=desired+pc*(pumpGain-desired);const float gain=gateGain*pumpGain;
        const float routeSlew=float(1-std::exp(-1/(sr*juce::jmax(.0001f,s.smooth*.001f))));
        const float inputValues[]{s.gate&&std::abs(s.cutDepth)>.000001f?curveValue(s.cutSource,0,cycle):1,s.gate&&std::abs(s.resDepth)>.000001f?curveValue(s.resSource,1,cycle):1,s.gate&&std::abs(s.panDepth)>.000001f?curveValue(s.panSource,3,cycle):1};
        for(int i=0;i<3;++i)routeMemory[size_t(i)]+=routeSlew*(inputValues[i]-routeMemory[size_t(i)]);
        const float controlSlew=float(1-std::exp(-1/(sr*.005)));
        const bool filterWanted=s.gate&&(s.filterOn||std::abs(s.cutDepth)>.000001f||std::abs(s.resDepth)>.000001f);
        filterBlend+=controlSlew*((filterWanted?1.0f:0.0f)-filterBlend);panAmount+=controlSlew*((s.gate?s.panDepth:0)-panAmount);

        beat+=bpm/(60*sr)*pitchScale();freePhase+=s.hz/sr*pitchScale();if(freePhase>=1)freePhase-=std::floor(freePhase);if(beat>1000000)beat-=1000000;
        if(s.split==0)return colour({l*gain,r*gain});
        std::array<float,2> out{};
        if(filterBlend>.000001f||std::abs(panAmount)>.000001f){std::array<float,2> selected{},bypass{};for(int ch=0;ch<2;++ch){float low,upper,mid,high;lo.processSample(ch,ch==0?l:r,low,upper);hi.processSample(ch,upper,mid,high);low=align.processSample(ch,low);const float band=s.split==1?low:s.split==2?mid:high;selected[size_t(ch)]=band*gain;bypass[size_t(ch)]=(s.split==1?0:low)+(s.split==2?0:mid)+(s.split==3?0:high);}const auto wet=colour(selected);return {bypass[0]+wet[0],bypass[1]+wet[1]};}
        for(int ch=0;ch<2;++ch){float low,upper,mid,high;lo.processSample(ch,ch==0?l:r,low,upper);hi.processSample(ch,upper,mid,high);low=align.processSample(ch,low);
            out[size_t(ch)]=low*(s.split==1?gain:1)+mid*(s.split==2?gain:1)+high*(s.split==3?gain:1);}
        return out;
    }
    float displayPhase=0;int displayStep=0;float gateGain=1,pumpGain=1;
private:
    double pitchScale()const{return s.pitchRate?std::exp2((lastNote-60)/12.0):1.0;}
    float curveValue(int source,int midiRoute,float phase)const{if(!s.multi)return s.curve.value(phase);if(s.midiShapes&&midiSources[size_t(midiRoute)]>=0)source=midiSources[size_t(midiRoute)];return s.curves[size_t(juce::jlimit(0,11,source))].value(phase);}
    std::array<float,2> colour(std::array<float,2> value){
        if(filterBlend>.000001f){const float cutoff=juce::jlimit(20.0f,float(sr*.43),s.filterCutoff*std::exp2(s.cutDepth*(routeMemory[0]*2-1)*5));const float resonance=juce::jlimit(0.0f,.95f,s.filterRes+s.resDepth*(routeMemory[1]*2-1)*.7f);const float g=std::tan(float(juce::MathConstants<double>::pi*cutoff/sr)),damping=1.41421356f-resonance*1.34f;for(int ch=0;ch<2;++ch){auto& z=filterMemory[size_t(ch)];const float band=(z[0]+g*(value[size_t(ch)]-z[1]))/(1+g*(g+damping)),low=z[1]+g*band;z[0]=2*band-z[0];z[1]=2*low-z[1];const float filtered=s.filterType==0?low:s.filterType==1?band:value[size_t(ch)]-damping*band-low;value[size_t(ch)]+=filterBlend*(filtered-value[size_t(ch)]);}}
        if(std::abs(panAmount)>.000001f){const float position=juce::jlimit(-1.0f,1.0f,panAmount*(routeMemory[2]*2-1));const float angle=(position+1)*juce::MathConstants<float>::pi*.25f;value[0]*=std::cos(angle)*1.41421356f;value[1]*=std::sin(angle)*1.41421356f;}return value;
    }
    float phaseAtBeat()const{static constexpr double cycles[]{.0625,.125,.25,.5,1,2,4,8,16,32,64};const double length=cycles[size_t(juce::jlimit(0,10,s.curveRate))];double phase=std::fmod((s.sync?beat/length:freePhase)+s.phase,1.0);if(phase<0)phase+=1;const double split=.5+.5*juce::jlimit(0.0f,.5f,s.swing);phase=phase<split?phase*.5/split:.5+(phase-split)*.5/(1-split);const float pwm=s.velocityPWM?juce::jlimit(.1f,.9f,s.pwm+(lastVelocity-.5f)*.8f):s.pwm;return float(phase<pwm?phase*.5/pwm:.5+(phase-pwm)*.5/(1-pwm));}
    std::array<bool,2048> held{};int heldCount=0;
    Settings s;double sr=48000,bpm=120,beat=0,freePhase=0,age=0;std::array<std::array<float,2>,2> filterMemory{};std::array<float,3> routeMemory{1,1,1};std::array<int,4> midiSources{-1,-1,-1,-1};float filterBlend=0,panAmount=0,lastVelocity=1;int lastNote=60;bool lastGate=false;float detector=0;
    juce::dsp::LinkwitzRileyFilter<float> lo,hi,align;
};
}

#include "PackedTable16.h"
#include "NoiseTransients.h"
#include "ActiveVoiceWork.h"
#include "UnisonPulseFast.h"
#include "UnisonSmoothFast.h"
#include "UnisonNeonFast.h"
#include "UnisonSawAvx2.h"
#include "UnisonSawContiguous.h"
#include "UnisonPulseContiguous.h"
#include "UnisonTableContiguous.h"
#include "AdjacentTable16.h"
#include "VectorWarp16.h"
#include "PackedMip0.h"
#include "StereoCircuitKernels.h"
#include "SharedVoiceControls.h"
#include "SettledRenderFrame.h"
#include "PreparedNoteKinetics.h"
#include "LfoFrameMemo.h"
#include "PositiveSaw.h"
#include "PositiveSaw8.h"
#include "PackedBuiltinMips.h"
#include <type_traits>
#include "SparseOscWork.h"
#include "PositiveNeon16.h"
#include "WarpedBuiltinStack.h"
#include "DynamicBuiltinStack.h"
#include "DriftFast.h"
#include "SharedCutoffTarget.h"
#include "UnisonTableNeonProbe.h"
#include "UnisonNeonContiguous.h"
#include "CircuitVoicingPair.h"
#include "UnisonPulseAvx2.h"
#include "UnisonSineAvx2.h"
#include "UnisonSineContiguous.h"
#include "UnisonNeonSine.h"
#include "UnisonTableAvx2.h"
#include "FloatTanh.h"
#include "UnisonSawSse2.h"
#include "WarmEnsembleProbe.h"
#include "BuiltinFrameRead.h"
#include "TranceArpLegacyGates.h"
#include "PluginProcessor.h"
#include "RenderDispatchPolicy.h"
#include "SampleWideSeamResearch.h"
#include "StableNeutralRange.h"
#include "SampleRead.h"
#include "CustomTableQuality.h"
#include "PhysicalWaveBank.h"
#include "AnalogueLabMacros.h"
#include "PluginEditor.h"
#include "EffectControls.h"
#include "StudioParameters.h"
#include <BinaryData.h>
#include <FactoryBankData.h>
#include <ExtraBankData.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>
#include <numeric>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
namespace {
float sawEdgeCorrection(double wrappedPhase,double increment) noexcept {
    const float t=wrappedPhase>=1.0?0.0f:float(wrappedPhase);
    const float dt=std::clamp(float(std::abs(increment)),.0000001f,.49f);
    if(t<dt){
        const float x=t/dt;
        return x+x-x*x-1.0f;
    }
    if(t>1.0f-dt){
        const float x=(t-1.0f)/dt;
        return x*x+x+x+1.0f;
    }
    return 0.0f;
}

using APVTS=juce::AudioProcessorValueTreeState;
APVTS::ParameterLayout makeLayout(){
    APVTS::ParameterLayout p;
    auto f=[&](const char* id,const char* label,float low,float high,float def){
        // Asymmetric bipolar zero defaults must round-trip exactly regardless
        // of native floating-point contraction (IDs and host ranges unchanged).
        auto range=(def==0.0f&&low<0.0f&&high>0.0f&&low!=-high)
                    ?infinity::stableNeutralRange(low,high):juce::NormalisableRange<float>(low,high);
        p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},label,range,def));
    };
    f("cutoff","Filter Cutoff",80,16000,8000);f("res","Resonance",0,0.95f,0.12f);
    f("attack","Attack",0.0f,1.0f,0.01f);f("release","Release",0.0f,1.0f,0.5f);
    f("ampDecay","Amp Decay",0.005f,8.0f,0.35f);
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"ampLong",1},"Long Amp Envelope (x3)",false));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"vibratoEnabled",1},"Legacy Vibrato Enabled",true));
    f("ampSustain","Amp Sustain",0.0f,1.0f,1.0f);
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"osc1Enabled",1},"Oscillator 1 Enabled",true));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"osc2Enabled",1},"Oscillator 2 Enabled",true));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"osc1Unison",1},"Oscillator 1 Unison",1,16,1));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"osc2Unison",1},"Oscillator 2 Unison",1,16,1));
    f("pitchEnvAmount","Pitch Envelope Amount",-24,24,0);f("pitchEnvAttack","Pitch Envelope Attack",0,.5f,.02f);f("pitchEnvDecay","Pitch Envelope Decay",.005f,2,.09f);
    f("pitchEnvVelocity","Velocity to Pitch Envelope",0,1,0);
    f("midiBendRange","MIDI Bend Range",1,24,24);
    for(int oscillator=1;oscillator<=2;++oscillator)p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"osc"+juce::String(oscillator)+"Semitone",1},"Oscillator "+juce::String(oscillator)+" Semitone",-12,12,0));
    for(int oscillator=1;oscillator<=2;++oscillator){const auto prefix="osc"+juce::String(oscillator);
        p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"PhaseReset",1},"Oscillator "+juce::String(oscillator)+" Retrigger Phase",false));
        p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{prefix+"WarpEnvelope",1},"Oscillator "+juce::String(oscillator)+" Warp Envelope",juce::StringArray{"Off","Amp envelope","Filter envelope"},0));}
    f("filterInputDrive","Pre-filter Drive",0,1,0);
    f("filterVelocity","Velocity to Cutoff",0,4,0);f("ampVelocity","Velocity to Volume",0,1,1);f("subLevel","Sub Sine Level",0,1,0);f("gateSwing","Gate Swing",0,.5f,0);f("gateStepWidth","Gate Width",.05f,1,1);f("gateDelay","Gate Delay",0,4,0);f("gateFade","Gate Fade In",0,8,0);p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"gateStepCount",1},"Gate Length",1,16,16));
    f("glideTime","Legato Glide",0,.5f,0);
    f("osc1Spread","Oscillator 1 Detune Scale",0,2,1);f("osc2Spread","Oscillator 2 Detune Scale",0,2,1);
    f("osc1Blend","Oscillator 1 Unison Blend",0,1,1);f("osc2Blend","Oscillator 2 Unison Blend",0,1,1);
    f("noiseLevel","Noise Level",0.0f,1.0f,0.0f);
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"noiseType",1},"Noise Type",juce::StringArray{"White","Dark","Bright"},0));
    const char* octaveIds[]={"masterOctave","osc1Octave","osc2Octave"};
    const char* octaveNames[]={"Master Octave","Oscillator 1 Octave","Oscillator 2 Octave"};
    for(int i=0;i<3;++i)
        p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{octaveIds[i],1},octaveNames[i],-3,3,0));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"eqEnabled",1},"EQ Enabled",false));
    for(int band=0;band<7;++band){
        const auto name="EQ "+juce::String(band+1)+" ";
        for(int field=0;field<3;++field){
            const char* fields[]={"Frequency","Gain","Q"};
            const float minimum[]={20.0f,-18.0f,0.2f};
            const float maximum[]={20000.0f,18.0f,12.0f};
            const float initial[]={SpaceInfinityProcessor::eqFrequencies[size_t(band)],0.0f,1.0f};
            p.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{SpaceInfinityProcessor::eqId(band,fields[field]),1},
                name+fields[field],juce::NormalisableRange<float>(minimum[field],maximum[field]),initial[field]));
        }
    }
    for(int oscillator=1;oscillator<=2;++oscillator){
        const auto prefix="osc"+juce::String(oscillator);
        const auto label="Oscillator "+juce::String(oscillator)+" Warp";
        p.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{prefix+"Warp",1},label,
            juce::StringArray{"Off",oscillator==1?"FM from B":"FM from A","Mirror","PWM","FM from Sub"},0));
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{prefix+"WarpAmount",1},label+" Amount",
            juce::NormalisableRange<float>(0.0f,1.0f),0.0f));
    }
    for(const auto& control:effectControls)
        if(control.added){
            const auto label=juce::String(effectRows[size_t(control.row)])+" "+control.label;
            f(control.id,label.toRawUTF8(),control.minimum,control.maximum,control.initial);
        }
    for(const auto& c:studioControls)f(c.id,c.label,c.low,c.high,c.value);
    const auto flag=[&](const char* id,const char* name,bool value){p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id,1},name,value));};
    const auto menu=[&](const char* id,const char* name,juce::StringArray items,int value){p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,1},name,items,value));};
    menu("compMode","Compressor mode",{"Legacy","Single","Multiband"},0);flag("compLimit","Peak ceiling",false);
    menu("echoMode","Delay mode",{"Legacy","Normal","Ping-pong","Tap -> Delay"},0);
    menu("echoSyncL","Delay L sync",{"ms","1/64","1/32","1/16","1/8","1/4","1/2","1 bar"},0);
    menu("echoSyncR","Delay R sync",{"ms","1/64","1/32","1/16","1/8","1/4","1/2","1 bar"},0);
    flag("echoLink","Delay time link",true);flag("echoHQ","Delay high quality",true);
    menu("irPreset","Impulse",{"Custom / imported","Small Room","Bright Plate","Large Hall","Metal Chamber"},0);
    flag("irMinimumPhase","IR minimum phase",false);flag("irReverse","IR reverse",false);
    menu("irSync","IR pre-delay sync",{"ms","1/64","1/32","1/16","1/8","1/4"},0);
    flag("gateEnabled","Trance gate enabled",false);flag("pumpEnabled","Sidechain enabled",false);
    menu("gateSplit","Gate / sidechain frequency range",{"Full range","Bass only","Mid band","High band"},0);
    menu("gateRate","Gate step division",{"1/64","1/32","1/16","1/8","1/4","1/2","1 bar"},2);
    menu("pumpRate","Sidechain cycle",{"1/16","1/8","1/4","1/2","1 bar","2 bars","4 bars"},2);
    menu("sidechainSource","Sidechain source",{"Internal pump","External audio"},0);
    f("gateDepth","Gate depth",0,1,1);f("gateAttack","Gate attack",.1f,50,3);f("gateRelease","Gate release",.1f,300,35);
    f("pumpDepth","Sidechain depth",0,1,.7f);f("pumpAttack","Sidechain attack",.1f,100,3);f("pumpRelease","Sidechain release",10,1000,180);
    f("sidechainThreshold","Sidechain threshold",-60,0,-24);f("sidechainRatio","Sidechain ratio",1,20,8);
    f("gateLow","Split low",20,4000,180);f("gateHigh","Split high",200,16000,2600);
    for(int i=0;i<16;++i)f(("gateStep"+juce::String(i)).toRawUTF8(),("Gate step "+juce::String(i+1)).toRawUTF8(),0,1,studio::gatePatterns[0][size_t(i)]);
    for(int i=0;i<7;++i){menu(("eqMode"+juce::String(i)).toRawUTF8(),("EQ "+juce::String(i+1)+" shape").toRawUTF8(),{"Bell","Low shelf","High shelf","Low-pass","High-pass","Notch","Band-pass"},0);
        menu(("eqSlope"+juce::String(i)).toRawUTF8(),("EQ "+juce::String(i+1)+" slope").toRawUTF8(),{"12 dB/oct","24 dB/oct","36 dB/oct","48 dB/oct"},0);}
    for(size_t row=0;row<effectRows.size();++row)
        p.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{effectEnableIds[row],1},juce::String(effectRows[row])+" Enabled",true));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"ampTimed",1},"Timed Amp Envelope",false));
    f("analogueCharacter","Analogue Character",0.0f,1.0f,0.0f);
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"analogueUpgrade",1},"Analogue Voice Behaviour",false));
    f("osc1Tune","Oscillator 1 Fine Tune",-50.0f,50.0f,0.0f);
    f("osc2Tune","Oscillator 2 Fine Tune",-50.0f,50.0f,0.0f);
    f("osc1Width","Oscillator 1 Width",0.0f,1.0f,0.0f);
    f("osc2Width","Oscillator 2 Width",0.0f,1.0f,0.0f);
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"osc2Wave",1},"Oscillator 2 Waveform",SpaceInfinityProcessor::oscillatorWaves(true),0));
    f("detune","Detune",0,0.04f,0.008f);f("mix","Layer Mix",0,1,0.55f);
    f("drive","Drive",0,1,0.15f);f("chorus","Chorus",0,1,0.25f);
    f("flanger","Flanger Mix",0.0f,1.0f,0.0f);
    f("phaser","Phaser Mix",0.0f,1.0f,0.0f);
    f("delay","Delay",0,0.8f,0.17f);f("reverb","Reverb",0,0.8f,0.25f);
    f("lforate","LFO Rate",0.1f,12,4.0f);f("lfodepth","LFO Depth",0,1,0.1f);
    f("gain","Output",0,1.2f,0.65f);f("presetTrim","Preset Loudness Trim",-24,24,0);p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"levelMatch",1},"Filter Level Match",false));p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"engineMode",1},"Overall Engine Mode",juce::StringArray{"Analogue","Digital"},0));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"wave",1},"Oscillator",SpaceInfinityProcessor::oscillatorWaves(),0));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"source",1},"Sound Source",SpaceInfinityProcessor::sourceNames(),0));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sampleRoot",1},"Imported Sample Root (MIDI)",0,127,60));
    auto choice=[&](const char* id,const char* label,juce::StringArray options,int def){
        p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,1},label,options,def));
    };
    f("sampleStart","Sample Trim Start",0.0f,1.0f,0.0f);
    f("sampleEnd","Sample Trim End",0.0f,1.0f,1.0f);
    f("motionDepth","Motion to Cutoff",0.0f,1.0f,0.0f);
    choice("motionBars","Motion Length",{"1 bar","2 bars","4 bars","8 bars","1/2 bar","1/4 bar","1/8 bar","1/16 bar"},2);
    for(int i=0;i<17;++i)
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{SpaceInfinityProcessor::motionPointId(i),1},
            "Motion Point "+juce::String(i+1),juce::NormalisableRange<float>(0.0f,1.0f),float(i)/16.0f));
    const auto macros=SpaceInfinityProcessor::macroNames();
    for(int i=0;i<macros.size();++i){
        const auto suffix=juce::String(i);
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{"macro"+suffix,1},macros[i],juce::NormalisableRange<float>(-1.0f,1.0f),0.0f));
        for(int slot=0;slot<3;++slot){
            const auto label=macros[i]+" Route "+juce::String(slot+1);
            p.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{SpaceInfinityProcessor::macroRouteId(i,slot,false),1},
                label+" Destination",SpaceInfinityProcessor::macroTargets(),slot==0?i+1:0));
            p.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{SpaceInfinityProcessor::macroRouteId(i,slot,true),1},
                label+" Depth",juce::NormalisableRange<float>(-1.0f,1.0f),1.0f));
        }
    }
    choice("voiceMode","Voice Mode",{"Poly","Mono","Legato"},0);
    f("filterAttack","Filter Attack",0,1,.01f);f("filterDecay","Filter Decay",.005f,8,.35f);
    f("filterSustain","Filter Sustain",0,1,.4f);f("filterRelease","Filter Release",0,1,.4f);
    f("filterEnvAmount","Filter Envelope Amount",-6,6,0);
    f("grainPosition","Grain Position",0,1,.3f);f("grainSize","Grain Size (ms)",5,500,90);
    f("grainDensity","Grains Per Second",1,100,20);f("grainSpray","Grain Position Spray",0,1,.1f);
    f("grainSpread","Grain Stereo Spread",0,1,.6f);
    f("wavetableScan","Wavetable Frame Scan",0,1,0);
    // Deprecated note-pattern slots remain solely for host/project compatibility; no generator reads them.
    choice("patternMode","Note Pattern",{"Off","Arpeggiator","Sequencer","Arp + Sequencer"},0);
    choice("arpOrder","Arp Order",{"Up","Down","Up-Down","Random"},0);
    choice("patternRate","Pattern Rate",{"1/4","1/8","1/16","1/32","1/8 triplet","1/16 triplet"},2);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"arpOctaves",1},"Arp Octaves",1,4,1));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sequenceLength",1},"Sequence Length",1,16,16));
    f("patternGate","Note Gate",.05f,.95f,.65f);
    for(int i=0;i<16;++i){
        const auto id=juce::String(i);
        p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"stepPitch"+id,1},"Step "+juce::String(i+1)+" Semitones",-24,24,0));
        p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"stepVelocity"+id,1},"Step "+juce::String(i+1)+" Velocity",juce::NormalisableRange<float>(.01f,1),.8f));
        p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"stepOn"+id,1},"Step "+juce::String(i+1)+" Enabled",true));
    }
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"convolverEnabled",1},"Convolver Enabled",false));
    f("convolverMix","Convolver Mix",0,1,.25f);

    for(int lfo=0;lfo<3;++lfo){
        const auto title="LFO "+juce::String(lfo+1);
        p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{SpaceInfinityProcessor::lfoParameterId(lfo,"Enabled"),1},title+" Enabled",true));
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{SpaceInfinityProcessor::lfoParameterId(lfo,"Speed"),1},title+" Speed",
            juce::NormalisableRange<float>(0.01f,20.0f),1.0f));
        p.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{SpaceInfinityProcessor::lfoParameterId(lfo,"Sync"),1},title+" Sync",juce::StringArray{"Hz","BPM"},1));
        p.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{SpaceInfinityProcessor::lfoParameterId(lfo,"Mode"),1},title+" Mode",juce::StringArray{"Free","Retrigger","One-shot"},0));
        if(lfo>0){
            p.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{SpaceInfinityProcessor::lfoParameterId(lfo,"Bars"),1},title+" Length",juce::StringArray{"1 bar","2 bars","4 bars","8 bars","1/2 bar","1/4 bar","1/8 bar","1/16 bar"},2));
            for(int point=0;point<17;++point)
                p.add(std::make_unique<juce::AudioParameterFloat>(
                    juce::ParameterID{SpaceInfinityProcessor::lfoPointId(lfo,point),1},
                    title+" Point "+juce::String(point+1),juce::NormalisableRange<float>(0.0f,1.0f),
                    lfo==1?1.0f-std::abs(float(point)/8.0f-1.0f):float(point)/16.0f));
        }
    }
    for(int source=4;source<8;++source){
        for(int slot=0;slot<3;++slot){
            const auto label=(source==7?juce::String("Amp Envelope"):"LFO "+juce::String(source-3))+" Route "+juce::String(slot+1);
            p.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{SpaceInfinityProcessor::modulationRouteId(source,slot,false),1},
                label+" Destination",SpaceInfinityProcessor::macroTargets(),0));
            p.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{SpaceInfinityProcessor::modulationRouteId(source,slot,true),1},
                label+" Depth",juce::NormalisableRange<float>(-1.0f,1.0f),0.5f));
        }
    }
    choice("filterMode","Filter Mode",SpaceInfinityProcessor::filterNames(true),0);
    choice("sampleLoop","Sample Loop",{"Off","On"},0);
    choice("sampleReverse","Sample Reverse",{"Off","On"},0);
    choice("delaySync","Delay Timing",{"Free","1/16","1/8","Dotted 1/8","1/4"},0);
    choice("delayMode","Delay Mode",{"Stereo","Ping-pong"},0);
    choice("reverbSpace","Reverb Space",{"Room","Plate","Hall"},1);
    f("compAmount","Multiband Amount",0,1,0);
    flag("distEnabled","Distortion Enabled",false);choice("distType","Distortion Type",studio::Distortion::names(),0);choice("distFilterPosition","Distortion Filter",{"Off","Pre","Post"},0);f("distDrive","Distortion Drive",0,1,.2f);f("distMix","Distortion Mix",0,1,1);f("distFrequency","Distortion Filter Frequency",20,20000,6000);f("distQ","Distortion Bandwidth",.2f,10,.7071f);f("distFilterMorph","Distortion LP BP HP",0,1,0);
    f("distInput","Distortion Input",-24,36,0);f("distTone","Distortion Tone",500,20000,20000);flag("distHQ","Distortion HQ",false);flag("distHot","Distortion Hot Drive Range",false);
    for(int curve=0;curve<2;++curve)for(int i=0;i<9;++i)f(("distShape"+juce::String(curve)+"_"+juce::String(i)).toRawUTF8(),("Distortion shape "+juce::String(curve+1)+" point "+juce::String(i)).toRawUTF8(),-1,1,curve==0?float(i)/4-1:std::tanh((float(i)/4-1)*2)/std::tanh(2.0f));
    f("pitchBend","Pitch Wheel",-24,24,0);
    for(const char* prefix:{"delayWet","reverbWet"})for(int band=0;band<3;++band){const auto id=juce::String(prefix)+(band==0?"Low":band==1?"Mid":"High");f((id+"Freq").toRawUTF8(),(id+" Frequency").toRawUTF8(),20,20000,band==0?200:band==1?1500:6000);f((id+"Gain").toRawUTF8(),(id+" Gain").toRawUTF8(),-18,18,0);f((id+"Q").toRawUTF8(),(id+" Q").toRawUTF8(),.2f,4,band==1?1:.7071f);}
    for(int stage=0;stage<9;++stage)f(("fxOutput"+juce::String(stage)).toRawUTF8(),("FX "+juce::String(stage+1)+" Output").toRawUTF8(),-24,12,0);
    flag("declickEnabled","De-click protection",true);flag("routeA","Filter oscillator A",true);flag("routeB","Filter oscillator B",true);flag("routeSub","Filter sub",false);flag("routeNoise","Filter noise",true);flag("subEnabled","Sub enabled",true);
    menu("subWave","Sub waveform",{"Sine","Triangle","Saw","Pulse","Narrow pulse","Rounded saw"},0);p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"subOctave",1},"Sub octave",-3,1,-1));
    menu("flangerMode","Flanger algorithm",{"Legacy","Smooth stereo"},0);f("flangerStereo","Flanger Stereo Phase",0,180,90);
    menu("gateMode","Gate editor",{"Step pattern","Curve"},0);menu("gateCurveRate","Gate cycle",{"1/64","1/32","1/16","1/8","1/4","1/2","1 bar","2 bars","4 bars","8 bars","16 bars"},4);
    f("gatePhase","Gate phase",0,1,0);f("gatePWM","Gate pulse width",.1f,.9f,.5f);f("gateSmooth","Gate smoothing",.1f,50,2);flag("gateRetrigger","Gate note retrigger",false);flag("gateNoteGate","Gate follows held notes",false);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"gateCurveCount",1},"Gate curve point count",2,33,2));
    for(int i=0;i<33;++i){f(("gateCurveX"+juce::String(i)).toRawUTF8(),"Gate point time",0,1,i==1?1:float(i)/32);f(("gateCurveY"+juce::String(i)).toRawUTF8(),"Gate point level",0,1,1);f(("gateCurveBend"+juce::String(i)).toRawUTF8(),"Gate segment curve",-1,1,0);}
    for(int lfo=0;lfo<3;++lfo)for(int slot=0;slot<16;++slot)f(("lfoFlexDepth"+juce::String(lfo)+"_"+juce::String(slot)).toRawUTF8(),"LFO assignment amount",-1,1,.25f);
    f("osc1Gain","Oscillator A Gain",-60,6,0);f("osc2Gain","Oscillator B Gain",-60,6,0);f("osc1Detune","Oscillator A Detune",0,1,.2f);f("osc2Detune","Oscillator B Detune",0,1,.2f);flag("modernUnison","Independent Unison",false);
    for(int macro=0;macro<3;++macro){f(("freeMacro"+juce::String(macro)).toRawUTF8(),("Assignable macro "+juce::String(macro+1)).toRawUTF8(),0,1,0);for(int slot=0;slot<3;++slot)f(("freeMacroDepth"+juce::String(macro)+"_"+juce::String(slot)).toRawUTF8(),"Assignable macro depth",-1,1,1);}
    for(int source=0;source<9;++source)for(int slot=0;slot<16;++slot)if(source>=6||(source<3&&slot>=3))f(SpaceInfinityProcessor::flexibleDepthId(source,slot).toRawUTF8(),"Macro assignment amount",-1,1,1);
    for(int lfo=0;lfo<3;++lfo){
        const auto id=[lfo](const char* field){return SpaceInfinityProcessor::lfoParameterId(lfo,field);};
        flag(id("CurveEnabled").toRawUTF8(),"LFO free point editor",false);
        f(id("Phase").toRawUTF8(),"LFO phase",0,1,0);f(id("Delay").toRawUTF8(),"LFO delay",0,8,0);f(id("Rise").toRawUTF8(),"LFO rise",0,8,0);f(id("Smooth").toRawUTF8(),"LFO smoothing ms",0,1000,0);
        menu(id("Direction").toRawUTF8(),"LFO direction",{"Forward","Reverse","Ping Pong"},0);flag(id("Mono").toRawUTF8(),"LFO mono",false);flag(id("Triplet").toRawUTF8(),"LFO triplet",false);flag(id("Dotted").toRawUTF8(),"LFO dotted",false);flag(id("Host").toRawUTF8(),"LFO host anchor",false);f(id("Loopback").toRawUTF8(),"LFO envelope loopback",-1,1,-1);

        p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id("CurveCount"),1},"LFO point count",2,33,17));
        for(int i=0;i<33;++i){f((id("X")+juce::String(i)).toRawUTF8(),"LFO point time",0,1,juce::jmin(1.0f,float(i)/16));f((id("Y")+juce::String(i)).toRawUTF8(),"LFO point level",0,1,juce::jmin(1.0f,float(i)/16));f((id("Bend")+juce::String(i)).toRawUTF8(),"LFO segment curve",-1,1,0);}
    }
    f("osc2WTPos","Oscillator B wavetable position",0,1,0);flag("independentWTPos","Independent wavetable position",false);
    flag("manualUnison","Manual aligned unison controls",false);
    for(int osc=1;osc<=2;++osc){const auto prefix="osc"+juce::String(osc);menu((prefix+"UnisonMode").toRawUTF8(),"Unison mode",{"Linear","Super","Exp","Inv","Random"},0);menu((prefix+"Stack").toRawUTF8(),"Unison stack",{"Off","12 (1x)","12 (2x)","12 (3x)","12+7 (1x)","12+7 (2x)","12+7 (3x)","Center -12","Center -24"},0);f((prefix+"Range").toRawUTF8(),"Unison range cents",0,120,36);f((prefix+"Phase").toRawUTF8(),"Oscillator phase",0,1,0);f((prefix+"Rand").toRawUTF8(),"Oscillator random phase",0,1,1);f((prefix+"WTSpread").toRawUTF8(),"Unison wavetable spread",0,1,0);f((prefix+"WarpSpread").toRawUTF8(),"Unison warp spread",0,1,0);}
    flag("cleanVCO","Clean base saw/pulse VCO",false);flag("analogueLabEnabled","Analogue component controls",false);flag("stereoFilterUpgrade","Matched stereo filter response",false);
    const char* detailIds[]{"analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift","analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling"};
    const char* detailNames[]{"VCO wander","Thermal drift","Filter tolerance","Envelope tolerance","Voice tolerance","Pulse-width drift","VCA drive","VCA asymmetry","Circuit memory","AC coupling"};
    for(int i=0;i<10;++i)f(detailIds[i],detailNames[i],0,1,0);
    choice("analogueLabRange","Analogue Lab Range",{"Calibrated","Studio","Vintage"},0);
    f("ampHold","Amp envelope hold",0,8,0);f("filterHold","Filter envelope hold",0,8,0);
    for(const char* prefix:{"amp","filter"})for(const char* phase:{"Attack","Decay","Release"})f((juce::String(prefix)+phase+"Curve").toRawUTF8(),(juce::String(prefix)+" "+phase+" contour").toRawUTF8(),-1,1,0);
    f("osc1Pan","Oscillator A pan",-1,1,0);f("osc2Pan","Oscillator B pan",-1,1,0);f("subPan","Sub pan",-1,1,0);f("noisePan","Noise pan",-1,1,0);f("concertPitch","Concert pitch A4",400,480,440);
    // Append new parameters so existing host parameter indices stay stable.
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"noiseMode",1},"Noise Playback Mode",juce::StringArray{"Random per note","Free","Retrigger"},0));
    for(int slot=0;slot<16;++slot)f(SpaceInfinityProcessor::flexibleDepthId(9,slot).toRawUTF8(),"Amp envelope assignment amount",-1,1,.25f);
    for(int source:{3,4,5,9})for(int slot=0;slot<16;++slot)flag(SpaceInfinityProcessor::modulationPolarityId(source,slot).toRawUTF8(),"Modulation bidirectional",false);
    for(int source=4;source<8;++source)for(int slot=0;slot<3;++slot)choice(SpaceInfinityProcessor::modulationPolarityId(source,slot,true).toRawUTF8(),"Modulation polarity",{"Legacy","Unidirectional","Bidirectional"},0);
    choice("chorusEngine","Chorus engine",{"Classic","Dimension"},0);choice("dimensionMode","Dimension voicing",{"I - Gentle","II - Wide","III - Lush","IV - Ensemble"},1);f("dimensionWidth","Dimension width",0,1.5f,1);f("dimensionTone","Dimension tone",0,1,.6f);f("oscMelt","Oscillator Melt",0,1,0);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"pitchUpLimit",1},"Pitch wheel up limit",0,24,24));p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"pitchDownLimit",1},"Pitch wheel down limit",0,24,24));
    choice("outputSafety","Output safety",{"Legacy soft clip","Clean headroom"},0);
    f("filterVowel","Formant vowel A E I O U",0,4,0);
    f("filterMorph","Filter LP BP HP morph",0,1,0);
    f("sampleLoopFade","Sample loop crossfade ms",0,500,0);
    f("sampleCloudMix","Sample granular blend",0,1,0);
    f("sampleSmear","Sample diffusion",0,1,0);
    f("sampleDarken","Sample texture warmth",0,1,0);
    flag("grainFreeze","Freeze grain position",false);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sampleOctave",1},"Sampler octave",-4,4,0));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"grainOctave",1},"Granular layer octave",-4,4,0));
    f("soundLife","Voice life",0,1,0);
    f("oscTransition","Oscillator transition blend",0,1,0);
    f("oscTransitionTime","Oscillator transition seconds",.005f,8,1);
    f("oscTransitionCurve","Oscillator transition curve",-1,1,0);
    choice("oscTransitionDirection","Oscillator transition direction",{"A to B","B to A"},0);
    choice("characterFilterMode","Character filter override",{"Use original filter","Notch","All-pass","24 dB HP","24 dB BP","Formant vowels","Comb +","Comb -","LP / BP / HP morph"},0);
    flag("sampleOscEnabled","Sample oscillator layer",false);
    flag("sampleStereo","Preserve imported stereo",false);
    flag("sampleFidelity","Full-range sample playback",false);
    f("sampleGain","Sample gain",-60,12,0);
    f("presetReferenceGain","Preset reference gain",-48,24,0);
    f("labWarmth","Lab Warmth",0,1,0);f("labMovement","Lab Movement",0,1,0);f("labVariation","Lab Variation",0,1,0);flag("distFollowCutoff","Distortion follows main cutoff",false);
    for(auto id:{"gateVolSource","gateCutSource","gateResSource","gatePanSource"})p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id,1},id,0,11,0));
    f("gateCutDepth","Gate cutoff amount",-1,1,0);f("gateResDepth","Gate resonance amount",-1,1,0);f("gatePanDepth","Gate pan amount",-1,1,0);f("gateFilterCutoff","Gate filter cutoff",20,20000,20000);f("gateFilterRes","Gate filter resonance",0,.95f,.1f);choice("gateFilterType","Gate filter type",{"Low-pass","Band-pass","High-pass"},0);flag("gateFilterOn","Gate filter",false);
    flag("gateSync","Gate tempo sync",true);f("gateHz","Gate rate Hz",.01f,40,2);flag("gateVelPWM","Gate velocity to PWM",false);flag("gatePitchRate","Gate note pitch to rate",false);flag("gateMidiShapes","Gate MIDI shape selection",false);

    SpaceStackFx::appendParameters(p);
    // New arp IDs append after the complete existing host inventory.
    flag("tranceArpEnabled","Trance arpeggiator enabled",false);juce::StringArray arpNames;for(const auto& pattern:infinity::trancearp::patterns)arpNames.add(pattern.name);
    choice("tranceArpPreset","Trance arp phrase",arpNames,0);flag("tranceArpLatch","Trance arp hold",false);
    choice("tranceArpClock","Trance arp clock",{"Host grid","Key restart"},0);f("tranceArpSwing","Trance arp swing",0,.5f,0);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"tranceArpSeed",1},"Trance arp generator seed",1,65535,1));
    f("tranceArpVariation","Trance arp variation",0,1,.4f);choice("tranceArpNoteMode","Trance arp harmony",{"Phrase intervals","Held chord"},0);flag("tranceArpCustom","Trance arp edited phrase",false);
    // Append after all released IDs: legacy host automation keeps its index.
    choice("echoShapeMode","Delay repeat shape",{"Off","Gate","Fade","Swell"},0);
    f("echoLengthL","Delay repeat left length",.005f,4,.18f);f("echoLengthR","Delay repeat right length",.005f,4,.18f);
    choice("echoLengthSyncL","Delay repeat left length sync",{"Milliseconds","1/64","1/32","1/16","1/8","1/4","1/2","1 bar"},0);
    choice("echoLengthSyncR","Delay repeat right length sync",{"Milliseconds","1/64","1/32","1/16","1/8","1/4","1/2","1 bar"},0);
    flag("echoLengthLink","Link delay repeat lengths",true);f("echoSoftness","Delay repeat edge softness",0,1,.25f);
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sampleSemitone",1},"Sampler semitone",-12,12,0));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"grainSemitone",1},"Granular layer semitone",-12,12,0));
    choice("noiseAttackType","Noise attack sound",{"Continuous noise","Click","Wood knock","Hard tap","Stick","Rim"},0);
    f("noisePitch","Noise attack pitch",-24,24,0);
    for(int lfo=0;lfo<3;++lfo)f(("lfoBendRange"+juce::String(lfo)).toRawUTF8(),"LFO extended curve range",1,3,1);
    p.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"labVoiceStereo",1},"Lab Voice Stereo",0.0f,1.0f,0.0f));
    flag("softUnison","Soft unison distribution",false);
    f("lowWeight","Low Weight",0,1,0);
    f("samplePan","Sample pan",-1,1,0);
    flag("ensembleUnison","Ensemble unison",false);
    flag("padEnvelopeRange","12 second pad envelopes",false);
    f("airHighPass","Air noise high-pass",0,14000,0);
    flag("airPink","Pink continuous noise",false);
    f("sampleTune","Sample fine tune",-50,50,0);
    flag("samplePitchMod","Apply pitch modulation to samples",false);
    // Append: keep every existing host parameter index unchanged.
    f("signatureVoicing","Signature Sound",0,1,0);
    // 0.9.26: optional extensions, appended to preserve host automation IDs.
    f("filterKeyTrack","Filter keyboard tracking",0,1,0);
    choice("filter2Mode","Secondary serial filter",{"Off","High-pass","Low-pass","Band-pass"},0);
    f("filter2Cutoff","Secondary filter cutoff",20,16000,180);
    f("filter2Res","Secondary filter resonance",0,1,0);
    for(int oscillator=1;oscillator<=2;++oscillator){
        const auto id="osc"+juce::String(oscillator);
        const auto name="Oscillator "+juce::String(oscillator)+" ";
        flag((id+"LayerEnv").toRawUTF8(),(name+"layer envelope").toRawUTF8(),false);
        flag((id+"WarpLayer").toRawUTF8(),(name+"warp follows layer envelope").toRawUTF8(),false);
        f((id+"LayerAttack").toRawUTF8(),(name+"layer attack").toRawUTF8(),.0015f,8,.015f);
        f((id+"LayerDecay").toRawUTF8(),(name+"layer decay").toRawUTF8(),.0015f,8,.3f);
        f((id+"LayerSustain").toRawUTF8(),(name+"layer sustain").toRawUTF8(),0,1,1);
        f((id+"LayerRelease").toRawUTF8(),(name+"layer release").toRawUTF8(),.003f,12,.2f);
        f((id+"DriftCents").toRawUTF8(),(name+"voice drift (cents)").toRawUTF8(),0,5,0);
        f((id+"WarpEnvDepth").toRawUTF8(),(name+"warp envelope depth").toRawUTF8(),0,1,1);
    }
    f("freeMacro3","Assignable macro 4",0,1,0);
    for(int slot=0;slot<16;++slot)f(("freeMacroDepth3_"+juce::String(slot)).toRawUTF8(),"Assignable macro 4 depth",-1,1,1);
    f("bodyDensity","Body Density",0,1,0);
    return p;
}
template<class T> T exp2OrUnity(T exponent) noexcept {return exponent==T(0)?T(1):std::exp2(exponent);}
float osc(double x,int wave){ if(x<0||x>=1)x-=std::floor(x); switch(wave){case 1:return x<0.48?1.0f:-1.0f;case 2:return std::sin(float(juce::MathConstants<double>::twoPi*x));case 3:return float(4*std::abs(x-0.5)-1);default:return float(2*x-1);} }
}
juce::String SpaceInfinityProcessor::eqId(int band,const char* field){
    return "eq"+juce::String(band)+field;
}
juce::StringArray SpaceInfinityProcessor::filterNames(bool originalOnly){juce::StringArray names{"Classic LP","Resonant LP","High-pass","Band-pass","24 dB LP","Analogue ZDF","Acid Resonant","Notch","All-pass","24 dB HP","24 dB BP","Formant vowels","Comb +","Comb -","LP / BP / HP morph"};if(originalOnly)while(names.size()>7)names.remove(7);return names;}
juce::StringArray SpaceInfinityProcessor::oscillatorWaves(bool follow){
    juce::StringArray names{"Saw","Pulse","Sine","Triangle","Narrow Pulse","Wide Pulse","Rounded Saw","Folded Sine","Double Sine","Rectified","Vowel Ah","Vowel Oh","Vowel Ee","Reed","Hollow Reed","Brass","Soft Brass","Organ","Drawbar","Glass","Bell","Metal","Sync Rise","Sync Fall","Bent Ramp","Steps","Buzz","Octave Saw","Fifth Stack","Sub Harmonics","Custom Wavetable","303 Saw","303 Square","Acid Pulse","Acid Resonant Saw","Acid Squelch","Acid Bite","Parabolic","Skew Triangle","Trapezoid","Four-Step","Eight-Step","Odd Saw","Even Harmonics","Triple Saw","Seventh Stack","Reese Core","Super Pulse","String Resonator","Clavinet Reed","FM Edge","Comb Sweep"};
    if(follow)names.insert(0,"Follow Osc 1");
    return names;
}
float SpaceInfinityProcessor::warpedSample(double position,int shape,int mode,float amount,float modulator){
    if(amount==0.0f||mode==0)return oscillatorSample(position,shape);
    if(mode==1||mode==4)return oscillatorSample(position+modulator*amount*1.5,shape);
    const double phase=position-std::floor(position);
    if(mode==2){
        const double mirror=1.0-std::abs(phase*2.0-1.0);
        return oscillatorSample(phase+(mirror-phase)*amount,shape);
    }
    const double split=0.5+0.45*amount;
    const double mapped=phase<split?0.5*phase/split:0.5+0.5*(phase-split)/(1.0-split);
    return oscillatorSample(mapped,shape);
}
namespace {
const std::vector<float>& builtinTableBank(){
    static const auto bank=[]{
        std::vector<float> data(size_t(51*17*512));
        for(int w=0;w<52;++w){if(w==30)continue;const int family=w>30?w-1:w;
            for(int frame=0;frame<17;++frame){float peak=0,mean=0;const float morph=float(frame)/16;auto* table=data.data()+(family*17+frame)*512;
                for(int i=0;i<512;++i){const double x=double(i)/512;float sample=0;
                    if(w<30){const double warped=x+.12*morph*std::sin(x*juce::MathConstants<double>::twoPi);sample=(1-morph*.45f)*SpaceInfinityProcessor::oscillatorSample(warped,w)+morph*.45f*SpaceInfinityProcessor::oscillatorSample(x*2+(w%3)*.07, (w+1)%30);}
                    else if(w>=37){const int type=w-37;
                        for(int h=1;h<=64;++h){const float k=float(h);float amplitude=0,shift=0;
                            switch(type){
                                case 0:amplitude=(h%2?1:-1)/(k*k);break;
                                case 1:amplitude=std::sin(k*juce::MathConstants<float>::pi*(.22f+.15f*morph))/(k*k);break;
                                case 2:amplitude=std::sin(k*juce::MathConstants<float>::pi*.5f)*std::sin(k*(.20f+.15f*morph))/(k*k);break;
                                case 3:case 4:{const int steps=type==3?4:8;amplitude=h%steps?1/k:-(steps-1)/k;break;}
                                case 5:amplitude=h%2?1/k:0;shift=.3f*morph*k;break;
                                case 6:amplitude=h==1?.65f:h%2==0?1/k:0;break;
                                case 7:amplitude=(1+.6f*std::cos(k*2.0944f+.6f*morph))/k;break;
                                case 8:amplitude=(h%3==0?.8f:0)+(h%5==0?.45f:0);amplitude=(amplitude+(h==1?1:0))/std::sqrt(k);break;
                                case 9:amplitude=(.3f+.7f*std::sin(k*(.13f+.28f*morph)))/k;break;
                                case 10:amplitude=std::sin(k*juce::MathConstants<float>::pi*(.3f+.12f*morph))*(1+.65f*std::cos(k*1.31f))/k;break;
                                case 11:amplitude=std::exp(-k*(.06f+.12f*morph))*(1+.6f*std::cos(k*1.7f))/std::sqrt(k);break;
                                case 12:amplitude=(h%2?1:-.35f)*std::exp(-k*.065f)/std::pow(k,.7f);break;
                                case 13:amplitude=std::exp(-std::pow((k-(2+12*morph))/3,2))+.3f/k;shift=k*.7f;break;
                                case 14:amplitude=(.12f+.88f*std::pow(.5f+.5f*std::cos(k*(.4f+1.4f*morph)),4))/k;break;
                            }
                            sample+=amplitude*std::exp(-k*.05f*morph)*std::sin(float(x*juce::MathConstants<double>::twoPi*h)+shift);
                        }
                    }
                    else{const int type=w-31;const float duty=type==1?.5f:type==2?.12f+.28f*morph:.35f;
                        for(int h=1;h<=48;++h){float a=1.0f/h;if(type==1)a=h%2?1.0f/h:0;if(type==2)a=std::sin(juce::MathConstants<float>::pi*h*duty)/h;
                            const float centre=2+10*morph;const float peakBand=std::exp(-std::pow((h-centre)/1.7f,2.0f));a*=std::exp(-float(h)*(.012f+.075f*morph));
                            if(type>=3)a*=1+(type-1)*1.2f*peakBand;
                            sample+=a*std::sin(float(x*juce::MathConstants<double>::twoPi*h)+(type==5?h*.17f:0));}
                        if(type==4||type==5)sample=.8f*std::tanh(sample*(1.3f+2*morph))+.2f*morph*std::sin(float(x*juce::MathConstants<double>::twoPi*(type==4?3:5)));}
                    table[i]=sample;mean+=sample/512;}
                for(int i=0;i<512;++i){table[i]-=mean;peak=std::max(peak,std::abs(table[i]));}if(peak>0)for(int i=0;i<512;++i)table[i]/=peak;
            }
        }return data;
    }();
    return bank;
}
const std::vector<float>& builtinMipBank(){
    const auto& bank=builtinTableBank();
        static const auto mips=[&]{
            std::vector<float> data(size_t(51*17*9*512));juce::dsp::FFT fft(9);
            for(int shape=0;shape<51;++shape)for(int frame=0;frame<17;++frame){
                std::array<float,1024> spectrum{};const auto* original=bank.data()+(shape*17+frame)*512;
                std::copy(original,original+512,spectrum.begin());fft.performRealOnlyForwardTransform(spectrum.data());
                for(int level=0;level<9;++level){auto filtered=spectrum;const int harmonics=256>>level;
                    for(int bin=harmonics+1;bin<=256;++bin){filtered[size_t(bin*2)]=0;filtered[size_t(bin*2+1)]=0;}
                    fft.performRealOnlyInverseTransform(filtered.data());auto* target=data.data()+((shape*17+frame)*9+level)*512;std::copy(filtered.begin(),filtered.begin()+512,target);
                }
            }return data;
        }();
    return mips;
}
#if defined(__aarch64__) || defined(_M_ARM64)
// Shared immutable adjacent value/difference pairs for all existing mips.
 // Eagerly generated off the audio thread. No changed bandwidth or interpolation.
const std::vector<infinity::PackedBuiltinFrame>& diagnosticPackedAllBank(){
    static const auto packed=[]{
        const auto& mip=builtinMipBank();
        std::vector<infinity::PackedBuiltinFrame> frames(size_t(51*17));
        for(size_t i=0;i<frames.size();++i)frames[i].prepare(mip.data()+i*9*512);
        return frames;
    }();
    return packed;
}
// Restore exact C12 production mip-zero layout; all-mip research must
// be explicitly initialized by the offline diagnostic setter.
const std::vector<infinity::PackedMip0Frame>& builtinPackedMip0Bank(){
    static const auto packed=[]{
        const auto& mip=builtinMipBank();
        std::vector<infinity::PackedMip0Frame> frames(size_t(51*17));
        for(size_t i=0;i<frames.size();++i)frames[i].prepare(mip.data()+i*9*512);
        return frames;
    }();
    return packed;
}
#endif
#if defined(__x86_64__) || defined(_M_X64)
const std::vector<uint64_t>& diagnosticPackedX64Bank(){
    static const auto packed=[]{
        const auto& mip=builtinMipBank();
        std::vector<uint64_t> dst(mip.size());
        for(size_t i=0;i<mip.size();++i){
            const float a=mip[i],delta=mip[(i&~size_t(511))|((i+1)&511)]-a;
            uint32_t x,y;std::memcpy(&x,&a,4);std::memcpy(&y,&delta,4);
            dst[i]=uint64_t(x)|(uint64_t(y)<<32);
        }
        return dst;
    }();
    return packed;
}
#endif
}
void SpaceInfinityProcessor::useCandidate13ForTesting(int mode){
#if defined(__aarch64__) || defined(_M_ARM64)
    if(mode==2||mode==5)(void)diagnosticPackedAllBank(); // outside processBlock only
#endif
    candidate13Probe.store(mode,std::memory_order_relaxed);
    candidate13StackFrames=candidate13TapFrames=0;candidate13FamilyFrames={};
}
// Diagnostic switch is called only while the processor is stopped.
void SpaceInfinityProcessor::useCandidate14ForTesting(int mode){
    mode=juce::jlimit(0,4,mode);
#if defined(__x86_64__) || defined(_M_X64)
    // Native C14b same-binary ABBA showed both packed paths slower than
    // prior adjacent interpolation. Do not construct the packed bank for
    // production/default mode 0. The experimental modes remain explicit.
    candidate14PackedBank=useAvx2Saw&&mode>=2?diagnosticPackedX64Bank().data():nullptr;
#endif
    candidate14PackedFrames=candidate15SawPacketFrames=candidate15TablePacketFrames=0;
    candidate14Mode.store(mode,std::memory_order_relaxed);
}
float SpaceInfinityProcessor::oscillatorFrameSample(double phase,int wave,float position,double phaseIncrement,bool bandlimited,bool forceTable,float lodHint){
    wave=juce::jlimit(0,51,wave);if(wave==30)return 0;position=juce::jlimit(0.0f,1.0f,position);
    if(bandlimited&&wave>=4&&wave<=9){static const auto physical=infinity::PhysicalWaveBank::build();return physical->sample(phase,wave,position,phaseIncrement,lodHint);}
    if(position==0&&wave<30&&!(bandlimited&&(wave>=3||forceTable)))return oscillatorSample(phase,wave);
    const auto& bank=builtinTableBank();
    const int family=wave>30?wave-1:wave;
    const float framePosition=position*16;
    const int firstFrame=juce::jmin(15,int(framePosition));
    const float frameMix=framePosition-firstFrame;
    const double x=((phase>=0&&phase<1)?phase:phase-std::floor(phase))*512;
    const int index=int(x),i=index&511,j=(i+1)&511;
    const float phaseMix=float(x-index);
    const auto sampleTable=[&](const float* table){return table[i]+phaseMix*(table[j]-table[i]);};
    if(phaseIncrement!=0&&(wave>=37||(bandlimited&&(wave>=3||position>0||forceTable)))){
        if(std::abs(phaseIncrement)>=.5)return 0;
        // Existing Clean VCO quality also bandlimits scanned and harmonic-rich families.
        // Raw/legacy reads remain exact when quality is disabled.
        const auto& mips=builtinMipBank();
        const float lod=juce::jlimit(0.0f,8.0f,lodHint>=0?lodHint:float(std::log2(juce::jmax(1.0,std::abs(phaseIncrement)*1024))));
        const int low=int(lod);
        const float lodMix=lod-low;
        const auto frameValue=[&](int frame){
            const auto* table=mips.data()+((family*17+frame)*9+low)*512;
            const float first=sampleTable(table);
            if(lodMix==0.0f)return first;
            return first+(sampleTable(table+512)-first)*lodMix;
        };
        const float first=frameValue(firstFrame);
        // Most unison stacks use a fixed frame. Avoid loading its neighbour for
        // every tap unless the wavetable position actually falls between them.
        if(frameMix==0.0f)return first;
        return first+(frameValue(firstFrame+1)-first)*frameMix;
    }
    const auto* table=bank.data()+(family*17+firstFrame)*512;
    const float first=sampleTable(table);
    if(frameMix==0.0f)return first;
    return first+(sampleTable(table+512)-first)*frameMix;
}
float SpaceInfinityProcessor::oscillatorSample(double phase,int wave){
    if(wave>=31)return oscillatorFrameSample(phase,wave,0);
    if(wave<4)return osc(phase,wave);
    static const auto tables=[]{
        std::array<std::array<float,512>,26> result{};
        constexpr float harmonics[][5]={
            {1,.52f,.11f,-.22f,-.25f},{1,-.52f,.11f,.22f,-.25f},{1,.32f,.12f,.04f,0},
            {1,0,-.62f,0,.2f},{.25f,1,.1f,.22f,0},{.1f,1,0,-.2f,.07f},
            {1,.18f,.74f,.55f,.17f},{1,.8f,.25f,.1f,.05f},{.45f,.2f,.23f,.7f,1},
            {1,0,.65f,0,.44f},{1,0,.24f,0,-.32f},{1,.64f,.48f,.32f,.22f},
            {1,.35f,.18f,.1f,.04f},{1,.5f,0,.22f,0},{1,.8f,.5f,.2f,0},
            {1,.05f,.4f,0,.45f},{1,.08f,-.35f,.08f,.65f},{.4f,.65f,-.6f,.4f,.56f},
            {1,-.7f,.45f,-.33f,.27f},{1,.72f,-.5f,.33f,-.25f},{1,-.35f,.14f,.14f,-.08f},
            {1,.3f,.16f,-.13f,-.22f},{1,.78f,.6f,.48f,.38f},{1,1,.33f,.5f,.2f},
            {1,.14f,.8f,.1f,.18f},{1,.24f,.08f,0,0}};
        for(size_t shape=0;shape<result.size();++shape){
            float peak=0.0f;
            for(size_t i=0;i<result[shape].size();++i){
                const double angle=juce::MathConstants<double>::twoPi*double(i)/512.0;
                for(size_t h=0;h<5;++h)
                    result[shape][i]+=harmonics[shape][h]*float(std::sin(angle*double(h+1)));
                peak=std::max(peak,std::abs(result[shape][i]));
            }
            for(auto& sample:result[shape])sample/=peak;
        }
        return result;
    }();
    const auto& table=tables[size_t(juce::jlimit(4,29,wave)-4)];
    const double index=(phase-std::floor(phase))*512.0;
    const auto left=size_t(index)&511;
    return table[left]+(table[(left+1)&511]-table[left])*float(index-std::floor(index));
}
SpaceInfinityProcessor::SpaceInfinityProcessor(const juce::File& presetDirectory,bool installIncludedBanks):juce::AudioProcessor(BusesProperties().withInput("Sidechain",juce::AudioChannelSet::stereo(),false).withOutput("Output",juce::AudioChannelSet::stereo(),true)),state(*this,&parameterUndo,"PARAMETERS",makeLayout()){
    useAvx2Saw=infinity::sawAvx2Available();
    useCandidate14ForTesting(0); // verified prior adjacent interpolation; no diagnostic bank
    for(size_t band=0;band<eqParameters.size();++band){
        const char* fields[]={"Frequency","Gain","Q"};
        for(size_t field=0;field<3;++field)
            eqParameters[band][field]=state.getRawParameterValue(eqId(int(band),fields[field]));
    }
    resetGateShapes();
    infinity::sampleread::FidelityReader::prepare();
    displayWavetable=std::make_shared<const infinity::Wavetable>(wavetable);
    writerRenderTable={displayWavetable,infinity::CustomTableQuality::build(wavetable)};
    publishMediaSnapshot(true);
    state.getParameter("analogueUpgrade")->setValueNotifyingHost(1.0f);
    state.getParameter("ampTimed")->setValueNotifyingHost(1.0f);
    oscillatorFrameSample(0.0,31,0);
    oscillatorFrameSample(0.0,4,0,.001,true); // Prepare the 102 authored basic frames before audio.
    oscillatorFrameSample(0.0,37,0,.001,true); // Prepare FFT mipmaps off the audio callback.
#if defined(__aarch64__) || defined(_M_ARM64)
    (void)builtinPackedMip0Bank(); // Immutable packed coefficients; off audio thread.
#endif
    oscillatorSample(0.0,4); // Initialise lookup tables before audio processing.
    for(size_t i=0;i<macroValues.size();++i){
        const auto suffix=juce::String(int(i));
        macroValues[i]=state.getRawParameterValue("macro"+suffix);
        for(int slot=0;slot<3;++slot){
            macroRoutes[i][size_t(slot)]=state.getRawParameterValue(macroRouteId(int(i),slot,false));
            macroDepths[i][size_t(slot)]=state.getRawParameterValue(macroRouteId(int(i),slot,true));
        }
    }
    for(int source=4;source<8;++source)
        for(int slot=0;slot<3;++slot){
            macroRoutes[size_t(source)][size_t(slot)]=state.getRawParameterValue(modulationRouteId(source,slot,false));
            macroDepths[size_t(source)][size_t(slot)]=state.getRawParameterValue(modulationRouteId(source,slot,true));
        }
    for(int source=4;source<8;++source)for(int slot=0;slot<3;++slot)dynamicPolarities[size_t(source-4)][size_t(slot)]=state.getRawParameterValue(modulationPolarityId(source,slot,true));
    for(auto& phase:displayedLfoPhase)phase.store(0.0f);
    for(int lfo=0;lfo<3;++lfo){
        for(int point=0;point<17;++point)
            designerPoints[size_t(lfo)][size_t(point)]=state.getRawParameterValue(lfoPointId(lfo,point));
        const char* advanced[]{"Phase","Delay","Rise","Smooth","Direction","Mono","Triplet","Dotted","Host","Loopback"};for(int j=0;j<10;++j)designerAdvanced[size_t(lfo)][size_t(j)]=state.getRawParameterValue(lfoParameterId(lfo,advanced[j]));
        designerCurveEnabled[size_t(lfo)]=state.getRawParameterValue(lfoParameterId(lfo,"CurveEnabled"));
        designerCurveCount[size_t(lfo)]=state.getRawParameterValue(lfoParameterId(lfo,"CurveCount"));
        designerBendRange[size_t(lfo)]=state.getRawParameterValue("lfoBendRange"+juce::String(lfo));
        for(int point=0;point<33;++point){const auto n=juce::String(point);designerX[size_t(lfo)][size_t(point)]=state.getRawParameterValue(lfoParameterId(lfo,"X")+n);designerY[size_t(lfo)][size_t(point)]=state.getRawParameterValue(lfoParameterId(lfo,"Y")+n);designerBend[size_t(lfo)][size_t(point)]=state.getRawParameterValue(lfoParameterId(lfo,"Bend")+n);}
        const char* fields[]={"Speed","Sync","Bars","Mode"};
        designerEnabled[size_t(lfo)]=state.getRawParameterValue(lfoParameterId(lfo,"Enabled"));
        for(size_t i=0;i<4;++i)
            designerControls[size_t(lfo)][i]=state.getRawParameterValue(lfoParameterId(lfo,fields[i]));
    }
    decodeSample(juce::MemoryBlock{BinaryData::Orbital_Choir_Ah_Chord_F2_wav,
                  BinaryData::Orbital_Choir_Ah_Chord_F2_wavSize}, choirAh);
    decodeSample(juce::MemoryBlock{BinaryData::Ethereal_Choir_Ooh_C3_wav,
                  BinaryData::Ethereal_Choir_Ooh_C3_wavSize}, choirOoh);
    for(size_t i=0;i<extraSamples.size();++i){int bytes=0;const auto* data=BinaryData::getNamedResource(extraSampleSources[i].resource,bytes);
        if(data&&bytes>0)decodeSample(juce::MemoryBlock(data,size_t(bytes)),extraSamples[i]);}
    for(size_t i=0;i<factorySamples.size();++i){int bytes=0;const auto* data=BinaryData::getNamedResource(factorySampleZones[i].resource,bytes);if(data&&bytes>0)decodeSample(juce::MemoryBlock(data,size_t(bytes)),factorySamples[i],true);}
    juce::StringArray categories,creators,tags;for(int i=0;i<presetNames().size();++i){categories.add(presetCategory(i));creators.add(presetCreator(i));tags.add(presetTags(i));}
    for(int i=0;i<7;++i){eqTypes[size_t(i)]=state.getRawParameterValue("eqMode"+juce::String(i));eqSlopes[size_t(i)]=state.getRawParameterValue("eqSlope"+juce::String(i));}
    for(int i=0;i<16;++i)gateParameters[size_t(i)]=state.getRawParameterValue("gateStep"+juce::String(i));
    library=std::make_unique<PresetLibrary>(presetNames(),categories,presetDirectory,-1,1000,creators,tags,true);
    {juce::Result r=juce::Result::ok();if(installIncludedBanks||presetDirectory==juce::File{})r=ensureBundledPresets();else{int bytes=0;const auto* data=ExtraBankData::getNamedResource("FactoryRetirement_json",bytes);if(data&&bytes>0)r=library->retireBundled(juce::JSON::parse(juce::String::fromUTF8(data,bytes)));}if(r.failed())bundledPresetError=r.getErrorMessage();}
    spaceStack=std::make_unique<SpaceStackFx>(state);spaceStack->onStructureChange=[this]{syncSuiteLatency();updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));};
    spaceStack->setModulationHost(this);
    initialiseWorkflow();
    startImpulseWorker();
    (void)infinity::NoiseTransients::instance();
    loadPreset(0);
    state.copyState();
    parameterUndo.clearUndoHistory();
}
juce::String SpaceInfinityProcessor::motionPointId(int index){return "motionPoint"+juce::String(index);}
juce::StringArray SpaceInfinityProcessor::macroNames(){return {"Energy","Width","Space","Shape"};}
juce::String SpaceInfinityProcessor::macroRouteId(int macro,int slot,bool depth){
    auto id=(depth?"macroDepth":"macroRoute")+juce::String(macro);
    if(slot>0)id+="_"+juce::String(slot);
    return id;
}
juce::String SpaceInfinityProcessor::modulationRouteId(int source,int slot,bool depth){
    if(source<4)return macroRouteId(source,slot,depth);
    return juce::String(depth?"modDepth":"modRoute")+juce::String(source)+"_"+juce::String(slot);
}
juce::String SpaceInfinityProcessor::lfoParameterId(int lfo,const char* field){
    if(lfo==0&&juce::String(field)=="Bars")return "motionBars";
    return "designerLfo"+juce::String(lfo+1)+field;
}
juce::String SpaceInfinityProcessor::lfoPointId(int lfo,int point){
    return lfo==0?motionPointId(point):"designerLfo"+juce::String(lfo+1)+"Point"+juce::String(point);
}
juce::StringArray SpaceInfinityProcessor::macroTargets(){
    return {"Off","Cutoff","Detune","Reverb","Attack","Drive","Delay","Chorus","Layer mix","Release","Resonance","Noise","Osc 1 Width","Osc 2 Width","Output","Decay","Sustain","Motion Depth","LFO 1 Speed","Vibrato Depth","Analogue","LFO 2 Speed","LFO 3 Speed","Wavetable Scan","Gate Depth","Pitch","Osc 1 Warp","Osc 2 Warp"};
}
juce::StringArray SpaceInfinityProcessor::motionNames(){
    return {"Slow Rise","Rise and Fall","Rise into Gate","Late Bloom","Long Fall","Soft Pulse",
        "Double Swell","Triple Swell","Terraces","Descending Steps","Peak Hold","Dip and Return",
        "Quick Strike","Reverse Pull","Saw Rise","Saw Fall","Alternating Gates","Syncopated","Wave Train","Final Lift"};
}
studio::EditableCurve SpaceInfinityProcessor::lfoCurve(int lfo) const {
    studio::EditableCurve c;const auto n=size_t(juce::jlimit(0,2,lfo));const bool free=designerCurveEnabled[n]->load()>.5f;
    const float bendRange=readParameter(designerBendRange[n]);
    c.count=free?juce::jlimit(2,33,int(designerCurveCount[n]->load())):17;
    for(int i=0;i<c.count;++i){const auto j=size_t(i);c.x[j]=free?designerX[n][j]->load():float(i)/16;c.y[j]=free?designerY[n][j]->load():designerPoints[n][j]->load();c.bend[j]=free?designerBend[n][j]->load()*bendRange:0;}if(!free){for(int i=1;i<c.count-1;){const float expected=c.y[size_t(i-1)]+(c.y[size_t(i+1)]-c.y[size_t(i-1)])*(c.x[size_t(i)]-c.x[size_t(i-1)])/(c.x[size_t(i+1)]-c.x[size_t(i-1)]);if(std::abs(expected-c.y[size_t(i)])<.000001f){for(int j=i;j<c.count-1;++j){c.x[size_t(j)]=c.x[size_t(j+1)];c.y[size_t(j)]=c.y[size_t(j+1)];}--c.count;}else ++i;}}return c;
}
float SpaceInfinityProcessor::lfoCurveValue(int lfo,double phase) const {return lfoCurve(lfo).value(float(phase));}
void SpaceInfinityProcessor::enableLfoCurve(int lfo){
    const auto id=[lfo](const char* field){return lfoParameterId(lfo,field);};
    if(state.getRawParameterValue(id("CurveEnabled"))->load()>.5f)return;
    const auto set=[this](const juce::String& key,float value){auto* a=state.getParameter(key);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(value));a->endChangeGesture();};
    const auto c=lfoCurve(lfo);for(int i=0;i<c.count;++i){const auto n=juce::String(i);set(id("X")+n,c.x[size_t(i)]);set(id("Y")+n,c.y[size_t(i)]);set(id("Bend")+n,0);}set(id("CurveCount"),float(c.count));set(id("CurveEnabled"),1);
}
void SpaceInfinityProcessor::loadMotionShape(int index){loadLfoShape(0,index);}
void SpaceInfinityProcessor::loadLfoShape(int lfo,int index){
    static const std::vector<float> curves[]={
        {0,.12f,.35f,.66f,1},{0,.18f,.80f,1,.58f,.20f,0},{0,.08f,.18f,.42f,.72f,1},
        {0,0,.04f,.14f,.44f,1},{1,.85f,.59f,.28f,0},{.25f,.42f,.70f,.84f,.70f,.42f,.25f},
        {0,.65f,.10f,1,.26f,0},{0,.58f,.04f,.76f,.12f,1,0},
        {0,.15f,.15f,.39f,.39f,.70f,.70f,1},{1,.80f,.80f,.54f,.54f,.28f,.28f,0},
        {0,.33f,1,1,1,.64f,.1f},{.92f,.63f,.22f,.04f,.30f,.67f,.92f},
        {0,1,.43f,.18f,.08f,0},{0,.10f,.20f,.48f,1,.16f,0},
        {0,.95f,.03f,.95f,.03f,1,0},{1,.04f,.92f,.04f,.92f,0},
        {1,1,0,0,.55f,.55f,0,0,1},{0,.85f,.85f,0,.3f,0,1,.2f,0},
        {.50f,.90f,.50f,.10f,.50f,.90f,.50f,.10f,.50f},{.08f,.12f,.10f,.18f,.36f,.68f,1}};
    if(lfo<0||lfo>=3||index<0||index>=int(std::size(curves)))return;
    state.getParameter(lfoParameterId(lfo,"CurveEnabled"))->setValueNotifyingHost(0);
    const auto& curve=curves[index];
    for(int i=0;i<17;++i){
        const float x=float(i)*float(curve.size()-1)/16.0f;
        const auto left=std::min(size_t(x),curve.size()-2);
        const float value=curve[left]+(curve[left+1]-curve[left])*(x-float(left));
        state.getParameter(lfoPointId(lfo,i))->setValueNotifyingHost(value);
    }
}
juce::StringArray SpaceInfinityProcessor::sourceNames(){
    juce::StringArray names{"Synth", "Choir Ah", "Choir Ooh", "Imported WAV", "Granular WAV"};
    for(const auto& sample:extraSampleSources)names.add(sample.name);for(const auto* name:factoryInstrumentNames)names.add(name);return names;
}
void SpaceInfinityProcessor::publishMediaSnapshot(bool samplesChanged){
    // Constructor or serialized sample/table writer only. Payload copies,
    // reference counts and all final destruction remain off the audio thread.
    if(samplesChanged)writerSampleMedia=std::make_shared<const SampleRenderState>(
        SampleRenderState{importedSample,importedAssets,importedRegions,sampleRevision});
    auto snapshot=std::make_unique<const MediaRenderState>(MediaRenderState{writerSampleMedia,writerRenderTable});
    if(!mediaMailbox)mediaMailbox=std::make_unique<infinity::RealtimeMediaMailbox<MediaRenderState>>(std::move(snapshot));
    else mediaMailbox->publish(std::move(snapshot));
}
int SpaceInfinityProcessor::factoryZoneForSource(int source,int note,float velocity,
    const std::vector<infinity::samplemap::Region>* regions)const{
    const auto& map=regions?*regions:importedRegions;
    if(userSample(source)&&!map.empty())return infinity::samplemap::select(map,note,velocity);
    if(source<21)return -1;int best=-1,distance=1000;for(size_t i=0;i<factorySampleZones.size();++i){const auto& zone=factorySampleZones[i];if(zone.instrument!=source-21||zone.layer!=juce::jmin(zone.layers-1,int(velocity*zone.layers)))continue;const int delta=std::abs(note-zone.root);if(delta<distance){best=int(i);distance=delta;}}return best;
}
int SpaceInfinityProcessor::rootForSource(int source,int zone,int importedRoot)const{if(userSample(source)&&zone>=0)return renderMedia->sample->regions[size_t(zone)].root+60-importedRoot;return zone>=0?factorySampleZones[size_t(zone)].root:source==1?41:source==2?48:source>=5&&source<21?extraSampleSources[size_t(source-5)].root:importedRoot;}
juce::Result SpaceInfinityProcessor::decodeSample(const juce::MemoryBlock& bytes, Sample& sample,bool keepStereo){
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(
        new juce::MemoryInputStream(bytes, false), true));
    if(!reader || reader->numChannels < 1 || reader->numChannels > 2
       || reader->sampleRate < 8000 || reader->sampleRate > 192000
       || reader->lengthInSamples < 2 || reader->lengthInSamples > 30 * reader->sampleRate)
        return juce::Result::fail("Choose a mono or stereo WAV up to 30 seconds.");
    juce::AudioBuffer<float> decoded(2, static_cast<int>(reader->lengthInSamples));
    if(!reader->read(&decoded,0,decoded.getNumSamples(),0,true,true))
        return juce::Result::fail("Could not read the WAV.");
    for(int ch=0;ch<decoded.getNumChannels();++ch)for(int i=0;i<decoded.getNumSamples();++i)if(!std::isfinite(decoded.getSample(ch,i)))return juce::Result::fail("The WAV contains invalid non-finite sample data.");
    sample.audio->setSize(1,decoded.getNumSamples());
    sample.audio->copyFrom(0,0,decoded,0,0,decoded.getNumSamples());
    if(reader->numChannels == 2){
        sample.audio->addFrom(0,0,decoded,1,0,decoded.getNumSamples());
        sample.audio->applyGain(0.5f);
    }
    if(keepStereo)*sample.audio=std::move(decoded);
    sample.sampleRate = reader->sampleRate;
    const auto embeddedRoot=reader->metadataValues.getValue("MidiUnityNote",{});
    sample.embeddedRoot=embeddedRoot.isNotEmpty()?juce::jlimit(0,127,embeddedRoot.getIntValue()):-1;
    sample.view.samples=sample.audio->getNumSamples();sample.view.rate=sample.sampleRate;sample.view.channels=keepStereo?int(reader->numChannels):sample.audio->getNumChannels();
    const float onsetThreshold=juce::jmax(.000001f,sample.audio->getMagnitude(0,sample.audio->getNumSamples())*.01f);
    int onset=0;for(;onset<sample.audio->getNumSamples()-1;++onset){float peak=0;for(int ch=0;ch<sample.audio->getNumChannels();++ch)peak=juce::jmax(peak,std::abs(sample.audio->getSample(ch,onset)));if(peak>=onsetThreshold)break;}
    sample.view.onset=float(onset)/juce::jmax(1,sample.audio->getNumSamples()-1);
    auto overview=std::make_shared<WaveformOverview>();
    for(int bin=0;bin<8192;++bin){const int begin=int(int64_t(bin)*sample.view.samples/8192),end=juce::jmax(begin+1,int(int64_t(bin+1)*sample.view.samples/8192));float lo=0,hi=0;for(int ch=0;ch<sample.audio->getNumChannels();++ch)for(int i=begin;i<juce::jmin(end,sample.view.samples);++i){const float v=sample.audio->getSample(ch,i);lo=juce::jmin(lo,v);hi=juce::jmax(hi,v);}overview->low[size_t(bin)]=lo;overview->high[size_t(bin)]=hi;}
    sample.overview=std::move(overview);
    for(int bin=0;bin<512;++bin){
        float low=0,high=0;for(int i=bin*16;i<(bin+1)*16;++i){low=juce::jmin(low,sample.overview->low[size_t(i)]);high=juce::jmax(high,sample.overview->high[size_t(i)]);}
        sample.view.low[size_t(bin)]=low;sample.view.high[size_t(bin)]=high;
    }
    return juce::Result::ok();
}
juce::Result SpaceInfinityProcessor::importSample(const juce::File& file,bool cleanStart){
    constexpr auto maxBytes = 16 * 1024 * 1024;
    juce::MemoryBlock bytes;
    const bool mapped=file.hasFileExtension("sfz");
    if(!mapped&&(file.getSize() > maxBytes || !file.loadFileAsData(bytes) || bytes.getSize() > maxBytes))
        return juce::Result::fail("Choose a readable WAV up to 16 MB.");
    Sample next;
    std::vector<MappedAsset> assets;std::vector<infinity::samplemap::Region> regions;
    const auto result = mapped?readSampleMap(file,assets,regions):decodeSample(bytes,next,true);
    if(result.failed())return result;
    const int importedRoot=next.embeddedRoot>=0?next.embeddedRoot:60;
    const double mappedRelease=mapped?regions.front().release:-1;
    if(cleanStart)loadPreset(0);
    auto archive=makeSampleArchive(std::move(bytes),assets,regions);
    {
        const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        std::swap(importedSample,next);
        sampleArchive.swap(archive);
        importedAssets.swap(assets);importedRegions.swap(regions);
        ++sampleRevision;publishMediaSnapshot(true);
    }
    const auto set=[this](const char* id,float value){auto* a=state.getParameter(id);a->setValueNotifyingHost(a->convertTo0to1(value));};
    set("sampleStereo",1);
    if(cleanStart){
        for(auto id:{"compEnabled","delayEnabled","reverbEnabled","chorusEnabled","flangerEnabled","phaserEnabled","gateEnabled","pumpEnabled","eqEnabled","convolverEnabled","distEnabled","analogueLabEnabled","levelMatch","sampleOscEnabled","sampleCloudMix","sampleSmear","sampleDarken","sampleReverse","sampleLoop","ampLong","ampHold","ampVelocity","filterEnvAmount","filterInputDrive","drive","noiseLevel","subLevel","analogueCharacter","soundLife","presetTrim","sampleGain","sampleOctave","grainOctave","sampleSemitone","grainSemitone","masterOctave","pitchBend","pitchEnvAmount","motionDepth","lfodepth","sampleStart","echoShapeMode","noiseAttackType","noisePitch"})set(id,0);
        set("sampleFidelity",1);set("outputSafety",1);set("gain",1);set("routeA",0);set("sampleEnd",1);set("attack",0);set("ampSustain",1);set("release",.01f);set("voiceMode",0);set("engineMode",1);set("osc1Pan",0);
        state.state.setProperty("presetKey","IMPORTED",nullptr);state.state.setProperty("presetDisplayName",file.getFileNameWithoutExtension(),nullptr);
        resetVoicesRequested.store(true);
    }
    state.state.setProperty("sampleName",file.getFileName(),nullptr);
    if(mapped){set("sampleFidelity",1);set("sampleLoop",1);set("sampleLoopFade",5);
        const double releaseSeconds=mappedRelease;
        if(releaseSeconds>=0){set("ampLong",releaseSeconds>1?1:0);set("release",float(releaseSeconds/(releaseSeconds>1?3:1)));}
    }
    state.getParameter("sampleRoot")->setValueNotifyingHost(state.getParameter("sampleRoot")->convertTo0to1(float(importedRoot)));
    state.getParameter("source")->setValueNotifyingHost(state.getParameter("source")->convertTo0to1(3.0f));
    if(cleanStart)captureComparisonBaseline();
    return juce::Result::ok();
}
void SpaceInfinityProcessor::prepareToPlay(double sampleRate,int maxSamples){
    renderOversampling=economyRequested?2:processingOversampling;
    if(economyRequested){if(!economyOversampling)economyOversampling=std::make_unique<juce::dsp::Oversampling<float>>(2,1,juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,true,true);}
    else economyOversampling.reset();
    saturationLevelMatch.prepare(renderOversampling*sampleRate);repeatShaper.prepare(renderOversampling*sampleRate);
    levelMatchActive=false;levelMatchEnergy=levelMatchReference=0;levelMatchGain=1;levelMatchSamples=0;
    tableScanPrimed=false;for(auto& smoother:tableScanSmoothing)smoother.reset(sampleRate*renderOversampling,.01);
    detunePrimed=false;
    unisonRateRamps={};
    globalDetuneSmoothing.reset(sampleRate*renderOversampling,.012);
    filterLevelMatch.prepare(sampleRate*renderOversampling);coreDrive.reset(sampleRate*renderOversampling,.01);coreDrive.setCurrentAndTargetValue(param("drive"));inputDriveSmoothing.reset(sampleRate*renderOversampling,.01);inputDriveSmoothing.setCurrentAndTargetValue(state.getRawParameterValue("filterInputDrive")->load());
    maximumHostBlock=std::max(1,maxSamples);
    suiteSidechain.setSize(2,maximumHostBlock);suiteMidi.ensureSize(262144);spaceStack->prepare(sampleRate,maximumHostBlock);
    activeOversampler().initProcessing(size_t(maximumHostBlock));activeOversampler().reset();
    highRateMidi.ensureSize(262144);
    sidechainHigh.setSize(1,maximumHostBlock*renderOversampling);
    outputSafetyLimiter.prepare(sampleRate,maximumHostBlock);
    syncSuiteLatency();
    sr=sampleRate*renderOversampling;maxSamples=maximumHostBlock*renderOversampling;
#if defined(__x86_64__) || defined(_M_X64)
    if(useAvx2Saw){postVoiceBank={};postVoiceBank.prepare(sr);}
#endif
    lowWeight.prepare(sr,param("lowWeight"));
    inputMidi.ensureSize(262144);receivedMidi.ensureSize(262144);receivedMidi.clear();
    convolver.prepare({sr,(juce::uint32)std::max(1,maxSamples),2});
    convolutionHasHistory=false;
    convolutionDry.setSize(2,std::max(1,maxSamples));
    convolutionWet.reset(sr,.03);convolutionWet.setCurrentAndTargetValue(studioSignalFlow.load()&&param("convolverEnabled")>.5f?param("convolverMix"):0);

    prepareWorkflow(sr);
    eqState={};
    previousOutputGain=param("gain")*juce::Decibels::decibelsToGain(param("presetTrim")+param("presetReferenceGain"));
    analogueAmount.reset(sr,0.04);
    analogueAmount.setCurrentAndTargetValue(param("engineMode")>.5f?0:param("analogueCharacter"));
    signatureCoefficients.prepare(sr);signatureAmount.reset(sr,.030);
    bodyDensityAmount.reset(sr,.025);bodyDensityAmount.setCurrentAndTargetValue(sampleOriginal.load(std::memory_order_relaxed)?0.f:param("bodyDensity"));
    signatureAmount.setCurrentAndTargetValue(param("engineMode")>.5f||sampleOriginal.load(std::memory_order_relaxed)?0:param("signatureVoicing"));
    analogueCutoff.reset(sr,.02);
    analogueCutoff.setCurrentAndTargetValue(param("cutoff"));
    labVoiceStereo.reset(sr,.025);
    labVoiceStereo.setCurrentAndTargetValue(param("engineMode")<.5f&&param("analogueLabEnabled")>.5f
        ?.35f*param("labVoiceStereo"):0.0f);
    analogueLabRange.reset(sr,.025);analogueLabRange.setCurrentAndTargetValue(param("engineMode")<.5f&&param("analogueLabEnabled")>.5f?param("analogueLabRange"):0);
    labMakeup.reset(sr,.025);labMakeup.setCurrentAndTargetValue(param("engineMode")<.5f&&param("analogueLabEnabled")>.5f?juce::Decibels::decibelsToGain(-6.0f*param("labWarmth")):1.0f);
    analogueResonance.reset(sr,.02);
    analogueResonance.setCurrentAndTargetValue(param("res"));
    juce::dsp::ProcessSpec spec{sr,(juce::uint32)std::max(maxSamples,1),2};chorus.prepare(spec);chorus.setRate(0.25f);chorus.setDepth(0.38f);chorus.setCentreDelay(9);chorus.setFeedback(0.1f);chorus.setMix(param("chorus"));reverb.setSampleRate(sr);auto wetOnlyParams=reverb.getParameters();reverbDryGain.reset(sr,.01);reverbDryGain.setCurrentAndTargetValue(studioSignalFlow.load()?1-(param("reverbEnabled")>.5f?juce::jlimit(0.f,.8f,param("reverb"))*.65f:0):wetOnlyParams.dryLevel*2);wetOnlyParams.dryLevel=0;reverb.setParameters(wetOnlyParams);reverb.setSampleRate(sr);
    flanger.prepare(spec);
    flanger.setRate(0.23f);
    flanger.setDepth(0.28f);
    flanger.setCentreDelay(1.2f);
    flanger.setFeedback(0.58f);
    phaser.prepare(spec);
    phaser.setRate(0.32f);
    phaser.setDepth(0.66f);
    phaser.setCentreFrequency(750.0f);
    phaser.setFeedback(0.42f);
    flangerActive=phaserActive=false;
    delayL.setMaximumDelayInSamples(int(sr*2)+8);delayR.setMaximumDelayInSamples(int(sr*2)+8);
    delayL.prepare({sr,(juce::uint32)std::max(maxSamples,1),1});delayR.prepare({sr,(juce::uint32)std::max(maxSamples,1),1});delayL.reset();delayR.reset();
    crossoverLow.prepare(spec); crossoverLow.setCutoffFrequency(180.0f);
    crossoverHigh.prepare(spec); crossoverHigh.setCutoffFrequency(2600.0f);
    alignLow.prepare(spec); alignLow.setCutoffFrequency(2600.0f);
    alignLow.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
    for(auto& band:bandCompressors){band.prepare(spec);band.setAttack(9);band.setRelease(110);}
    delaySamples.reset(sr,0.07);
    delaySamples.setCurrentAndTargetValue(float(sr*.375));
    delayWet.reset(sr,0.025);delayWet.setCurrentAndTargetValue(!studioSignalFlow.load()||param("delayEnabled")>.5f?param("delay"):0);
    distortion.prepare(sr);studioCompressor.prepare(sr);studioDelay.prepare(sr);rhythm.prepare(sr);
    echoWet.reset(sr,.025);echoWet.setCurrentAndTargetValue(studioSignalFlow.load()&&param("delayEnabled")>.5f?param("echoMix"):0);irLevel.reset(sr,.025);irLevel.setCurrentAndTargetValue(studioSignalFlow.load()?juce::Decibels::decibelsToGain(param("irOutput")):1);
    studioCompWet.reset(sr,.025);studioCompWet.setCurrentAndTargetValue(param("compMix"));
    bandMix.reset(sr,0.025);bandMix.setCurrentAndTargetValue(studioSignalFlow.load()?(param("compEnabled")>.5f&&(param("compMode")>.5f?param("compMix")>.0001f:param("compAmount")>.001f)?1.f:0.f):(param("compAmount")>.001f?1.f:0.f));
    delayToneL=delayToneR=0;
    realtimeKeyboard.resetWhenStopped();tranceArp.reset();arpeggiatedMidi.ensureSize(65536);
    dimensionChorus.prepare(sr);oscillatorMeltAmount.reset(sr,.03);oscillatorMeltAmount.setCurrentAndTargetValue(param("oscMelt"));
    delayBpm=120;freeNoiseState=0x57a3c9e1u;freeNoiseMemory=0;
    airCutoffSmoothing.reset(sr,.035);
    airFilterMix.reset(sr,.025);
    pinkNoiseMix.reset(sr,.025);
    sampleTuneRatio.reset(sr,.012);
    sampleTuneRatio.setCurrentAndTargetValue(std::exp2(double(param("sampleTune"))/1200.));
    pinkNoiseMix.setCurrentAndTargetValue(param("airPink"));
    constexpr float pinkCutoffs[]{50,340,2200,14000};
    for(size_t i=0;i<pinkNoisePoles.size();++i)
        pinkNoisePoles[i]=1.f-std::exp(-juce::MathConstants<float>::twoPi*pinkCutoffs[i]/float(sr));
    const float airCutoff=param("airHighPass");
    airCutoffSmoothing.setCurrentAndTargetValue(1.f-std::exp(-juce::MathConstants<float>::twoPi*juce::jlimit(20.f,14000.f,airCutoff)/float(sr)));
    airFilterMix.setCurrentAndTargetValue(airCutoff>=20.f?1.f:0.f);
    for(auto& peak:outputChannelPeaks)peak.store(0.f,std::memory_order_relaxed);
    scopeWrite.store(0);scopeStereo.reset();sustainPedal={};pedalHeld={};midiBendPosition=0;pitchBend.reset(sr,.006);pitchBend.setCurrentAndTargetValue(juce::jlimit(-param("pitchDownLimit"),param("pitchUpLimit"),param("pitchBend")));
    for(size_t i=0;i<voices.size();++i){auto& v=voices[i];v={};sampleVoiceState[i]={};v.calibration=VoiceCalibration::forVoice(int(i));
        v.drift.reset(0x83af71u+uint32_t(i)*7193u);
        const auto phase=[&]{return .5+.5*double(v.drift.random());};v.phaseA.main()=phase();v.phaseB.main()=phase();
        for(auto& position:v.phaseA.extras())position=phase();for(auto& position:v.phaseB.extras())position=phase();
        v.idleRateA=v.idleRateB=220/sr;
    } lfoPhase=0; clock=0;
    for(auto& filter:*characterFilters)filter={};
    heldNotes={};noteOrder=0;monoGlideValid=false;monoGlideIdle=0;voiceMode=int(param("voiceMode"));
    designerPhase={};designerAge={};designerMemory={};
    for(auto& phase:displayedLfoPhase)phase.store(0.0f);
}
void SpaceInfinityProcessor::noteOn(int note,float velocity,int source,int root,int channel){
    const int zone=factoryZoneForSource(source,note+int(param("masterOctave"))*12+(source!=0?int(param("sampleOctave"))*12+int(param("sampleSemitone")):0)+(userSample(source)&&!renderMedia->sample->regions.empty()?int(param("sampleRoot"))-60:0),velocity,&renderMedia->sample->regions);
    if(userSample(source)&&!renderMedia->sample->regions.empty()&&zone<0)return;
    const Sample* sample=&audioSampleForSource(source,zone);
    if(source != 0 && sample->audio->getNumSamples() < 2)return;
    auto* found=&voices[0];
    if(voiceMode==0)for(auto& v:voices)if(!v.active){found=&v;break;}
    if(voiceMode==0&&found->active)found=&*std::min_element(voices.begin(),voices.end(),[voiced=circuitVoicing.load(std::memory_order_relaxed)](const Voice& a,const Voice& b){if(voiced){if(a.released!=b.released)return a.released;if(a.released&&a.env!=b.env)return a.env<b.env;}return a.age<b.age;});
    const bool monoPrevious=voiceMode==1&&monoGlideValid&&monoGlideChannel==channel&&monoGlideSource==source;
    const bool legatoPrevious=voiceMode==2&&found->active&&!found->released&&found->channel==channel&&found->source==source;
    const bool glideFromPrevious=(monoPrevious||legatoPrevious)&&param("glideTime")>0;
    const double retainedPitch=monoPrevious?monoGlidePitch:found->pitch;
    const auto retainedA=found->phaseA,retainedB=found->phaseB;
    const auto retainedPhase=retainedA.main(),retainedPhase2=retainedB.main();
    const float oldL=(found->active||found->retireRemaining>0)?found->lastL:0,oldR=(found->active||found->retireRemaining>0)?found->lastR:0;
    const auto retainedDrift=found->drift;
    const auto calibration=found->calibration;
    const auto foundSlot=size_t(found-voices.data());
    *found={};
    // Sample-only processors are unreachable for source==0. Reset them
    // before every sample/granular voice start, including slot reuse after
    // synth or sample media changes. Do not clear 37 KiB of cold state
    // every time an ordinary synth note is triggered.
    if(source!=0)sampleVoiceState[foundSlot]={};
    for(auto& filter:(*characterFilters)[foundSlot])filter.reset();found->calibration=calibration;
#if defined(__x86_64__) || defined(_M_X64)
    if(useAvx2Saw)postVoiceBank.resetNote(int(found-voices.data()));
#endif
    const bool freeRunning=(source==0||param("sampleOscEnabled")>.5f)&&param("analogueUpgrade")>.5f;
    if(freeRunning){found->phaseA=retainedA;found->phaseB=retainedB;found->drift=retainedDrift;}
    if(param("declickEnabled")>.5f){found->tailL=oldL;found->tailR=oldR;found->declickLength=found->declickRemaining=juce::jmax(1,int(sr*(param("subEnabled")>.5f&&param("subLevel")>0&&(source==0||param("sampleOscEnabled")>.5f)?.004:.0015)));}
    found->active=true;found->pitch=glideFromPrevious?retainedPitch:note;found->glideStart=found->pitch;found->glideProgress=glideFromPrevious?0:1;found->note=note;found->channel=channel;found->velocity=velocity;found->age=++clock;found->noiseState=uint32_t(found->age)*747796405u+2891336453u;
    if(found->noiseState==0)found->noiseState=1;
    if(!freeRunning)found->drift.reset(found->noiseState^0x9e3779b9u);
    if(!freeRunning&&(source==0||param("sampleOscEnabled")>.5f)&&param("engineMode")<.5f&&param("analogueCharacter")>0.0f){
        const auto phase=[found]{return 0.5+0.5*double(found->drift.random());};
        found->phaseA.main()=phase();
        found->phaseB.main()=phase();
        for(auto& position:found->phaseA.extras())position=phase();
        for(auto& position:found->phaseB.extras())position=phase();
    }
    if((source==0||param("sampleOscEnabled")>.5f)&&param("manualUnison")>.5f){
        static constexpr const char* oscillatorPhaseIds[2][3]{
            {"osc1PhaseReset","osc1Phase","osc1Rand"},{"osc2PhaseReset","osc2Phase","osc2Rand"}};
        for(int osc=0;osc<2;++osc){
            const auto& ids=oscillatorPhaseIds[osc];if(param(ids[0])>.5f)continue;
            const double start=param(ids[1]),randomness=param(ids[2]);
            auto phase=[&]{const double x=start+randomness*(.5+.5*found->drift.random());return x-std::floor(x);};
            (osc==0?found->phaseA.main():found->phaseB.main())=phase();
            auto extras=osc==0?found->phaseA.extras():found->phaseB.extras();for(auto& x:extras)x=phase();
        }
    }
    const auto resetOscillatorPhase=[&](const char* resetId,const char* phaseId,
                                        double& phase,auto extraPhases){
        if(param(resetId)<=.5f)return;
        const double start=param(phaseId);
        phase=start-std::floor(start);
        extraPhases.fill(phase);
    };
    resetOscillatorPhase("osc1PhaseReset","osc1Phase",found->phaseA.main(),found->phaseA.extras());
    resetOscillatorPhase("osc2PhaseReset","osc2Phase",found->phaseB.main(),found->phaseB.extras());
    if(param("ensembleUnison")>.5f&&(source==0||param("sampleOscEnabled")>.5f)){
        const bool manual=param("manualUnison")>.5f;
        const char* counts[]{"osc1Unison","osc2Unison"};
        const char* stacks[]{"osc1Stack","osc2Stack"};
        const char* resets[]{"osc1PhaseReset","osc2PhaseReset"};
        const char* randomness[]{"osc1Rand","osc2Rand"};
        const char* blends[]{"osc1Blend","osc2Blend"};
        const char* detunes[]{"osc1Detune","osc2Detune"};
        const int requestedWarmthProbe=warmEnsembleProbe.load(std::memory_order_relaxed);
        for(int osc=0;osc<2;++osc){
            const int count=int(param(counts[osc]));
            const int warmthProbe=infinity::WarmEnsembleProbe::atDetune(requestedWarmthProbe,requestedWarmthProbe>=4?param(detunes[osc]):0.f);
            if(count<2)continue;
            infinity::UnisonSettings settings;
            settings.stack=manual?int(param(stacks[osc])):0;
            auto& phase=osc==0?found->phaseA.main():found->phaseB.main();
            auto extras=osc==0?found->phaseA.extras():found->phaseB.extras();
            const double start=freeRunning&&param(resets[osc])<=.5f
                               ?(osc==0?retainedPhase:retainedPhase2):phase;
            const float randomAmount=param(randomness[osc]),blend=param(blends[osc]);
            for(int group=0;group<settings.groups();++group)for(int tap=0;tap<count;++tap){
                const int slot=group*count+tap;
                const int spatialTap=infinity::EnsembleUnison::tapForSlot(tap,count);
                const double randomUnit=randomAmount>0?double(found->drift.random()):0.;
                const double offset=warmthProbe
                    ?infinity::WarmEnsembleProbe::phaseOffset(spatialTap,count,group,osc,randomAmount,randomUnit,blend,warmthProbe)
                    :infinity::EnsembleUnison::phaseOffset(spatialTap,count,group,osc,randomAmount,randomUnit);
                const double position=start+offset;
                (slot==0?phase:extras[size_t(slot-1)])=position-std::floor(position);
            }
        }
    }

    if(int(param("noiseMode"))==2){found->noiseState=0x1d872b41u;found->noiseMemory=0;}
    found->noisePosition=0;found->noiseVariation=int(param("noiseMode"))==2?1.:.94+.12*double((int(param("noiseMode"))==1?freeNoiseState:found->noiseState)&65535)/65535.;
    found->source=source;found->sampleZone=zone;
    if(source != 0){
        if(userSample(source))found->sampleRevision=renderMedia->sample->revision;
        const int sampleRoot=rootForSource(source,zone,root);
        found->sampleStep=sample->sampleRate/sr*std::exp2((note-sampleRoot)/12.0);
        const int last=sample->audio->getNumSamples()-1-(source>=21&&zone>=0&&factorySampleZones[size_t(zone)].loopStart>0?int(sample->sampleRate*.1):0);
        found->sampleStart=juce::jlimit(0,last-1,int(param("sampleStart")*float(last)));
        found->sampleEnd=juce::jlimit(found->sampleStart+1,last,int(param("sampleEnd")*float(last)));
        found->sampleLoop=param("sampleLoop")>0.5f;found->sampleLoopStart=source>=21&&zone>=0?factorySampleZones[size_t(zone)].loopStart:0;
        updateSampleVoice(*found);
        if(param("sampleReverse")>0.5f){
            found->samplePosition=found->sampleEnd;
        }else found->samplePosition=found->sampleStart;
    }
}
void SpaceInfinityProcessor::selectMonoNote(int source,int root,bool retrigger){
    const auto selected=std::max_element(heldNotes.begin(),heldNotes.end(),
        [](const HeldNote& a,const HeldNote& b){return a.order<b.order;});
    auto& voice=voices.front();
    if(selected->order==0){voice.released=true;return;}
    const auto key=int(selected-heldNotes.begin());
    const int note=key%128, channel=key/128+1;
    const bool currentMedia=!userSample(voice.source)||voice.sampleRevision==renderMedia->sample->revision;
    if(voice.active&&!voice.released&&voice.note==note&&voice.channel==channel&&!retrigger&&currentMedia)return;
    if(voiceMode==2&&voice.active&&!voice.released&&voice.source==source&&currentMedia){
        voice.glideStart=voice.pitch;voice.glideProgress=param("glideTime")>0?0:1;
        voice.sampleStep*=std::exp2((note-voice.note)/12.0);
        voice.velocity=selected->velocity;
        voice.note=note;
        voice.channel=channel;
        return;
    }
    noteOn(note,selected->velocity,source,root,channel);
}
void SpaceInfinityProcessor::retireVoice(Voice& v){v.active=false;if(param("declickEnabled")>.5f){v.tailL=v.lastL;v.tailR=v.lastR;v.retireLength=v.retireRemaining=juce::jmax(1,int(sr*.003));}}
void SpaceInfinityProcessor::noteOff(int note,int channel){for(auto& v:voices) if(v.active&&v.note==note&&v.channel==channel)v.released=true;}
void SpaceInfinityProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){
    // Cover the host-rate rack, oversampler and safety limiter as well as the voice core.
    juce::ScopedNoDenormals noDenormals;
    if(b.getNumChannels()<2){b.clear();return;}
    receivedMidi.clear();receivedMidi.addEvents(midi,0,b.getNumSamples(),0);
    realtimeKeyboard.addUiAndObserveHost(midi,receivedMidi,b.getNumSamples());
    const auto arp=arpSettings();infinity::trancearp::Clock arpClock;
    if(arp.enabled)if(auto* head=getPlayHead())if(auto position=head->getPosition()){if(auto ppq=position->getPpqPosition()){arpClock.known=true;arpClock.ppq=*ppq;arpClock.playing=position->getIsPlaying();}if(auto bpm=position->getBpm())arpClock.bpm=*bpm;}
    tranceArp.process(receivedMidi,arpeggiatedMidi,b.getNumSamples(),sr/renderOversampling,arp,arpClock);
    const auto& renderingMidi=arpeggiatedMidi;
    auto renderEvent=renderingMidi.begin();
    const auto renderEnd=renderingMidi.end();
    spaceStack->beginBlock(getPlayHead());
    // Process bounded chunks if a host supplies more samples than it announced.
    for(int offset=0;offset<b.getNumSamples();){
        const bool assigned=flexibleAssigned.load(std::memory_order_relaxed);
        const int count=std::min(assigned?juce::jmin(64,maximumHostBlock):maximumHostBlock,b.getNumSamples()-offset);
        suiteForChunk=suiteProcessing()&&!sampleOriginal.load(std::memory_order_relaxed);
        // Modulated patches can split a large host block into 64-sample chunks.
        // Only clear the prefix read by this chunk, not the maximum-size buffers.
        sidechainHigh.clear(0,count*renderOversampling);
        if(suiteForChunk)suiteSidechain.clear(0,count);
        if(getBusCount(true)>0&&getBus(true,0)->isEnabled()){
            const auto input=getBusBuffer(b,true,0);
            if(suiteForChunk)for(int ch=0;ch<2;++ch)if(input.getNumChannels()>0)suiteSidechain.copyFrom(ch,0,input,juce::jmin(ch,input.getNumChannels()-1),offset,count);
            for(int i=0;i<count;++i){float v=0;for(int ch=0;ch<input.getNumChannels();++ch)v+=input.getSample(ch,offset+i)/float(input.getNumChannels());
                for(int phase=0;phase<renderOversampling;++phase)sidechainHigh.setSample(0,i*renderOversampling+phase,v);}
        }
        auto output=juce::dsp::AudioBlock<float>(b).getSubBlock(size_t(offset),size_t(count));output.clear();
        auto up=activeOversampler().processSamplesUp(output);
        float* channels[]{up.getChannelPointer(0),up.getChannelPointer(1)};
        juce::AudioBuffer<float> high(channels,2,int(up.getNumSamples()));
        highRateMidi.clear();
        if(suiteForChunk)suiteMidi.clear();
        // The input is ordered by sample position. Consume each event once,
        // including when flexible modulation splits a block into many chunks.
        while(renderEvent!=renderEnd&&(*renderEvent).samplePosition<offset+count){
            const auto event=*renderEvent;
            ++renderEvent;
            if(event.samplePosition<offset)continue;
            const auto message=event.getMessage();
            highRateMidi.addEvent(message,(event.samplePosition-offset)*renderOversampling);
            if(suiteForChunk)suiteMidi.addEvent(message,event.samplePosition-offset);
        }
        hostChunkSeconds=double(offset)*renderOversampling/sr;renderBlock(high,highRateMidi);activeOversampler().processSamplesDown(output);
        if(suiteForChunk&&!sampleOriginal.load(std::memory_order_relaxed)){float* hostChannels[]{output.getChannelPointer(0),output.getChannelPointer(1)};juce::AudioBuffer<float> hostAudio(hostChannels,2,count);spaceStack->process(hostAudio,suiteSidechain,suiteMidi,offset);const float target=suiteMasterTarget;hostAudio.applyGainRamp(0,count,previousOutputGain,target);previousOutputGain=target;const float peak=hostAudio.getMagnitude(0,count);auto old=outputPeak.load();while(peak>old&&!outputPeak.compare_exchange_weak(old,peak)){} }
        if(suiteForChunk&&param("outputSafety")<.5f)for(size_t ch=0;ch<output.getNumChannels();++ch)for(size_t n=0;n<output.getNumSamples();++n)output.setSample(int(ch),int(n),std::tanh(output.getSample(int(ch),int(n))));
        outputSafetyLimiter.process(output,param("outputSafety")>.5f);
        std::array<float,2> channelPeaks{};
        unsigned write=scopeWrite.load(std::memory_order_relaxed);
        for(int i=0;i<count;++i){const float l=b.getSample(0,offset+i),r=b.getSample(1,offset+i);channelPeaks[0]=juce::jmax(channelPeaks[0],std::abs(l));channelPeaks[1]=juce::jmax(channelPeaks[1],std::abs(r));scopeStereo.write(write,l,r);++write;}
        for(size_t ch=0;ch<2;++ch){auto previous=outputChannelPeaks[ch].load(std::memory_order_relaxed);while(channelPeaks[ch]>previous&&!outputChannelPeaks[ch].compare_exchange_weak(previous,channelPeaks[ch],std::memory_order_relaxed)) {}}
        scopeWrite.store(write,std::memory_order_release);offset+=count;
    }
}
void SpaceInfinityProcessor::renderBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi){
    // Read the selectors exactly once and use those same values for both the
    // eligibility test and the implementation. Concurrent parameter changes
    // cannot route new notes into a wrongly specialized callback.
    const infinity::renderdispatch::Snapshot dispatch{int(param("source")),int(param("osc1Warp")),int(param("osc2Warp")),
        candidate13Probe.load(std::memory_order_relaxed),
#if defined(__x86_64__) || defined(_M_X64)
        candidate14Mode.load(std::memory_order_relaxed),
#else
        0,
#endif
        candidate16Mode.load(std::memory_order_relaxed)};
    const int testMode=candidate17Mode.load(std::memory_order_relaxed);
    const bool fast=testMode!=1&&infinity::renderdispatch::eligible(dispatch,voices);
    if(testMode!=0){
        auto& count=fast?candidate17SpecializedFrames:candidate17GenericFrames;
        count+=uint64_t(b.getNumSamples());
    }
    if(fast)renderBlockImpl<true>(b,midi,dispatch);
    else renderBlockImpl<false>(b,midi,dispatch);
}
template<bool SynthOnly>
void SpaceInfinityProcessor::renderBlockImpl(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi,
                                             const infinity::renderdispatch::Snapshot& dispatch){
    renderMedia=&mediaMailbox->acquire();
    const auto& renderTable=renderMedia->table;
    const bool originalSample=sampleOriginal.load(std::memory_order_relaxed);
    const bool wideSampleSeamResearch=!SynthOnly&&candidate17SampleSeamMode.load(std::memory_order_relaxed);
    const bool studioFlow=studioSignalFlow.load(std::memory_order_relaxed),matchFilter=studioFlow&&param("levelMatch")>.5f,refined=studioFlow&&refinedSound.load(std::memory_order_relaxed);
    const float noiseMemoryCoefficient=float(1-std::pow(.9,96000/sr));
    const float airCutoff=param("airHighPass");
    airCutoffSmoothing.setTargetValue(1.f-std::exp(-juce::MathConstants<float>::twoPi*juce::jlimit(20.f,14000.f,airCutoff)/float(sr)));
    airFilterMix.setTargetValue(airCutoff>=20.f?1.f:0.f);
    pinkNoiseMix.setTargetValue(param("airPink"));
    const float noiseBandwidthGain=std::sqrt(float(renderOversampling)/2);
    juce::ScopedNoDenormals noDenormals;
    b.clear(); if(b.getNumChannels()<2)return;
    if(resetVoicesRequested.exchange(false)){bodyDensityAmount.setCurrentAndTargetValue(originalSample?0.f:param("bodyDensity"));signatureAmount.setCurrentAndTargetValue(param("engineMode")>.5f||originalSample?0:param("signatureVoicing"));tableScanPrimed=false;detunePrimed=false;for(auto& ramp:unisonRateRamps)ramp.reset();monoGlideValid=false;levelMatchActive=false;filterLevelMatch.reset();for(auto& v:voices)if(v.active)retireVoice(v);heldNotes={};sustainPedal={};pedalHeld={};noteOrder=0;}
    inputMidi.clear();inputMidi.addEvents(midi,0,b.getNumSamples(),0); // Notes always come from the player / DAW.
    for(const auto event:midi)if(event.samplePosition==0&&event.getMessage().isNoteOn())for(int i=0;i<3;++i)if(designerControls[size_t(i)][3]->load()>.5f){designerPhase[size_t(i)]=0;designerAge[size_t(i)]=0;}
    updateFlexibleRoutes();
    auto* left=b.getWritePointer(0);auto* right=b.getWritePointer(1);
    std::array<float,28> modulation{};
    for(size_t i=0;i<macroValues.size();++i){
        const float value=originalSample?0.f:macroValues[i]->load();
        for(size_t slot=0;slot<macroRoutes[i].size();++slot){
            const auto route=size_t(juce::jlimit(0,int(modulation.size()-1),int(macroRoutes[i][slot]->load())));
            modulation[route]+=value*macroDepths[i][slot]->load();
        }
    }

    if(auto* playHead=getPlayHead())
        if(auto position=playHead->getPosition())
            if(auto bpm=position->getBpm())
                if(*bpm>0.0)delayBpm=*bpm;
    std::array<studio::EditableCurve,3> curves{};
    std::array<double,3> lfoSteps{};
    std::array<studio::LfoTiming,3> timing{};std::array<bool,3> lfoMono{};std::array<float,3> loopback{};
    std::array<int,3> lfoModes{};
    std::array<bool,3> lfoEnabled{};
    for(size_t lfo=0;lfo<3;++lfo){
        const auto& control=designerControls[lfo];
        static constexpr double lengths[]{1,2,4,8,.5,.25,.125,.0625};
        const int division=juce::jlimit(0,7,int(readParameter(control[2])));
        lfoSteps[lfo]=control[1]->load()>.5f
            ?delayBpm/(240.0*sr*lengths[division]):readParameter(control[0])/sr;
        lfoModes[lfo]=int(control[3]->load());
        lfoEnabled[lfo]=!originalSample&&designerEnabled[lfo]->load()>.5f;
        if(lfoEnabled[lfo])curves[lfo]=lfoCurve(int(lfo));
        const auto& advanced=designerAdvanced[lfo];timing[lfo]={readParameter(advanced[0]),readParameter(advanced[1]),readParameter(advanced[2]),readParameter(advanced[3]),int(advanced[4]->load())};lfoMono[lfo]=advanced[5]->load()>.5f;loopback[lfo]=advanced[9]->load();
        if(control[1]->load()>.5f){if(advanced[6]->load()>.5f)lfoSteps[lfo]*=1.5;if(advanced[7]->load()>.5f)lfoSteps[lfo]/=1.5;}
        if(lfoModes[lfo]==0&&advanced[8]->load()>.5f)if(auto* playHead=getPlayHead())if(auto pos=playHead->getPosition()){
            if(control[1]->load()>.5f){if(auto ppq=pos->getPpqPosition()){designerPhase[lfo]=(*ppq+hostChunkSeconds*delayBpm/60)/(lengths[division]*4);if(advanced[6]->load()>.5f)designerPhase[lfo]*=1.5;if(advanced[7]->load()>.5f)designerPhase[lfo]/=1.5;}}
            else if(auto seconds=pos->getTimeInSeconds())designerPhase[lfo]=(*seconds+hostChunkSeconds)*readParameter(control[0]);
            const double cycle=timing[lfo].direction==2?2:1;designerPhase[lfo]=std::fmod(std::max(0.0,designerPhase[lfo]),cycle);
        }

    }
    std::array<studio::PreparedLfo,3> preparedLfos{};
    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])preparedLfos[lfo].prepare(curves[lfo],timing[lfo],sr);
    const auto advanceLfo=[&](size_t lfo,double& phase){
        const double end=timing[lfo].direction==2?2:1;phase+=lfoSteps[lfo];
        if(lfoModes[lfo]==2){if(phase>=end){if(loopback[lfo]>=0&&loopback[lfo]<1)phase=loopback[lfo]+std::fmod(phase-end,end-loopback[lfo]);else phase=end;}}
        else if(phase>=end)phase-=end;
    };
    struct DynamicRoute {size_t target=0;float depth=0.0f;int polarity=0;};
    std::array<std::array<DynamicRoute,3>,4> timeRoutes{};
    std::array<size_t,4> timeRouteCount{};
    if(!originalSample)for(size_t source=0;source<4;++source)
        for(size_t slot=0;slot<3;++slot){
            const DynamicRoute route{size_t(juce::jlimit(0,27,int(macroRoutes[source+4][slot]->load()))),
                macroDepths[source+4][slot]->load(),int(dynamicPolarities[source][slot]->load())};
            if(route.target>0&&route.depth!=0.f)timeRoutes[source][timeRouteCount[source]++]=route;
        }
    const auto routeDynamic=[&](auto& values,size_t source,float value){
        for(size_t i=0;i<timeRouteCount[source];++i){
            const auto& route=timeRoutes[source][i];
            values[route.target]+=route.depth*((route.polarity==2||(route.polarity==0&&route.target==25&&source<3))?value*2-1:value);
        }
    };
    bool voiceSpecificLfos=false;
    for(size_t lfo=0;lfo<3;++lfo)voiceSpecificLfos=voiceSpecificLfos||(lfoEnabled[lfo]&&lfoModes[lfo]!=0&&!lfoMono[lfo]);
    // Exact local control cohort reuse only if at least one expensive
    // envelope coefficient moves with an LFO, and the independent amp
    // envelope does not target any shared-control input.
    bool localControlLfoCost=false,localControlEnvelopeRoute=false;
    for(size_t source=0;source<4;++source)for(size_t i=0;i<timeRouteCount[source];++i){
        const auto t=timeRoutes[source][i].target;
        if(source<3&&lfoEnabled[source]&&(t==4||t==9||t==15))localControlLfoCost=true;
        if(source==3&&(t==4||t==9||t==15||t==16||t==2||t==8||t==12||t==13||t==10))
            localControlEnvelopeRoute=true;
    }
    auto fxModulation=modulation;
    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo]){float memory=designerMemory[lfo];const float value=designerAge[lfo]>0?memory:timing[lfo].output(curves[lfo],designerPhase[lfo],0,sr,memory);routeDynamic(fxModulation,lfo,value);}
    float currentEnvelope=0.0f;
    for(const auto& voice:voices)if(voice.active)currentEnvelope=std::max(currentEnvelope,voice.env);
    routeDynamic(fxModulation,3,currentEnvelope);
    const int speedTargets[]{18,21,22};
    for(size_t lfo=0;lfo<3;++lfo)
        lfoSteps[lfo]*=std::exp2(fxModulation[size_t(speedTargets[lfo])]*2.0f);

    const bool declick=param("declickEnabled")>.5f;
    const float ampScale=envelopeTimeScale(true);
    const float attack=juce::jlimit(0.0f,1.0f,param("attack")*std::exp2(modulation[4]*3))*ampScale;
    const float release=juce::jlimit(0.0f,1.0f,param("release")*std::exp2(modulation[9]*2))*ampScale;
    const float mix=juce::jlimit(0.0f,1.0f,param("mix")+0.4f*modulation[8]);
    const float detune=juce::jlimit(0.0f,0.04f,param("detune")+0.02f*modulation[2]);
    const float cutoff=param("cutoff")*std::exp2(modulation[1]*2);
    const float res=juce::jlimit(0.0f,0.95f,param("res")+0.4f*modulation[10]);
    const float lfoRate=juce::jlimit(0.1f,12.0f,param("lforate")*std::exp2(modulation[18]*2));
    const float lfoDepth=param("vibratoEnabled")>.5f?juce::jlimit(0.0f,1.0f,param("lfodepth")+0.5f*modulation[19]):0;
    const float drive=juce::jlimit(0.0f,1.0f,param("drive")+0.45f*modulation[5]);
    coreDrive.setTargetValue(drive);
    const bool timedEnvelope=param("ampTimed")>.5f;
    const bool upgraded=param("analogueUpgrade")>.5f;
    const float sustain=juce::jlimit(0.0f,1.0f,param("ampSustain")+0.5f*modulation[16]);
    const float attackStep=float(1.0/std::max(1.0,double(attack)*sr));
    const float legacyAttackStep=attack==0.0f?1.0f:float(1.0-std::exp(-double(attackStep)));
    const float decayStep=float(1.0/std::max(1.0,juce::jlimit(0.005,8.0,double(param("ampDecay"))*std::exp2(double(modulation[15])*2))*sr));
    const float releaseFactor=(release==0&&!declick)?0:float(std::exp(-1.0/(double(declick?juce::jmax(.0015f,release):release)*sr)));
    const float releaseFactorSub=declick?float(std::exp(-1.0/(double(juce::jmax(.006f,release))*sr))):releaseFactor;
    const float sampleWidth=studioFlow&&!originalSample?std::exp2(macroValues[1]->load()*(circuitVoicing.load(std::memory_order_relaxed)?.45f:.75f)):1;
    const bool sampleLayer=param("sampleOscEnabled")>.5f;const float sampleGain=juce::Decibels::decibelsToGain(param("sampleGain"));const bool sampleFidelity=param("sampleFidelity")>.5f,sampleStereo=param("sampleStereo")>.5f;
    const bool osc1Enabled=param("osc1Enabled")>.5f,osc2Enabled=param("osc2Enabled")>.5f;
    const int wave=int(param("wave"));
    const int waveChoice=int(param("osc2Wave"));
    const int secondWave=waveChoice==0?wave:waveChoice-1;
    const int warpEnvelope1=param("osc1WarpLayer")>.5f?3:int(param("osc1WarpEnvelope")),warpEnvelope2=param("osc2WarpLayer")>.5f?3:int(param("osc2WarpEnvelope"));
    const int warp1=SynthOnly?0:dispatch.warpA,warp2=SynthOnly?0:dispatch.warpB;
    const float filterKeyTrack=param("filterKeyTrack");
    const auto secondary=infinity::SecondaryFilterSettings::prepare(int(param("filter2Mode")),sr,param("filter2Cutoff"),param("filter2Res"));
    const auto layerA=infinity::LayerEnvelopeSettings::prepare(param("osc1LayerEnv")>.5f,sr,param("osc1LayerAttack"),param("osc1LayerDecay"),param("osc1LayerSustain"),param("osc1LayerRelease"));
    const auto layerB=infinity::LayerEnvelopeSettings::prepare(param("osc2LayerEnv")>.5f,sr,param("osc2LayerAttack"),param("osc2LayerDecay"),param("osc2LayerSustain"),param("osc2LayerRelease"));
    const float extensionDriftA=param("osc1DriftCents"),extensionDriftB=param("osc2DriftCents");
    const float warpEnvDepthA=param("osc1WarpEnvDepth"),warpEnvDepthB=param("osc2WarpEnvDepth");
    const float warpAmount1=juce::jlimit(0.0f,1.0f,param("osc1WarpAmount")+.5f*modulation[26]),warpAmount2=juce::jlimit(0.0f,1.0f,param("osc2WarpAmount")+.5f*modulation[27]);
    const double tune1=std::exp2(param("osc1Octave")+param("osc1Semitone")/12.0+param("osc1Tune")/1200.0);
    const double tune2=std::exp2(param("osc2Octave")+param("osc2Semitone")/12.0+param("osc2Tune")/1200.0);
    const int unison1=int(param("osc1Unison")),unison2=int(param("osc2Unison"));
    const float oscGainA=juce::Decibels::decibelsToGain(param("osc1Gain")),oscGainB=juce::Decibels::decibelsToGain(param("osc2Gain"));
    const bool sharedUnison=sharedUnisonReads.load(std::memory_order_relaxed);
    const int kernelProbeMode=SynthOnly?0:dispatch.kernelProbe;
    const int notePipelineMode=SynthOnly?0:dispatch.pipelineProbe;
#if defined(__x86_64__) || defined(_M_X64)
    const int packedMode=SynthOnly?0:dispatch.packedProbe;
    const auto* packedTableBank=candidate14PackedBank;
#endif
    // Diagnostic isolates each kernel family. Production mode 0 retains
    // C13 selection until actual evidence identifies which path to revert.
    const bool trackKernels=kernelProbeMode>=2;
#if defined(__aarch64__) || defined(_M_ARM64)
    // Actual C13 Mac native PCM gate failed on 8-saw and table WAV pairs
    // also differ. Keep all unverified new ARM kernel families diagnostic
    // only, fallback to established C12 production path and full tap count.
    const bool newSaw8=kernelProbeMode==2||kernelProbeMode==3;
    const bool newPulse8=kernelProbeMode==2||kernelProbeMode==4;
    const bool newPacked=kernelProbeMode==2||kernelProbeMode==5;
#else
    // Nine C13 native Windows ABBA cases were bit-identical, with
    // median mean gain 11.89%; retain the verified eight-tap saw path.
    const bool newSaw8=kernelProbeMode==0||kernelProbeMode==2||kernelProbeMode==3;
#endif
    const auto countKernel=[&](int taps,size_t family){if(trackKernels){++candidate13StackFrames;candidate13TapFrames+=uint64_t(taps);++candidate13FamilyFrames[family];}};

    const bool manualUnison=param("manualUnison")>.5f;
    std::array<infinity::UnisonSettings,2> unisonSettings;
    // Parameter names are static; constructing juce::Strings in renderBlock
    // would allocate/copy String storage on the real-time thread.
    static constexpr const char* unisonIds[2][5]{
        {"osc1UnisonMode","osc1Stack","osc1Detune","osc1Range","osc1Blend"},
        {"osc2UnisonMode","osc2Stack","osc2Detune","osc2Range","osc2Blend"}
    };
    for(size_t i=0;i<2;++i){
        const auto& ids=unisonIds[i];auto& u=unisonSettings[i];
        u.mode=int(param(ids[0]));u.stack=int(param(ids[1]));
        u.amount=param(ids[2]);u.range=param(ids[3]);u.blend=param(ids[4]);
    }
    const float wtSpread[]{param("osc1WTSpread"),param("osc2WTSpread")},warpSpread[]{param("osc1WarpSpread"),param("osc2WarpSpread")};
    const bool modernUnison=param("modernUnison")>.5f;
    const bool voiced=circuitVoicing.load(std::memory_order_relaxed);
    const float detuneA=modernUnison?param("osc1Detune")*.04f:detune*param("osc1Spread"),detuneB=modernUnison?param("osc2Detune")*.04f:detune*param("osc2Spread");
    const float spreadA=modernUnison?1:param("osc1Spread"),spreadB=modernUnison?1:param("osc2Spread"),blendA=param("osc1Blend"),blendB=param("osc2Blend");
    const float pitchVelocity=param("pitchEnvVelocity"),pitchAmount=param("pitchEnvAmount"),pitchAttack=param("pitchEnvAttack"),pitchDecay=param("pitchEnvDecay");
    const double glideSeconds=param("glideTime"),glideStep=glideSeconds>0?1.0/(glideSeconds*sr):1;
    const bool ensembleUnison=param("ensembleUnison")>.5f;
    const int requestedWarmthProbe=ensembleUnison?warmEnsembleProbe.load(std::memory_order_relaxed):0;
    const float bodyProbeA=infinity::WarmEnsembleProbe::bodyProbe(requestedWarmthProbe,unison1,unisonSettings[0].blend,unisonSettings[0].amount);
    const float bodyProbeB=infinity::WarmEnsembleProbe::bodyProbe(requestedWarmthProbe,unison2,unisonSettings[1].blend,unisonSettings[1].amount);
    const float midProbeA=infinity::WarmEnsembleProbe::midProbe(requestedWarmthProbe,unison1,unisonSettings[0].blend,unisonSettings[0].amount);
    const float midProbeB=infinity::WarmEnsembleProbe::midProbe(requestedWarmthProbe,unison2,unisonSettings[1].blend,unisonSettings[1].amount);
    const auto prepareStack=[&](auto& rates,int count,float amount,int oscillator){
        if(ensembleUnison){
            auto settings=unisonSettings[size_t(oscillator)];
            if(!manualUnison){
                settings.stack=0;
                if(!modernUnison)settings.amount=juce::jlimit(0.f,1.f,amount/.04f);
            }
            for(int group=0;group<settings.groups();++group)for(int tap=0;tap<count;++tap)
                rates[size_t(group*count+tap)]=infinity::EnsembleUnison::ratio(settings,infinity::EnsembleUnison::tapForSlot(tap,count),count,group,oscillator);
            return;
        }
        if(manualUnison){const auto& u=unisonSettings[size_t(oscillator)];for(int group=0;group<u.groups();++group)for(int i=0;i<count;++i)rates[size_t(group*count+i)]=u.ratio(i,count,group);return;}
        for(int i=0;i<count;++i){
            const double spread=count==1?0.0:2.0*i/(count-1)-1.0;
            rates[size_t(i)]=std::exp2(spread*amount*0.75);
        }
    };
    const auto& stackGeometry=unisonGeometry;
    const bool softUnison=param("softUnison")>.5f;
    std::array<int,2> unisonTopology{};
    const int detuneRampSamples=juce::jmax(1,int(sr*.012));
    const int topologyFadeLength=juce::jmax(1,int(sr*.004));
    const float inverseTopologyFade=1.f/float(topologyFadeLength);
    if(!detunePrimed)globalDetuneSmoothing.setCurrentAndTargetValue(detune);
    else globalDetuneSmoothing.setTargetValue(detune);
    detunePrimed=true;
    const auto& unisonRates1=unisonRateRamps[0].rates;
    const auto& unisonRates2=unisonRateRamps[1].rates;
    for(int oscillator=0;oscillator<2;++oscillator){const int count=oscillator==0?unison1:unison2;const auto& settings=unisonSettings[size_t(oscillator)];const float blend=oscillator==0?blendA:blendB;
        const int warmthProbe=infinity::WarmEnsembleProbe::atDetune(requestedWarmthProbe,settings.amount);
        const auto& geometry=unisonGeometry.caches[size_t(oscillator)].get(
            {count,settings.groups(),warmthProbe,oscillator,manualUnison,ensembleUnison,
             softUnison,voiced,blend,settings.blend},settings);
        const float stackDetune=oscillator==0?detuneA:detuneB;
        const infinity::UnisonTargetCache::Key key{double(count),double(manualUnison),double(ensembleUnison),double(modernUnison),double(settings.mode),double(settings.stack),double(settings.amount),double(settings.range),double(stackDetune)};
        const auto& targets=unisonTargetCaches[size_t(oscillator)].get(key,[&](auto& next){prepareStack(next,count,stackDetune,oscillator);});
        const int pitchTopology=count+(manualUnison?32*(1+settings.stack):0);
        unisonRateRamps[size_t(oscillator)].prepare(targets,geometry.total,pitchTopology,detuneRampSamples);
        unisonTopology[size_t(oscillator)]=pitchTopology+(softUnison?512:0)+(ensembleUnison?1024:0)+(warmthProbe*4096);
    }
    float noiseLevel=juce::jlimit(0.0f,1.0f,param("noiseLevel")+0.5f*modulation[11]);
    const int noiseType=int(param("noiseType")),noiseMode=int(param("noiseMode")),noiseAttackType=int(param("noiseAttackType"));
    const auto& noiseAttacks=infinity::NoiseTransients::instance();
    const double noisePitchRate=48000./sr*std::exp2(param("noisePitch")/12.);
    const double subRatio=std::exp2(param("subOctave"));static constexpr int subShapes[]{2,3,0,1,4,6};const int subShape=subShapes[juce::jlimit(0,5,int(param("subWave")))];
    const float cutoffSmoothing=float(1-std::exp(-1/(sr*.0015)));
    const float subGainSmoothing=float(-std::expm1(-1/(sr*.004)));
    const float width1=juce::jlimit(0.0f,1.0f,param("osc1Width")+0.5f*modulation[12]);
    const float width2=juce::jlimit(0.0f,1.0f,param("osc2Width")+0.5f*modulation[13]);
    const std::array<float,2> baseStackWidth{width1,width2};
    std::array<float,2> stackInverseNorm{},baseStackWidthGain{1,1},stackMinWeight{};
#if defined(__x86_64__) || defined(_M_X64)
    std::array<double,2> stackMaxSpread{};
#endif
    for(size_t i=0;i<stackGeometry.size();++i){
        const auto& geometry=stackGeometry[i];
        stackInverseNorm[i]=1.f/geometry.normalisation;
        stackMinWeight[i]=*std::min_element(geometry.weights.begin(),geometry.weights.begin()+geometry.total);
#if defined(__x86_64__) || defined(_M_X64)
        for(int k=0;k<geometry.total;++k)stackMaxSpread[i]=std::max(stackMaxSpread[i],std::abs(geometry.spread[size_t(k)]));
#endif
        if(voiced&&(i==0?unison1:unison2)>1)baseStackWidthGain[i]=1.f/std::sqrt(1+baseStackWidth[i]*baseStackWidth[i]*geometry.spreadPower);
    }
    const float filterScale=envelopeTimeScale(false);
    const float filterA=param("filterAttack")*filterScale,filterD=param("filterDecay"),
                filterS=param("filterSustain"),filterR=param("filterRelease")*filterScale;
    const bool independentWTPos=param("independentWTPos")>.5f;
    const float filterAmount=param("filterEnvAmount");
    const std::array<float,2> scanTargets{state.getRawParameterValue("wavetableScan")->load(),state.getRawParameterValue("osc2WTPos")->load()};
    for(int i=0;i<2;++i){if(!tableScanPrimed)tableScanSmoothing[size_t(i)].setCurrentAndTargetValue(scanTargets[size_t(i)]);else tableScanSmoothing[size_t(i)].setTargetValue(scanTargets[size_t(i)]);}
    tableScanPrimed=true;
    struct ScanRoute {int source=0;float depth=0,offset=0;bool bipolar=false,enabled=true;};
    std::array<std::array<ScanRoute,176>,2> scanRoutes{};std::array<int,2> scanRouteCounts{};
    std::array<std::array<ScanRoute,176>,2> levelRoutes{};std::array<int,2> levelRouteCounts{};
    const std::array<const std::atomic<float>*,2> levelRaw{state.getRawParameterValue("noiseLevel"),state.getRawParameterValue("subLevel")};
    const std::array<const std::atomic<float>*,2> scanRaw{state.getRawParameterValue("wavetableScan"),state.getRawParameterValue("osc2WTPos")};
    if(changedFlexibleCount>0&&!originalSample)for(size_t index=0;index<flexibleValue.size();++index){
        const int target=flexibleValue[index].target.load(std::memory_order_relaxed);if(target<0)continue;
        const auto* raw=flexibleTargetList[size_t(target)].raw;int oscillator=raw==scanRaw[0]?0:raw==scanRaw[1]?1:-1;
        const int i=int(index),source=i<9?i/3:i<57?3+(i-9)/16:i<105?6+(i-57)/16:i<144?(i-105)/13:i<160?9:10;
        const bool enabled=source<3||source>=6||lfoEnabled[size_t(source-3)];
        const int level=raw==levelRaw[0]?0:raw==levelRaw[1]?1:-1;
        if(level>=0&&((source>=3&&source<6)||source==9))levelRoutes[size_t(level)][size_t(levelRouteCounts[size_t(level)]++)]={source,flexibleDepth[index]->load(),0,flexiblePolarity[index]&&flexiblePolarity[index]->load()>.5f,enabled};
        if(oscillator<0)continue;
        scanRoutes[size_t(oscillator)][size_t(scanRouteCounts[size_t(oscillator)]++)]={source,flexibleDepth[index]->load(),flexibleValue[index].offset.load(std::memory_order_relaxed),flexiblePolarity[index]&&flexiblePolarity[index]->load()>.5f,enabled};
    }
    const auto scanWithRoutes=[&](int oscillator,float base,const auto& lfos,float envelope){
        float value=base;for(int i=0;i<scanRouteCounts[size_t(oscillator)];++i){const auto& route=scanRoutes[size_t(oscillator)][size_t(i)];float offset=route.offset;
            if(route.source>=3&&route.source<6){const float x=lfos[size_t(route.source-3)];offset=route.enabled?route.depth*(route.bipolar?2*x-1:x):0;}
            else if(route.source==9)offset=route.depth*(route.bipolar?2*envelope-1:envelope);
            value=juce::jlimit(0.f,1.f,value+offset);
        }return value;
    };


    const float inputDriveTarget=param("filterInputDrive"),inputDriveBase=state.getRawParameterValue("filterInputDrive")->load();
    inputDriveSmoothing.setTargetValue(inputDriveBase);const float inputDriveModulation=inputDriveTarget-inputDriveBase;
    const auto staticLevel=[&](int level){float value=levelRaw[size_t(level)]->load();for(size_t index=0;index<flexibleValue.size();++index){const int target=flexibleValue[index].target.load(std::memory_order_relaxed);if(target<0||flexibleTargetList[size_t(target)].raw!=levelRaw[size_t(level)])continue;const int i=int(index),source=i<9?i/3:i<57?3+(i-9)/16:i<105?6+(i-57)/16:i<144?(i-105)/13:i<160?9:10;if(!((source>=3&&source<6)||source==9))value+=flexibleValue[index].offset.load(std::memory_order_relaxed);}return value;};
    if(levelRouteCounts[0])noiseLevel=juce::jlimit(0.f,1.f,staticLevel(0)+.5f*modulation[11]);
    const bool modernExpression=expressionRevision.load(std::memory_order_relaxed);
    const float filterVelocity=param("filterVelocity"),ampVelocity=param("ampVelocity");const bool subEnabled=param("subEnabled")>.5f;
    const float subLevel=subEnabled?(levelRouteCounts[1]?juce::jlimit(0.f,1.f,staticLevel(1)):param("subLevel")):0;
    const bool routeA=param("routeA")>.5f,routeB=param("routeB")>.5f,routeSub=param("routeSub")>.5f,routeNoise=param("routeNoise")>.5f;
    const float grainPosition=param("grainPosition"),grainSize=param("grainSize"),grainDensity=param("grainDensity"),grainSpray=param("grainSpray"),grainSpread=param("grainSpread");
    const float gainTargets[]{osc1Enabled?oscGainA:0,osc2Enabled?oscGainB:0,mix,noiseLevel,subLevel,float(routeA),float(routeB),float(routeSub),float(routeNoise),res};for(int i=0;i<10;++i)liveGains[size_t(i)].setTargetValue(gainTargets[i]);
    const float sampleLoopFade=param("sampleLoopFade"),cloudMix=param("sampleCloudMix"),sampleSmear=param("sampleSmear"),sampleDarken=param("sampleDarken"),soundLife=param("soundLife");
    const bool grainFreeze=param("grainFreeze")>.5f;
    const double sampleOctave=std::exp2(param("sampleOctave")+param("sampleSemitone")/12.0),grainOctave=std::exp2(param("grainOctave")+param("grainSemitone")/12.0);
    const bool samplePitchMod=param("samplePitchMod")>.5f&&!originalSample;
    sampleTuneRatio.setTargetValue(exp2OrUnity(double(param("sampleTune"))/1200.));
    const float transitionAmount=param("oscTransition"),transitionTime=param("oscTransitionTime"),transitionCurve=param("oscTransitionCurve");
    const float transitionExponent=transitionAmount>0?std::exp2(-transitionCurve*2):1.f;
    const float cloudMixSlew=float(1-std::exp(-1/(sr*.012)));
    const bool transitionReverse=param("oscTransitionDirection")>.5f;
    const bool grainReverse=param("sampleReverse")>.5f;
    const int filterMode=filterSelection();
    const double filterVowel=param("filterVowel"),filterMorph=param("filterMorph");
    float visualCutoff=cutoff,visualResonance=res;
    const bool cleanVco=param("cleanVCO")>.5f;
    lowWeight.setTarget(param("lowWeight"),originalSample);
    const bool digital=param("engineMode")>.5f;
    signatureAmount.setTargetValue(digital||originalSample?0:param("signatureVoicing"));
    bodyDensityAmount.setTargetValue(originalSample?0.f:param("bodyDensity"));
    const bool stereoFilters=param("stereoFilterUpgrade")>.5f,analogueLab=!digital&&param("analogueLabEnabled")>.5f;
    const char* detailIds[]{"analogueOscDrift","analogueThermal","analogueFilterSpread","analogueEnvSpread","analogueVoiceSpread","analoguePulseDrift","analogueVCADrive","analogueAsymmetry","analogueMemory","analogueCoupling"};
    analogueLabRange.setTargetValue(analogueLab?param("analogueLabRange"):0);
    std::array<float,10> labDetail{};for(int i=0;i<10;++i)labDetail[size_t(i)]=param(detailIds[i]);
    labDetail=analogueLab::expand(labDetail,param("labWarmth"),param("labMovement"),param("labVariation"),expressionRevision.load(std::memory_order_relaxed));
    for(int i=0;i<10;++i)analogueDetails[size_t(i)].setTargetValue(analogueLab?labDetail[size_t(i)]:0);
    labMakeup.setTargetValue(analogueLab?juce::Decibels::decibelsToGain(-6.0f*param("labWarmth")):1.0f);
    labVoiceStereo.setTargetValue(analogueLab?.35f*param("labVoiceStereo"):0.0f);
    const char* panIds[]{"osc1Pan","osc2Pan","subPan","noisePan","samplePan"};
    for(size_t i=0;i<sourcePans.size();++i)sourcePans[i].setTargetValue(param(panIds[i]));
    const float ampHold=param("ampHold"),filterHold=param("filterHold"),concertPitch=param("concertPitch");
    const std::array<float,3> ampCurves{param("ampAttackCurve"),param("ampDecayCurve"),param("ampReleaseCurve")},filterCurves{param("filterAttackCurve"),param("filterDecayCurve"),param("filterReleaseCurve")};
    const float curveBase=upgraded?0:-.5f;
    const std::array<float,3> originalAmpCurves{ampCurves[0]+curveBase,ampCurves[1]+curveBase,ampCurves[2]+curveBase},
                              originalFilterCurves{filterCurves[0]+curveBase,filterCurves[1]+curveBase,filterCurves[2]+curveBase};
    auto signatureAmpCurves=originalAmpCurves,signatureFilterCurves=originalFilterCurves;
    float previousSignatureCurveStrength=-1.f;
    const bool ampContour=std::any_of(ampCurves.begin(),ampCurves.end(),[](float x){return x!=0;}),filterContour=std::any_of(filterCurves.begin(),filterCurves.end(),[](float x){return x!=0;});
    const float thermalSlew=float(1-std::exp(-1/(sr*8)));const int thermalInterval=juce::jmax(1,int(sr*.67));

    const int source=SynthOnly?0:dispatch.source, root=int(param("sampleRoot"));
    analogueAmount.setTargetValue(digital?0:juce::jlimit(0.0f,1.0f,param("analogueCharacter")+0.5f*fxModulation[20]));
    analogueCutoff.setTargetValue(juce::jlimit(20.0f,float(sr*.4),cutoff));
    analogueResonance.setTargetValue(res);
    const double dcCoefficient=std::exp(-juce::MathConstants<double>::twoPi*(refined?3.0:10.0)/sr);
    const float driftSlew=float(1.0-std::exp(-1.0/(sr*0.18)));
    const int driftInterval=juce::jmax(1,int(sr*0.043));
    const float hostBend=param("pitchBend"),upLimit=param("pitchUpLimit"),downLimit=param("pitchDownLimit"),midiRange=param("midiBendRange");
    const auto midiBendValue=[&]{return midiBendPosition*juce::jmin(midiRange,midiBendPosition<0?downLimit:upLimit);};
    pitchBend.setTargetValue(juce::jlimit(-downLimit,upLimit,hostBend+midiBendValue()));
    for(auto& voice:voices)if(voice.active&&infinity::renderdispatch::sourceOf<SynthOnly>(voice)!=0){
        if(userSample(infinity::renderdispatch::sourceOf<SynthOnly>(voice))&&voice.sampleRevision!=renderMedia->sample->revision)continue;
        const int oldStart=voice.sampleStart,oldEnd=voice.sampleEnd;
        const double previousStep=voice.sampleStep;
        updateSampleVoice(voice);
        const bool reversed=(previousStep<0)!=(voice.sampleStep<0);
        bool clampedWithFade=false;
        // Normal playback must retain its overshoot at a block boundary:
        // the reader needs it for correct wrapping or end-of-file detection.
        // Only an actual trim edit may reposition the cursor.
        if(oldStart!=voice.sampleStart||oldEnd!=voice.sampleEnd){
            const double clamped=juce::jlimit(double(voice.sampleStart),double(voice.sampleEnd),voice.samplePosition);
            if(clamped!=voice.samplePosition&&declick){
                clampedWithFade=true;
            }
            voice.samplePosition=clamped;
        }
        // Native candidate9 still showed trim/reversal transients. Smooth
        // only the sample source, preserving the separate synth oscillator
        // and VCA. A simultaneous trim+reverse starts one bounded fade.
        if(declick&&(reversed||clampedWithFade))voice.sampleDirectionFade.begin(sr);
    }

    const float motionDepth=juce::jlimit(0.0f,1.0f,param("motionDepth")+0.5f*modulation[17]);
    const int requestedMode=int(param("voiceMode"));
    if(voiceMode!=requestedMode){
        for(auto& voice:voices){voice.active=false;voice.released=false;voice.env=0;}
        heldNotes={};monoGlideValid=false;
        voiceMode=requestedMode;
    }
    oscillatorMeltAmount.setTargetValue(param("oscMelt"));
    const double masterOctave=param("masterOctave");
    infinity::MusicalDrive inputColour,outputColour;
    const bool limitReleaseWork=voiceMode==0&&adaptiveReleaseBudget.load(std::memory_order_relaxed);
    const int synthTapCost=juce::jmax(1,(osc1Enabled?stackGeometry[0].total:0)
                                      +(osc2Enabled?stackGeometry[1].total:0));
    const int sampleTapCost=sampleLayer&&osc2Enabled?stackGeometry[1].total+1:1;
    const int releaseBudgetBase=param("padEnvelopeRange")>.5f&&param("signatureVoicing")>0.f?112:144;
    const int releaseWorkBudget=juce::jmax(releaseBudgetBase,2*juce::jmax(synthTapCost,sampleTapCost));
    const auto fadeOverBudgetReleases=[&]{
        int work=0;
        std::array<Voice*,24> candidates{};
        size_t count=0;
        const auto cost=[&](const Voice& voice){return infinity::renderdispatch::sourceOf<SynthOnly>(voice)==0?synthTapCost:sampleTapCost;};
        for(auto& voice:voices){
            if(!voice.active||voice.pressureFade>0)continue;
            work+=cost(voice);
            // CPU pressure must not erase audible pad releases. Only consider
            // tails already below the normal quiet retirement range.
            if(voice.released&&voice.env<.0003f)candidates[count++]=&voice;
        }
        if(work<=releaseWorkBudget||count==0)return;
        std::sort(candidates.begin(),candidates.begin()+count,[](const Voice* a,const Voice* b){
            return a->env<b->env;
        });
        for(size_t i=0;i<count&&work>releaseWorkBudget;++i){
            auto& voice=*candidates[i];
            const float level=juce::jlimit(0.f,1.f,voice.env);
            voice.pressureLength=voice.pressureFade=juce::jmax(1,int(sr*infinity::pressureFadeSeconds(level)));
            work-=cost(voice);
        }
    };
    auto msg=inputMidi.begin();
#if defined(__x86_64__) || defined(_M_X64)
    // Callback-local ownership, never persisted into user state. The old
    // AoS is canonical at every MIDI event and on return to the caller.
    const bool useNoteFilterBank=(notePipelineMode&2)!=0&&useAvx2Saw;
    std::optional<infinity::filterbank::State> filterBank;
    std::optional<infinity::filterbank::Frame> filterBankFrame;
    uint32_t filterBankOwners=0;
    if(useNoteFilterBank){filterBank.emplace();filterBankFrame.emplace();}
    const auto loadFilterNote=[&](size_t slot,Voice& v){
        const auto bit=uint32_t(1)<<slot;
        if(filterBankOwners&bit)return;
        auto& bank=*filterBank;
        for(int k=0;k<2;++k){
            const size_t j=2*slot+size_t(k);
            bank.preDc[j]=v.signature.pre.dc[size_t(k)];
            bank.bass[j]=v.signature.filterBass[size_t(k)];
            bank.onePole[j]=k?v.stereoSide:v.cutoff;
            bank.z1[j]=k?v.filterSideState[0]:v.filterState[0];
            bank.z2[j]=k?v.filterSideState[1]:v.filterState[1];
            bank.z3[j]=k?v.filterSideCascade[0]:v.filterCascade[0];
            bank.z4[j]=k?v.filterSideCascade[1]:v.filterCascade[1];
        }
        filterBankOwners|=bit;
    };
    const auto flushFilterNote=[&](size_t slot,Voice& v){
        const auto bit=uint32_t(1)<<slot;
        if(!(filterBankOwners&bit))return;
        const auto& bank=*filterBank;
        for(int k=0;k<2;++k){
            const size_t j=2*slot+size_t(k);
            v.signature.pre.dc[size_t(k)]=bank.preDc[j];
            v.signature.filterBass[size_t(k)]=bank.bass[j];
            (k?v.stereoSide:v.cutoff)=bank.onePole[j];
            (k?v.filterSideState[0]:v.filterState[0])=bank.z1[j];
            (k?v.filterSideState[1]:v.filterState[1])=bank.z2[j];
            (k?v.filterSideCascade[0]:v.filterCascade[0])=bank.z3[j];
            (k?v.filterSideCascade[1]:v.filterCascade[1])=bank.z4[j];
        }
        filterBankOwners&=~bit;
    };
    const auto flushFilterBank=[&]{
        if(filterBankOwners)for(size_t slot=0;slot<voices.size();++slot)flushFilterNote(slot,voices[slot]);
    };
#endif
    std::array<float,5> priorColourInputs{};bool colourPrepared=false;AnalogueColourSettings colour,voltageColour;
    float priorCharacter=-1,warmthCentre=0,warmthScale=1;
    infinity::ExactExp2Cache commonCutoffRatio;
    double cachedBendExponent=std::numeric_limits<double>::infinity(),cachedBendRatio=1;
    // All voices see the same four oscillator/noise pan controls. Cache the
    // exact equal-power coefficients, updating only on a new smoothed value.
    struct CachedPan {
        float position=0, leftGain=1, rightGain=1;
        void update(float next) noexcept {
            if(next==position)return;
            position=next;
            if(position==0){leftGain=rightGain=1;return;}
            const float angle=(position+1)*juce::MathConstants<float>::pi*.25f;
            leftGain=position>=1?0:std::cos(angle)*1.41421356237f;
            rightGain=position<=-1?0:std::sin(angle)*1.41421356237f;
        }
        void apply(float& mid,float& side) const noexcept {
            if(position==0)return;
            const float l=(mid+side)*leftGain,r=(mid-side)*rightGain;
            mid=(l+r)*.5f;side=(l-r)*.5f;
        }
    };
    std::array<CachedPan,4> sourcePanGains{};
    float priorInputDrive=-1.f, legacyInputGain=1.f, legacyInputNormalisation=1.f;
    // An idle oscillator's rate is constant. Accumulate its elapsed time
    // and advance all free-running phases before reusing the voice.
    infinity::ActiveVoiceWork<std::tuple_size<decltype(voices)>::value> voiceWork;
    bool groupedLocalLfos=false,groupedLocalControls=false;
    const auto rebuildVoiceWork=[&](int sample){
        voiceWork.rebuild(sample,[&](size_t i){return voices[i].active||voices[i].retireRemaining>0;});
        groupedLocalLfos=false;groupedLocalControls=false;
        if(voiceSpecificLfos&&voiceWork.count>=4){
            size_t sameAdjacent=0;
            for(size_t i=1;i<voiceWork.count;++i){
                const auto& a=voices[voiceWork.indices[i-1]];const auto& b=voices[voiceWork.indices[i]];
                if(a.active&&b.active&&infinity::LfoFrameMemo::same(a.lfoPhase,a.lfoAge,a.lfoMemory,b.lfoPhase,b.lfoAge,b.lfoMemory)){
                    ++sameAdjacent;
                }
            }
            groupedLocalLfos=sameAdjacent>0;
            // Require at least 75% grouped notes; scattered unique notes
            // keep the original cheaper one-note control expressions.
            groupedLocalControls=localControlLfoCost&&!localControlEnvelopeRoute&&
                sameAdjacent*4>=voiceWork.count*3;
        }
    };
    rebuildVoiceWork(0);
#if defined(__x86_64__) || defined(_M_X64)
    // One frame scratch per callback, overwritten only for active notes.
    infinity::postsoa::Frame postFrame;
#endif
    // EXPERIMENT: exact real-arithmetic affine/constant wave sums between
    // individual BLEP edge events; only stable-ratio, unwarped classical
    // waves and conservative low increments. Canonical phase banks remain
    // authoritative at every MIDI, fallback, idle and callback boundary.
    const bool sparseAllowed=useSparseUnison.load(std::memory_order_relaxed)&&sharedUnison&&
        cleanVco&&warp1==0&&warp2==0;
    const std::array<bool,2> sparseEligibleBlock{
        sparseAllowed&&wave<=1&&wave>=0&&stackGeometry[0].total==16&&unisonRateRamps[0].settled(),
        sparseAllowed&&secondWave<=1&&secondWave>=0&&stackGeometry[1].total==16&&unisonRateRamps[1].settled()};
    const bool sparseAny=sparseEligibleBlock[0]||sparseEligibleBlock[1];
    if(sparseAny)sparseOscWork.begin({wave==1,secondWave==1});
    const auto sparsePhases=[&](size_t osc,size_t slot){return osc==0?voices[slot].phaseA.data():voices[slot].phaseB.data();};
    const auto flushSparse=[&](bool resetBlock){if(sparseAny)sparseOscWork.flushAll(sparsePhases,resetBlock);};
    const auto flushIdlePhases=[&](int sample){
        voiceWork.accrueIdle(sample,[&](size_t i,int elapsed){voices[i].idlePhaseSamples+=elapsed;});
        const auto advance=[](double& phase,double distance){
            phase+=distance;
            if(phase<0||phase>=1)phase-=std::floor(phase);
        };
        for(auto& voice:voices){
            if(voice.idlePhaseSamples==0)continue;
            const double a=voice.idleRateA*voice.idlePhaseSamples;
            const double b=voice.idleRateB*voice.idlePhaseSamples;
            advance(voice.phaseA.main(),a);advance(voice.phaseB.main(),b);
            for(int i=0;i<(manualUnison?stackGeometry[0].total-1:15);++i)
                advance(voice.phaseA.extras()[size_t(i)],a);
            for(int i=0;i<(manualUnison?stackGeometry[1].total-1:15);++i)
                advance(voice.phaseB.extras()[size_t(i)],b);
            voice.idlePhaseSamples=0;
        }
    };
    const auto settledArray=[](const auto& a){
        return std::all_of(a.begin(),a.end(),[](const auto& value){return !value.isSmoothing();});
    };
    const bool fixedScalarFrame=!globalDetuneSmoothing.isSmoothing()&&!oscillatorMeltAmount.isSmoothing()
        &&!airCutoffSmoothing.isSmoothing()&&!airFilterMix.isSmoothing()&&!pinkNoiseMix.isSmoothing()
        &&!inputDriveSmoothing.isSmoothing()&&settledArray(liveGains)&&settledArray(tableScanSmoothing)
        &&!analogueAmount.isSmoothing()&&!labMakeup.isSmoothing()&&!signatureAmount.isSmoothing()
        &&!bodyDensityAmount.isSmoothing()&&settledArray(analogueDetails)&&settledArray(sourcePans)
        &&!labVoiceStereo.isSmoothing()&&!analogueLabRange.isSmoothing()&&!analogueCutoff.isSmoothing()
        &&!analogueResonance.isSmoothing()&&!sampleTuneRatio.isSmoothing()&&!coreDrive.isSmoothing();
    const auto readScalarFrame=[&](infinity::RenderScalarFrame& frame){
        frame.detune=globalDetuneSmoothing.getNextValue();frame.melt=oscillatorMeltAmount.getNextValue();
        frame.airCoefficient=airCutoffSmoothing.getNextValue();frame.airMix=airFilterMix.getNextValue();
        frame.pinkMix=pinkNoiseMix.getNextValue();frame.inputDrive=inputDriveSmoothing.getNextValue();
        for(int i=0;i<10;++i){const float next=liveGains[size_t(i)].getNextValue();frame.live[size_t(i)]=declick?next:gainTargets[i];}
        for(int i=0;i<2;++i){auto& smoother=tableScanSmoothing[size_t(i)];const float next=smoother.getNextValue();frame.scanned[size_t(i)]=declick&&smoother.isSmoothing()?next:scanTargets[size_t(i)];}
        frame.character=analogueAmount.getNextValue();frame.labLevel=labMakeup.getNextValue();
        frame.signature=signatureAmount.getNextValue();frame.density=bodyDensityAmount.getNextValue();
        for(int i=0;i<10;++i)frame.detail[size_t(i)]=analogueDetails[size_t(i)].getNextValue();
        for(size_t i=0;i<frame.pan.size();++i)frame.pan[i]=sourcePans[i].getNextValue();
        frame.stereo=labVoiceStereo.getNextValue();frame.range=analogueLabRange.getNextValue();
        frame.cutoff=analogueCutoff.getNextValue();frame.resonance=analogueResonance.getNextValue();
        frame.fineSampleRatio=sampleTuneRatio.getNextValue();frame.coreDrive=coreDrive.getNextValue();
        frame.derive(upgraded);
    };
    infinity::SettledBlockFrame<infinity::RenderScalarFrame> scalarFrame;
    scalarFrame.begin(fixedScalarFrame,readScalarFrame);
    const bool localModulation=voiceSpecificLfos||timeRouteCount[3]!=0;
    const bool staticNoteControls=fixedScalarFrame&&!localModulation&&
        (!lfoEnabled[0]||timeRouteCount[0]==0)&&(!lfoEnabled[1]||timeRouteCount[1]==0)&&(!lfoEnabled[2]||timeRouteCount[2]==0);
    infinity::SharedVoiceControls stableCommon{};
    bool stableCommonReady=false;
    std::array<infinity::PreparedNoteKinetics,std::tuple_size<decltype(voices)>::value> preparedNoteKinetics;
    uint32_t preparedNoteMask=0;
    for(int s=0;s<b.getNumSamples();++s){
        const auto& scalar=scalarFrame.next(readScalarFrame);
        const float smoothedDetune=scalar.detune;
        for(size_t osc=0;osc<unisonRateRamps.size();++osc)
            unisonRateRamps[osc].advance(stackGeometry[osc].total);
        if(voiceMode==1){if(voices.front().active&&!voices.front().released)monoGlideIdle=0;else{monoGlideIdle+=1/sr;if(monoGlideIdle>juce::jmax(.25,glideSeconds*2))monoGlideValid=false;}}
        const float melt=scalar.melt;
        // A separate generator runs even between notes. It never consumes a
        // voice's RNG or changes the legacy random-per-note signal.
        freeNoiseState^=freeNoiseState<<13;freeNoiseState^=freeNoiseState>>17;freeNoiseState^=freeNoiseState<<5;
        const float airCoefficient=scalar.airCoefficient,airMix=scalar.airMix;
        const float pinkMix=scalar.pinkMix;
        const float freeWhite=(float(freeNoiseState>>8)*(2.0f/16777215.0f)-1.0f)*noiseBandwidthGain;freeNoiseMemory+=noiseMemoryCoefficient*(freeWhite-freeNoiseMemory);
        const float freeNoise=noiseType==1?freeNoiseMemory*2.5f:noiseType==2?freeWhite-freeNoiseMemory:freeWhite;
        const bool midiDue=msg!=inputMidi.end()&&(*msg).samplePosition<=s;
        if(midiDue){
#if defined(__x86_64__) || defined(_M_X64)
            flushFilterBank();
#endif
            flushSparse(true);if(upgraded)flushIdlePhases(s);
        }
        while(msg!=inputMidi.end()&&(*msg).samplePosition<=s){
            const auto m=(*msg).getMessage();
            ++msg;
            const int channel=m.getChannel();
            if(m.isPitchWheel()){
                const int wheel=m.getPitchWheelValue()-8192;
                midiBendPosition=float(wheel)/(wheel<0?8192.0f:8191.0f);
                pitchBend.setTargetValue(juce::jlimit(-downLimit,upLimit,hostBend+midiBendValue()));
            }else if(m.isNoteOn()){
                pedalHeld[size_t((channel-1)*128+m.getNoteNumber())]=false;
                for(size_t lfo=0;lfo<3;++lfo)if(lfoModes[lfo]!=0){designerPhase[lfo]=0.0;designerAge[lfo]=0;}
                if(voiceMode==0)noteOn(m.getNoteNumber(),m.getFloatVelocity(),source,root,channel);
                else{
                    heldNotes[size_t((channel-1)*128+m.getNoteNumber())]={++noteOrder,m.getFloatVelocity()};
                    selectMonoNote(source,root,true);
                }
            }else if(m.isNoteOff()){
                if(sustainPedal[size_t(channel-1)]){pedalHeld[size_t((channel-1)*128+m.getNoteNumber())]=true;continue;}
                if(voiceMode==0)noteOff(m.getNoteNumber(),channel);
                else{
                    heldNotes[size_t((channel-1)*128+m.getNoteNumber())]={};
                    selectMonoNote(source,root,false);
                }
            }else if(m.isController()&&(m.getControllerNumber()==64||m.getControllerNumber()==121)){
                const bool down=m.getControllerNumber()==64&&m.getControllerValue()>=64;
                sustainPedal[size_t(channel-1)]=down;
                if(!down){bool releasedAny=false;for(int note=0;note<128;++note){const auto index=size_t((channel-1)*128+note);if(!pedalHeld[index])continue;pedalHeld[index]=false;releasedAny=true;if(voiceMode==0)noteOff(note,channel);else heldNotes[index]={};}if(releasedAny&&voiceMode!=0)selectMonoNote(source,root,false);}
            }else if(m.isAllNotesOff()||m.isAllSoundOff()){monoGlideValid=false;sustainPedal[size_t(channel-1)]=false;std::fill_n(pedalHeld.begin()+(channel-1)*128,128,false);
                for(auto& voice:voices)if(voice.channel==channel){
                    if(m.isAllSoundOff()){voice.active=false;voice.retireRemaining=0;}
                    else voice.released=true;
                }
                if(voiceMode!=0){
                    std::fill_n(heldNotes.begin()+(channel-1)*128,128,HeldNote{});
                    selectMonoNote(source,root,false);
                }
            }
        }
        if(midiDue){rebuildVoiceWork(s);preparedNoteMask=0;}
        if(limitReleaseWork&&(s==0||midiDue))fadeOverBudgetReleases();
        lfoPhase+=lfoRate/sr;if(lfoPhase>=1)lfoPhase-=1;
        std::array<float,3> lfoValues{};
        std::array<float,28> voiceModulation; // initialized only for voice-local routes
        infinity::LfoFrameMemo lfoMemo;
        infinity::SharedVoiceControls localControls;
        bool localControlsValid=false;
        for(size_t lfo=0;lfo<3;++lfo){
            if(!lfoEnabled[lfo])continue;
            lfoValues[lfo]=preparedLfos[lfo].output(curves[lfo],timing[lfo],designerPhase[lfo],designerAge[lfo],designerMemory[lfo]);designerAge[lfo]+=1/sr;
            advanceLfo(lfo,designerPhase[lfo]);
        }
        // Free/mono LFO routing is identical for every voice. Evaluate it once
        // in the original summation order; poly retrigger modes retain their
        // per-voice path, followed by the voice's own amp-envelope routes.
        std::array<float,28> sharedMovingModulation{};
        if(!voiceSpecificLfos)for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])routeDynamic(sharedMovingModulation,lfo,lfoValues[lfo]);
        const float movement=lfoValues[0];
        const float smoothedInputDrive=scalar.inputDrive;
        const float preFilterDrive=(studioFlow||declick)&&!originalSample?juce::jlimit(0.f,1.f,smoothedInputDrive+inputDriveModulation):inputDriveTarget;
        if(refined){if(!fixedScalarFrame||s==0)inputColour.configure(preFilterDrive,18);}
        else if(preFilterDrive>0&&filterMode!=6&&preFilterDrive!=priorInputDrive){
            legacyInputGain=1+12*preFilterDrive;
            const float legacyNormalisation=1/std::tanh(legacyInputGain);
            legacyInputNormalisation=studioFlow?1+preFilterDrive*(legacyNormalisation-1):legacyNormalisation;
            priorInputDrive=preFilterDrive;
        }
        float out=0, side=0;const float lfo=lfoDepth==0.f?0.f:std::sin(float(juce::MathConstants<double>::twoPi*lfoPhase));
        const auto& live=scalar.live;const auto& scanned=scalar.scanned;
        const float character=scalar.character,labLevel=scalar.labLevel;
        const float signatureStrength=scalar.signature,density=scalar.density;
        // Authored curves are shared by all voices at the current control
        // frame. Only a moving Signature control changes their coefficients.
        if(signatureStrength!=previousSignatureCurveStrength){
            previousSignatureCurveStrength=signatureStrength;
            for(int i=0;i<3;++i){
                signatureAmpCurves[size_t(i)]=infinity::signatureCurve(ampCurves[size_t(i)],curveBase,signatureStrength,i,true);
                signatureFilterCurves[size_t(i)]=infinity::signatureCurve(filterCurves[size_t(i)],curveBase,signatureStrength,i,false);
            }
        }
        const auto& detail=scalar.detail;const auto& pan=scalar.pan;
        const auto panSignal=[](float& mid,float& side,float position){if(position==0)return;const float angle=(position+1)*juce::MathConstants<float>::pi*.25f;const float l=(mid+side)*(position>=1?0:std::cos(angle)*1.41421356237f),r=(mid-side)*(position<=-1?0:std::sin(angle)*1.41421356237f);mid=(l+r)*.5f;side=(l-r)*.5f;};
        if(!fixedScalarFrame||s==0)for(size_t i=0;i<sourcePanGains.size();++i)sourcePanGains[i].update(pan[i]);
        const auto board=detail[1]>0?boardDrift.next(thermalSlew,thermalInterval):std::array<float,2>{};
        const float voiceStereo=scalar.stereo,range=scalar.range,voltageBlend=scalar.voltageBlend;
        const float wanderScale=scalar.wanderScale,thermalScale=scalar.thermalScale,voicePitchScale=scalar.voicePitchScale,
            filterSpreadScale=scalar.filterSpreadScale,voiceLevelScale=scalar.voiceLevelScale,pulseDriftScale=scalar.pulseDriftScale;
        const infinity::DriftControls driftControls{extensionDriftA,extensionDriftB,soundLife,character,
            detail[0],detail[1],detail[4],wanderScale,thermalScale,voicePitchScale,upgraded};
        const bool signatureOnlyDrift=driftControls.signatureOnly();
        const float commonTiming=scalar.commonTiming;
        const std::array<float,5> colourInputs{detail[6],detail[7],detail[8],detail[9],range};
        if((!fixedScalarFrame||s==0)&&(!colourPrepared||colourInputs!=priorColourInputs)){colour=AnalogueColourSettings::make(detail[6],detail[7],detail[8],detail[9],sr);voltageColour=AnalogueColourSettings::voltage(detail[6],detail[7],detail[8],detail[9],sr,range);priorColourInputs=colourInputs;colourPrepared=true;}

        const float circuitDrive=scalar.circuitDrive,warmthDrive=scalar.warmthDrive,warmthBias=scalar.warmthBias;
        if(character!=priorCharacter){warmthCentre=std::tanh(warmthBias);warmthScale=1.0f/std::tanh(warmthDrive);priorCharacter=character;}
        const double bendExponent=masterOctave+pitchBend.getNextValue()/12.0;if(bendExponent!=cachedBendExponent){cachedBendExponent=bendExponent;cachedBendRatio=exp2OrUnity(bendExponent);}const double bendRatio=cachedBendRatio;
        const float circuitCutoff=scalar.cutoff;
        const float circuitResonance=scalar.resonance;
        const float fc=juce::jlimit(20.0f,float(sr*0.4),(filterMode>=5?circuitCutoff:cutoff)*exp2OrUnity(lfo*lfoDepth*2+movement*motionDepth*3));
        double filterInputPower=0,filterOutputPower=0;
        const float weight=lowWeight.nextAmount();
        const double fineSampleRatio=scalar.fineSampleRatio;
        // No moving-envelope route or polyphonic LFO means these expressions
        // are exactly identical for every note. Compute once per internal
        // sample, not at reduced control rate. Local modulation retains the
        // original per-note expressions and stereo/filter/phase state.
        const bool shareControls=voiceWork.count>=4&&!localModulation;
        const infinity::VoiceControlInputs controlInputs{attack,release,ampScale,attackStep,sustain,decayStep,
            smoothedDetune,live[2],width1,width2,live[9],live[0],live[1],density,sr};
        if(staticNoteControls&&shareControls&&!stableCommonReady){
            stableCommon=infinity::SharedVoiceControls::prepare(controlInputs,sharedMovingModulation,transitionReverse);
            stableCommonReady=true;
        }
        const auto currentCommon=!shareControls||staticNoteControls?infinity::SharedVoiceControls{}:
            infinity::SharedVoiceControls::prepare(controlInputs,sharedMovingModulation,transitionReverse);
        const auto& common=staticNoteControls?stableCommon:currentCommon;
        const bool shareCutoff=shareControls&&soundLife==0.f&&filterAmount==0.f&&filterVelocity==0.f
            &&(!upgraded||character==0.f)&&detail[2]==0.f&&filterKeyTrack<=0.f;
        const float commonCutoff=shareCutoff?infinity::sharedCutoffTarget(fc,sharedMovingModulation[1]*2,sr,filterMode,commonCutoffRatio):0.f;
        const bool memoFilterCoefficients=(notePipelineMode&1)!=0&&shareCutoff;
        infinity::FilterFrameMemo filterCoefficientMemo;
        const bool sharedScan=shareControls&&scanRouteCounts[0]==0&&scanRouteCounts[1]==0;
        const float commonScanA=sharedScan?juce::jlimit(0.f,1.f,juce::jlimit(0.f,1.f,scanned[0]+modulation[23])+sharedMovingModulation[23]):0.f;
        const float commonScanB=independentWTPos?scanned[1]:commonScanA;
        const bool sharedSub=voiceWork.count>=4&&levelRouteCounts[1]==0;
        const float commonSub=sharedSub?infinity::subGainTarget(juce::jlimit(0.f,1.f,live[4]),subEnabled):0.f;
        const bool sharedNoise=shareControls&&levelRouteCounts[0]==0;
        const float commonNoise=sharedNoise?juce::jlimit(0.f,1.f,juce::jlimit(0.f,1.f,live[3])+.5f*sharedMovingModulation[11]):0.f;
#if defined(__x86_64__) || defined(_M_X64)
        const infinity::postsoa::Controls postControls(signatureStrength,density);
        // Dense packets amortise the extra dispatch and staging. Sparse,
        // sample/retirement-only notes use the exact SSE2 per-note path.
        const bool batchPost=useAvx2Saw&&source==0&&voiced&&signatureStrength>0.f&&voiceWork.count>=4&&
            voiceWork.indices[voiceWork.count-1]+1-voiceWork.indices[0]==voiceWork.count;
        const size_t batchBegin=batchPost?voiceWork.indices[0]:0,batchEnd=batchPost?batchBegin+voiceWork.count:0;
        uint32_t outputMask=0;
        if(batchPost)postFrame.mask=0;
#endif
        const auto sumVoice=[&](size_t slot,float l,float r){
#if defined(__x86_64__) || defined(_M_X64)
            if(batchPost){
                postFrame.audio[2*slot]=l;postFrame.audio[2*slot+1]=r;
                outputMask|=uint32_t(1)<<slot;return;
            }
#else
            (void)slot;
#endif
            out+=(l+r)*.5f;side+=(l-r)*.5f;
        };
        const auto finishVoice=[&](Voice& v,float voiceL,float voiceR){
            if(voiceStereo>0){
                // Use a fixed offset for each allocated voice, independent of unison count.
                const float balance=voiceStereo*juce::jlimit(-1.0f,1.0f,v.calibration.tuneA);
                voiceL*=1-balance;
                voiceR*=1+balance;
            }
            if(v.declickRemaining>0){const float t=1-float(v.declickRemaining)/float(v.declickLength);voiceL=voiceL*t+v.tailL*(1-t);voiceR=voiceR*t+v.tailR*(1-t);--v.declickRemaining;}
            if(v.pressureFade>0){
                const float fade=infinity::pressureFadeGain(v.pressureFade,v.pressureLength);
                voiceL*=fade;
                voiceR*=fade;
                if(--v.pressureFade==0){
                    v.env=0;
                    v.lastL=v.lastR=0;
                    retireVoice(v);
                }
            }
            v.lastL=voiceL;v.lastR=voiceR;
        };
#if defined(__x86_64__) || defined(_M_X64)
        // Note-local continuation. The original math is kept in shared
        // scalar stages; only exact positive built-in table work may defer
        // across independent notes. Global sums still use original slot order.
        struct NotePostData {
            float raw,rawSide,rawSub,bypass,bypassSide,foundation;
            float voiceGain1,voiceGain2,voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole;
            double voiceG;
        };
        const auto finishOscA=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeA,float beforeSideA,float voiceSignature,
                                  float voiceGain1,float voiceWidth1,double freq){
            if(voiceSignature>0&&voiceGain1>1.e-8f){
                float mid=raw-beforeA,stereo=rawSide-beforeSideA;
                v.signature.oscillator(0,mid,stereo,voiceSignature,stackGeometry[0].total,voiceWidth1>0,signatureCoefficients,freq*tune1);
                if(bodyProbeA>0.f){
                    const auto& t=v.signature.tone[0];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[0].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth1>0.f)stereo+=h*voiceSignature*bodyProbeA*(t.body[1]-t.low[1]);
                    if(midProbeA>0.f)mid+=h*voiceSignature*midProbeA*(t.body[0]-t.low[0]);
                }
                raw=beforeA+mid;rawSide=beforeSideA+stereo;
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)
                v.unisonFades[0].apply(unisonTopology[0],beforeA,beforeSideA,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)sourcePanGains[0].apply(raw,rawSide);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){bypass+=raw*(1-live[5]);bypassSide+=rawSide*(1-live[5]);raw*=live[5];rawSide*=live[5];}
        };
        const auto finishOscB=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeB,float beforeSideB,float voiceSignature,
                                  float voiceGain2,float voiceWidth2,double freq){
            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;
                if(voiceSignature>0&&voiceGain2>1.e-8f)v.signature.oscillator(1,mid,sidePart,voiceSignature,stackGeometry[1].total,voiceWidth2>0,signatureCoefficients,freq*tune2);
                if(bodyProbeB>0.f&&voiceSignature>0&&voiceGain2>1.e-8f){
                    const auto& t=v.signature.tone[1];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[1].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth2>0.f)sidePart+=h*voiceSignature*bodyProbeB*(t.body[1]-t.low[1]);
                    if(midProbeB>0.f)mid+=h*voiceSignature*midProbeB*(t.body[0]-t.low[0]);
                }
                sourcePanGains[1].apply(mid,sidePart);raw=beforeB+mid;rawSide=beforeSideB+sidePart;}
            v.unisonFades[1].apply(unisonTopology[1],beforeB,beforeSideB,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            bypass+=(raw-beforeB)*(1-live[6]);bypassSide+=(rawSide-beforeSideB)*(1-live[6]);raw=beforeB+(raw-beforeB)*live[6];rawSide=beforeSideB+(rawSide-beforeSideB)*live[6];
        };
        // No nonlinear input stages, mono/character/acid/ladder paths,
        // locally routed modulation or level-match global reduction are
        // deferred. Post-VCA summing already uses canonical slot order.
        const bool filterBatchFrame=useNoteFilterBank&&batchPost&&voiceWork.count>=8&&stereoFilters&&
            filterMode>=0&&filterMode<=4&&character==0.f&&preFilterDrive==0.f&&!matchFilter&&!localModulation;
        std::array<NotePostData,24> pendingFilterNotes;
        if(useNoteFilterBank)filterBankFrame->mask=0;
        const auto finishNoteAfterFilter=[&](size_t voiceSlot,Voice& v,const NotePostData& data,float filtered,float filteredSide,const auto& movingModulation){
            const auto raw=data.raw,rawSide=data.rawSide,rawSub=data.rawSub,bypass=data.bypass,
                bypassSide=data.bypassSide,foundation=data.foundation;
            const auto voiceGain1=data.voiceGain1,voiceGain2=data.voiceGain2,voiceSubLevel=data.voiceSubLevel,
                voiceNoise=data.voiceNoise,voiceSignature=data.voiceSignature;
            v.secondaryFilter.process(filtered,filteredSide,secondary);
            if(character>0.0f){
                float channels[]{filtered+filteredSide,filtered-filteredSide};
                for(size_t channel=0;channel<2;++channel){
                    const float input=channels[channel];
                    channels[channel]=input-v.dcInput[channel]+dcCoefficient*v.dcOutput[channel];
                    v.dcInput[channel]=input;
                    v.dcOutput[channel]=channels[channel];
                }
                filtered=0.5f*(channels[0]+channels[1]);
                filteredSide=0.5f*(channels[0]-channels[1]);
            }
            if(movingModulation[5]!=0.0f){
                const float ratio=(1.0f+9.0f*juce::jlimit(0.0f,1.0f,drive+.45f*movingModulation[5]))/(1.0f+9.0f*drive);
                filtered=std::tanh(filtered*ratio);
                filteredSide=std::tanh(filteredSide*ratio);
            }
            const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);
            float body=filtered+rawSub+bypass;
            if(foundation!=0)body+=foundation;
            const float voltageL=body+filteredSide+bypassSide,voltageR=body-filteredSide-bypassSide;
            if(matchFilter){float inputMid=raw+rawSub+bypass;if(foundation!=0)inputMid+=foundation;
                const double powerWeight=double(level)*level;filterInputPower+=powerWeight*(inputMid*inputMid+(rawSide+bypassSide)*(rawSide+bypassSide));filterOutputPower+=powerWeight*(double(voltageL)*voltageL+double(voltageR)*voltageR)*.5;}
            float voiceL=voltageL*level,voiceR=voltageR*level;
            if(voltageBlend<.999999f){const auto result=infinity::colourPair(v.colour,colour,voiceL,voiceR);voiceL=result[0];voiceR=result[1];}
            if(voltageBlend>.000001f){
                // Fidelity samples carry the inverse VCA calibration so their
                // clean output matches the recording. Present actual audio
                // voltage to the colour circuit, rather than overdriving it by
                // 7x merely because the source is a sample; restore that scale
                // before applying the existing voice level.
                const float circuitScale=infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&voltageColour.active?.14f:1.f;
                const auto result=infinity::colourPair(v.voltageColour,voltageColour,voltageL*circuitScale,voltageR*circuitScale);const float colouredL=result[0]*(level/circuitScale),colouredR=result[1]*(level/circuitScale);voiceL+=voltageBlend*(colouredL-voiceL);voiceR+=voltageBlend*(colouredR-voiceR);
            }
#if defined(__x86_64__) || defined(_M_X64)
            if(useAvx2Saw&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){
                float centreWeight=0.f;
                if(voiced){centreWeight=1-std::max({voiceGain1>1.e-8f?std::abs(pan[0]):0.f,voiceGain2>1.e-8f?std::abs(pan[1]):0.f,voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,voiceNoise>1.e-8f?std::abs(pan[3]):0.f});}
                if(batchPost){
                    postFrame.audio[2*voiceSlot]=voiceL;postFrame.audio[2*voiceSlot+1]=voiceR;
                    postFrame.centreWeight[voiceSlot]=centreWeight;
                    postFrame.mask|=uint32_t(1)<<voiceSlot;return;
                }
                infinity::postsoa::scalarOne(postVoiceBank,int(voiceSlot),voiceL,voiceR,centreWeight,voiced,postControls,signatureCoefficients);
            }else
#endif
            {
            if(voiced&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){v.voicing.prepare(sr);
#if defined(__aarch64__) || defined(_M_ARM64)
            // Restore the previously verified scalar ARM circuit until a
            // native whole-callback gain is established for the NEON probe.
            voiceL=v.voicing.process(voiceL,0,voiceSignature,density);
            voiceR=v.voicing.process(voiceR,1,voiceSignature,density);
#else
            const auto pair=infinity::circuitVoicingPair(v.voicing,voiceL,voiceR,voiceSignature,density);voiceL=pair[0];voiceR=pair[1];
#endif
            const float centreWeight=1-std::max({voiceGain1>1.e-8f?std::abs(pan[0]):0.f,voiceGain2>1.e-8f?std::abs(pan[1]):0.f,voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,voiceNoise>1.e-8f?std::abs(pan[3]):0.f});const float lowSide=float((v.voicing.bass[0]-v.voicing.bass[1])*(.175*centreWeight));voiceL-=lowSide;voiceR+=lowSide;}
            if(voiceSignature>0)v.signature.postVca(voiceL,voiceR,voiceSignature,signatureCoefficients);
            }

            finishVoice(v,voiceL,voiceR);sumVoice(voiceSlot,v.lastL,v.lastR);
        };
        const auto finishNote=[&](size_t voiceSlot,Voice& v,NotePostData data,const auto& movingModulation){
            auto& raw=data.raw;auto& rawSide=data.rawSide;auto& rawSub=data.rawSub;
            auto& bypass=data.bypass;auto& bypassSide=data.bypassSide;const float foundation=data.foundation;
            const auto voiceGain1=data.voiceGain1,voiceGain2=data.voiceGain2,voiceSubLevel=data.voiceSubLevel,
                       voiceNoise=data.voiceNoise,voiceSignature=data.voiceSignature,voiceFc=data.voiceFc,
                       voiceRes=data.voiceRes,voiceOnePole=data.voiceOnePole;
            const double voiceG=data.voiceG;
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f){const auto filtered=studio::oscillatorMelt(raw,rawSide,melt),direct=studio::oscillatorMelt(bypass,bypassSide,melt);raw=filtered[0];rawSide=filtered[1];bypass=direct[0];bypassSide=direct[1];}
            // Reserve mixer headroom before either filter path. Never attenuate
            // a sub-only patch or change the phase-modulation source.
            if(v.subEnvelope>0.f&&(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer)){
                const float headroom=infinity::mainVoltageHeadroom(v.subEnvelope,juce::jlimit(0.f,1.f,voiceGain1+voiceGain2));
                raw*=headroom;rawSide*=headroom;bypass*=headroom;bypassSide*=headroom;
            }
            float subSide=0;sourcePanGains[2].apply(rawSub,subSide);raw+=rawSub*live[7];rawSide+=subSide*live[7];bypassSide+=subSide*(1-live[7]);rawSub*=1-live[7];
            if(voiceNoise>0.0f){
                auto& rng=v.noiseState;
                rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
                const float white=(float(rng>>8)*(2.0f/16777215.0f)-1.0f)*noiseBandwidthGain;
                v.noiseMemory+=noiseMemoryCoefficient*(white-v.noiseMemory);
                float noise=noiseAttackType?noiseAttacks.sample(noiseAttackType,v.noisePosition):noiseMode==1?freeNoise:noiseType==1?v.noiseMemory*2.5f:noiseType==2?white-v.noiseMemory:white;
                if(pinkMix>0.f&&noiseAttackType==0){
                    const float excitation=noiseMode==1?freeWhite:white;
                    constexpr float pinkGains[]{3.9f,1.52f,.6f,.24f};
                    float pink=0;
                    for(size_t band=0;band<pinkNoisePoles.size();++band){
                        auto& low=v.pinkNoiseState[band];
                        low+=pinkNoisePoles[band]*(excitation-low);
                        pink+=low*pinkGains[band];
                    }
                    noise+=pinkMix*(pink-noise);
                }
                if(airMix>0.f)v.airNoiseMemory+=airCoefficient*(noise-v.airNoiseMemory);
                float mid=(noise-airMix*v.airNoiseMemory)*voiceNoise*.5f,sidePart=0;sourcePanGains[3].apply(mid,sidePart);raw+=mid*live[8];rawSide+=sidePart*live[8];bypass+=mid*(1-live[8]);bypassSide+=sidePart*(1-live[8]);
            }
            if(noiseAttackType)v.noisePosition=std::min(double(infinity::NoiseTransients::points),v.noisePosition+noisePitchRate*v.noiseVariation);
            if(filterBatchFrame&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){
                loadFilterNote(voiceSlot,v);
                auto& frame=*filterBankFrame;
                const size_t j=2*voiceSlot;
                frame.audio[j]=raw;frame.audio[j+1]=rawSide;
                // Keep original coefficient caches updated, even when the
                // two independent integrator histories live in the bank.
                if(filterMode>0){
                    v.svf.prepare(voiceG,1.4142f-voiceRes*1.34f);
                    if(filterMode==4)v.svfCascade.prepare(voiceG,1.4142f);
                }
                for(size_t k=0;k<2;++k){
                    frame.amount[j+k]=voiceSignature;frame.onePole[j+k]=voiceOnePole;
                    frame.res[j+k]=voiceRes;frame.cutoff[j+k]=voiceFc;
                    frame.g[j+k]=v.svf.g;frame.damp[j+k]=v.svf.damping;
                    frame.recip[j+k]=v.svf.reciprocal;frame.cascadeRecip[j+k]=v.svfCascade.reciprocal;
                }
                pendingFilterNotes[voiceSlot]=data;
                frame.mask|=uint32_t(1)<<voiceSlot;
                return;
            }
            if(filterBankOwners)flushFilterNote(voiceSlot,v);
            if(voiceSignature>0)v.signature.preFilter(raw,rawSide,voiceSignature,signatureCoefficients);
            const float sourceCircuitScale=voiced&&infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&sampleFidelity?.14f:1.f;
            if(character>0.0f){
                if(stereoFilters){const float l=(infinity::floatTanh((raw+rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale,r=(infinity::floatTanh((raw-rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*((l+r)*.5f-raw);rawSide+=character*((l-r)*.5f-rawSide);}
                else{const float warmed=(infinity::floatTanh(raw*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*(warmed-raw);rawSide+=character*(infinity::floatTanh(rawSide*sourceCircuitScale*warmthDrive)*warmthScale/sourceCircuitScale-rawSide);}
            }
            if(preFilterDrive>0&&filterMode!=6){
                if(refined){const float l=inputColour.process((raw+rawSide)*sourceCircuitScale)/sourceCircuitScale,r=inputColour.process((raw-rawSide)*sourceCircuitScale)/sourceCircuitScale;raw=.5f*(l+r);rawSide=.5f*(l-r);}
                else{
                const auto saturate=[&](float x){return std::tanh(x*legacyInputGain)*legacyInputNormalisation+(studioFlow?(x-std::tanh(x))*(1-preFilterDrive):0);};
                const float l=saturate(raw+rawSide),r=saturate(raw-rawSide);raw=.5f*(l+r);rawSide=.5f*(l-r);
                }
            }
            float filtered;
            float filteredSide=0.0f;
            if(filterMode>=7){
                const infinity::CharacterFilter::Settings settings{filterMode,voiceFc,voiceRes,filterVowel,filterMorph,sr};
                auto& pair=(*characterFilters)[size_t(&v-voices.data())];
                pair[0].prepareCoefficients(settings);
                const float left=pair[0].processPrepared(raw+rawSide,settings,pair[0]),
                            right=pair[1].processPrepared(raw-rawSide,settings,pair[0]);
                filtered=.5f*(left+right);filteredSide=.5f*(left-right);
            }else if(filterMode==6){
                // Pole spacing is calibrated so the resonance travels with CUTOFF.
                const double g=v.filterCoefficients.acidG;
                const auto& coefficients=v.acidFilter[0].prepare(g,voiceRes,preFilterDrive);
                const float left=v.acidFilter[0].processPrepared(raw+rawSide,coefficients);
                const float right=v.acidFilter[1].processPrepared(raw-rawSide,coefficients);
                filtered=.5f*(left+right);filteredSide=.5f*(left-right);
            }else if(filterMode==5){
                const double coefficient=voiceG/(1.0+voiceG);
                const float preDrive=upgraded?1+character*(.6f+drive*1.5f):1;
                const auto& coefficients=v.ladder[0].prepare(coefficient,juce::jlimit(0.0f,.95f,circuitResonance+.4f*movingModulation[10]),circuitDrive,refined?.4f:.25f);
                const float left=v.ladder[0].processPrepared((raw+rawSide)*preDrive,coefficients,(v.musicalTail.active&&v.env<.055f)?2.e-6:(voiced?1.e-10:1.e-12));
                const float right=v.ladder[1].processPrepared((raw-rawSide)*preDrive,coefficients,(v.musicalTail.active&&v.env<.055f)?2.e-6:(voiced?1.e-10:1.e-12));
                filtered=0.5f*(left+right);
                filteredSide=0.5f*(left-right);
            }else if(filterMode==0){
                v.cutoff+=voiceOnePole*(raw*(1+voiceRes*0.7f)-v.cutoff);
                filtered=v.cutoff;
            }else{
                v.svf.prepare(voiceG,1.4142f-voiceRes*1.34f);
                if(filterMode==4)v.svfCascade.prepare(voiceG,1.4142f);
                if(stereoFilters){
                    #if defined(__aarch64__) || defined(_M_ARM64)
                    const auto channelResponse=filterMode==4?0:filterMode-1;
                    std::array<float,2> response{v.svf.process(raw,v.filterState)[size_t(channelResponse)],
                        v.svf.process(rawSide,v.filterSideState)[size_t(channelResponse)]};
                    if(filterMode==4)response={v.svfCascade.process(response[0],v.filterCascade)[0],
                        v.svfCascade.process(response[1],v.filterSideCascade)[0]};
#else
                    auto response=infinity::svfStereoPair(v.svf,raw,rawSide,v.filterState,v.filterSideState,filterMode==4?0:filterMode-1);
                    if(filterMode==4)response=infinity::svfStereoPair(v.svfCascade,response[0],response[1],v.filterCascade,v.filterSideCascade,0);
#endif
                    filtered=response[0];filteredSide=response[1];
                }else{
                    const auto response=v.svf.process(raw,v.filterState);
                    filtered=filterMode==4?v.svfCascade.process(response[0],v.filterCascade)[0]:response[size_t(filterMode-1)];
                }
            }
            if(filterMode<5&&(!stereoFilters||filterMode==0)){
                v.stereoSide+=voiceOnePole*(rawSide*(stereoFilters?1+voiceRes*.7f:1)-v.stereoSide);filteredSide=v.stereoSide;
            }
            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);
            finishNoteAfterFilter(voiceSlot,v,data,filtered,filteredSide,movingModulation);
        };
#if defined(__x86_64__) || defined(_M_X64)
        struct PendingTableNote {
            size_t slot;
            NotePostData post;
            double freq;
            std::array<double,2> rate,lod;
            std::array<float,2> stackLevel,width,amount;
            std::array<bool,2> top;
        };
        std::array<PendingTableNote,24> tableNotes;
        size_t tableCount=0;
        const auto tableShape=[](int shape,float scan){
            return (shape>=0&&shape<=2&&scan>0)||shape==3||(shape>=10&&shape<30)||shape>=31;
        };
        // Only allow a packet where the original code selects the same
        // AdjacentTable16 kernel. Keep sparse saw/pulse, all sample sources,
        // local modulation, all warp/FM, filter level-match accumulation,
        // and uncommon topologies on their original path.
        const std::array<bool,2> packetSaw{wave==0&&commonScanA==0.f,secondWave==0&&commonScanB==0.f};
        const bool packetTableFrame=packedMode==4&&packedTableBank!=nullptr&&batchPost&&voiceMode==0&&voiceWork.count>=8&&!matchFilter&&!localModulation&&preFilterDrive==0.f&&
            sharedScan&&sharedUnison&&cleanVco&&warp1==0&&warp2==0&&
            !sparseEligibleBlock[0]&&!sparseEligibleBlock[1]&&unison1>1&&unison2>1&&
            stackGeometry[0].total==16&&stackGeometry[1].total==16&&
            (!manualUnison||(wtSpread[0]==0&&wtSpread[1]==0))&&
            (packetSaw[0]||tableShape(wave,commonScanA))&&(packetSaw[1]||tableShape(secondWave,commonScanB))&&
            (wave!=1||detail[5]==0.f)&&(secondWave!=1||detail[5]==0.f)&&
            std::isfinite(commonScanA)&&std::isfinite(commonScanB);
#endif
#endif
        for(size_t workSlot=0;workSlot<voiceWork.count;){
            const auto voiceSlot=voiceWork.indices[workSlot];
            auto& v=voices[voiceSlot];
            if(!v.active&&v.retireRemaining<=0){voiceWork.retire(workSlot,s);continue;}
            ++workSlot;
            if(v.retireRemaining>0){const float t=float(v.retireRemaining)/v.retireLength;const float fade=.5f-.5f*std::cos(juce::MathConstants<float>::pi*t);v.lastL=v.tailL*fade;v.lastR=v.tailR*fade;sumVoice(voiceSlot,v.lastL,v.lastR);--v.retireRemaining;continue;}
            if(userSample(infinity::renderdispatch::sourceOf<SynthOnly>(v)) && v.sampleRevision!=renderMedia->sample->revision){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}
            if(localModulation&&!voiceSpecificLfos)voiceModulation=sharedMovingModulation;
            auto voiceLfoValues=lfoValues;
            bool memoHit=false;
            if(voiceSpecificLfos){
                const bool memo=groupedLocalLfos&&voiceWork.count>=4;
                memoHit=memo&&lfoMemo.restore(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);
                if(!memoHit){
                    if(memo)lfoMemo.begin(v.lfoPhase,v.lfoAge,v.lfoMemory);
                    voiceModulation={};
                    for(size_t lfo=0;lfo<3;++lfo){
                        if(!lfoEnabled[lfo])continue;
                        float value=lfoValues[lfo];
                        if(lfoModes[lfo]!=0&&!lfoMono[lfo]){
                            value=preparedLfos[lfo].output(curves[lfo],timing[lfo],v.lfoPhase[lfo],v.lfoAge[lfo],v.lfoMemory[lfo]);v.lfoAge[lfo]+=1/sr;advanceLfo(lfo,v.lfoPhase[lfo]);
                        }
                        voiceLfoValues[lfo]=value;routeDynamic(voiceModulation,lfo,value);
                    }
                    if(memo)lfoMemo.end(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);
                }
            }
            if(localModulation)routeDynamic(voiceModulation,3,v.env);
            const auto& movingModulation=localModulation?voiceModulation:sharedMovingModulation;
            const bool cacheLocalControls=groupedLocalControls&&voiceWork.count>=4;
            if(cacheLocalControls&&(!memoHit||!localControlsValid)){
                localControls=infinity::SharedVoiceControls::prepare(controlInputs,movingModulation,transitionReverse);
                localControlsValid=true;
            }
            const bool shareNoteControls=shareControls||cacheLocalControls;
            const auto& noteControls=cacheLocalControls?localControls:common;
            const auto levelForVoice=[&](int which,float base){float value=base;for(int i=0;i<levelRouteCounts[size_t(which)];++i){const auto& route=levelRoutes[size_t(which)][size_t(i)];if(!route.enabled)continue;const float source=route.source==9?v.env:voiceLfoValues[size_t(route.source-3)];value+=route.depth*(route.bipolar?2*source-1:source);}return juce::jlimit(0.f,1.f,value);};
            const float voiceSubLevel=sharedSub?commonSub:infinity::subGainTarget(levelForVoice(1,live[4]),subEnabled);
            const float voiceAttack=!shareNoteControls?juce::jlimit(0.0f,ampScale,movingModulation[4]==0?attack:attack*std::exp2(movingModulation[4]*3)):noteControls.attack;
            const bool voiceHasSub=(subLevel>0||v.subEnvelope>1.e-5f||levelRouteCounts[1]>0)&&(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer);
            const float modulatedRelease=!shareNoteControls?(movingModulation[9]==0?release:release*std::exp2(movingModulation[9]*2)):0.f;
            const float voiceRelease=!shareNoteControls?(declick?juce::jmax(voiceHasSub?.006f:.0015f,juce::jlimit(0.0f,ampScale,modulatedRelease)):juce::jlimit(0.0f,ampScale,modulatedRelease)):noteControls.release(declick,voiceHasSub);
            const float voiceAttackStep=!shareNoteControls?(movingModulation[4]==0.0f?attackStep:float(1.0/std::max(1.0,double(voiceAttack)*sr))):noteControls.attackStep;
            const float voiceSustain=!shareNoteControls?juce::jlimit(0.0f,1.0f,sustain+.5f*movingModulation[16]):noteControls.sustain;
            const float voiceDecayStep=!shareNoteControls?(movingModulation[15]==0?decayStep:decayStep/std::exp2(movingModulation[15]*2)):noteControls.decayStep;
            const bool usePreparedKinetics=staticNoteControls&&voiceWork.count>=4;
            const auto noteBit=uint32_t(1)<<voiceSlot;
            const bool preparedAlready=usePreparedKinetics&&(preparedNoteMask&noteBit)!=0;
            if(!preparedAlready){
                const float timingExponent=v.calibration.timing*commonTiming;
                if(timingExponent!=v.cachedTimingExponent){v.cachedTimingExponent=timingExponent;v.cachedTimingRatio=std::exp2(timingExponent);}
                if(usePreparedKinetics){
                    preparedNoteKinetics[voiceSlot]=infinity::PreparedNoteKinetics::make(sr,v.cachedTimingRatio,
                        attack,release,ampScale,decayStep,ampHold,declick,filterScale,filterA,filterD,filterR,filterHold);
                    preparedNoteMask|=noteBit;
                }
            }
            const auto& kinetics=preparedNoteKinetics[voiceSlot];
            const float timing=usePreparedKinetics?kinetics.timing:v.cachedTimingRatio;
            // The source synth only: faithful imported samples retain their
            // original gain and waveform, as does Digital mode.
            const float voiceSignature=infinity::renderdispatch::sourceOf<SynthOnly>(v)==0?signatureStrength:0.f;
            const auto& voiceAmpCurves=voiceSignature>0?signatureAmpCurves:originalAmpCurves;
            const auto& voiceFilterCurves=voiceSignature>0?signatureFilterCurves:originalFilterCurves;
            const float filterEnv=(upgraded||filterHold>0||filterContour)?
                (usePreparedKinetics?v.curvedFilter.nextPrepared(v.released,sr,filterS,voiceFilterCurves[0],voiceFilterCurves[1],voiceFilterCurves[2],kinetics.filter):
                v.curvedFilter.next(v.released,sr,juce::jmin(filterScale,filterA*timing),filterD*timing,filterS,juce::jmin(filterScale,filterR*timing),filterHold*timing,voiceFilterCurves[0],voiceFilterCurves[1],voiceFilterCurves[2])):
                v.filterEnvelope.next(v.released,sr,filterA,filterD,filterS,filterR);
            v.lifePhase+=1.7/sr;if(v.lifePhase>juce::MathConstants<double>::twoPi)v.lifePhase-=juce::MathConstants<double>::twoPi;
            float targetVoiceFc=commonCutoff;
            if(!shareCutoff){
                float voiceBaseFc=fc;
                float cutoffOctaves=(soundLife==0?0.f:soundLife*.07f*float(std::sin(v.lifePhase+v.calibration.cutoff*3)+v.calibration.cutoff))+movingModulation[1]*2+filterEnv*filterAmount+(v.velocity-(modernExpression?1.f:.5f))*filterVelocity+(upgraded?v.calibration.cutoff*character*.09f:0)+v.calibration.cutoff*detail[2]*filterSpreadScale;
                if(filterKeyTrack>0)cutoffOctaves+=infinity::filterKeyOctaves(v.pitch,filterKeyTrack);
                if(filterMode==6){
                    const float ceiling=juce::jmin(18000.0f,float(sr*.4));voiceBaseFc=juce::jmin(fc,ceiling);
                    // Compress positive envelope excursion into the available octave
                    // headroom instead of pinning note attacks at a hard frequency cap.
                    if(cutoffOctaves>0){const float room=std::log2(ceiling/voiceBaseFc);cutoffOctaves=room>0?room*std::tanh(cutoffOctaves/room):0;}
                }
                targetVoiceFc=juce::jlimit(20.0f,float(sr*.4),voiceBaseFc*v.cutoffRatio.get(cutoffOctaves));
            }
            if(v.smoothFc<=0)v.smoothFc=targetVoiceFc;else v.smoothFc+=(declick?cutoffSmoothing:1)*(targetVoiceFc-v.smoothFc);
            const float voiceFc=v.smoothFc;
            if(memoFilterCoefficients)filterCoefficientMemo.update(v.filterCoefficients,voiceFc,sr,filterMode,stereoFilters,voiceSignature>0);
            else v.filterCoefficients.update(voiceFc,sr,filterMode,stereoFilters,voiceSignature>0);
            const double voiceG=v.filterCoefficients.g;
            const float voiceOnePole=v.filterCoefficients.onePole;
            const float voiceRes=!shareNoteControls?juce::jlimit(0.0f,.95f,live[9]+.4f*movingModulation[10]):noteControls.resonance;
            visualCutoff=voiceFc;visualResonance=voiceRes;
            const float voiceDetune=!shareNoteControls?juce::jlimit(0.0f,.04f,smoothedDetune+.02f*movingModulation[2]):noteControls.detune;
            const float baseMix=!shareNoteControls?juce::jlimit(0.0f,1.0f,live[2]+.4f*movingModulation[8]):noteControls.baseMix;
            const float morphPosition=transitionAmount>0?std::pow(juce::jlimit(0.f,1.f,float(v.noteSeconds/transitionTime)),transitionExponent):0;
            const float voiceMix=baseMix+transitionAmount*((transitionReverse?1-morphPosition:morphPosition)-baseMix);
            v.noteSeconds+=1/sr;
            const auto bodyMix=shareNoteControls&&transitionAmount==0?(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0?noteControls.synthMix:noteControls.sampleMix):infinity::bodyMixer(voiceMix,live[0],live[1],infinity::renderdispatch::sourceOf<SynthOnly>(v)==0?density:0.f);
            const float baseGain1=bodyMix.a,baseGain2=infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&sampleLayer?live[1]:bodyMix.b;
            const float layerGainA=v.layerEnvelope[0].tick(layerA,v.released);
            const float layerGainB=v.layerEnvelope[1].tick(layerB,v.released);
            const float voiceGain1=baseGain1*layerGainA,voiceGain2=baseGain2*layerGainB;
            const float voiceWidth1=!shareNoteControls?juce::jlimit(0.0f,1.0f,width1+.5f*movingModulation[12]):noteControls.widthA;
            const float voiceWidth2=!shareNoteControls?juce::jlimit(0.0f,1.0f,width2+.5f*movingModulation[13]):noteControls.widthB;

            if(v.released&&declick&&(v.musicalTail.active||(voiceSignature>0&&timedEnvelope))){
                v.env=v.musicalTail.next(v.env,usePreparedKinetics?kinetics.tailRelease[size_t(voiceHasSub)]:juce::jmax(voiceHasSub?.006f:.0015f,juce::jmin(ampScale,voiceRelease*timing)),sr,voiceAmpCurves[2]);
            }else if((timedEnvelope||ampHold>0||ampContour)&&(upgraded||ampHold>0||ampContour)){
                v.env=usePreparedKinetics?v.curvedAmp.nextPrepared(v.released,sr,voiceSustain,voiceAmpCurves[0],voiceAmpCurves[1],voiceAmpCurves[2],kinetics.amp[size_t(voiceHasSub)]):
                    v.curvedAmp.next(v.released,sr,juce::jmin(ampScale,voiceAttack*timing),juce::jlimit(.005f,8.0f,float(1.0/(voiceDecayStep*sr))*timing),voiceSustain,juce::jmin(ampScale,voiceRelease*timing),ampHold*timing,voiceAmpCurves[0],voiceAmpCurves[1],voiceAmpCurves[2]);
            }else if(timedEnvelope){
                advanceTimedEnvelope(v.env,v.decaying,v.releaseStart,v.released,voiceAttackStep,
                    voiceDecayStep,voiceSustain,float(voiceRelease*sr));
            }else if(v.released){
                const float voiceReleaseFactor=movingModulation[9]==0.0f?(voiceHasSub?releaseFactorSub:releaseFactor):
                    voiceRelease==0.0f?0.0f:float(std::exp(-1.0/(voiceRelease*sr)));
                v.env*=voiceReleaseFactor;
            }else if(voiceSustain>=1.0f&&!v.decaying){
                const float voiceLegacyAttack=movingModulation[4]==0.0f?legacyAttackStep:
                    voiceAttack==0.0f?1.0f:float(1.0-std::exp(-double(voiceAttackStep)));
                v.env+=(1-v.env)*voiceLegacyAttack;
            }else if(!v.decaying){
                v.env=std::min(1.0f,v.env+voiceAttackStep);
                v.decaying=v.env>=1.0f;
            }else v.env+=juce::jlimit(-voiceDecayStep,voiceDecayStep,voiceSustain-v.env);
            if(v.released&&v.env<(v.musicalTail.active?.0003f:.0001f)){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}
            if(glideSeconds<=0||v.glideProgress>=1){v.pitch=v.note;v.glideProgress=1;}
            else {v.glideProgress=juce::jmin(1.0,v.glideProgress+glideStep);const double t=v.glideProgress;v.pitch=v.glideStart+(v.note-v.glideStart)*(t*t*(3-2*t));}
            if(voiceMode==1&&!v.released){monoGlideValid=true;monoGlidePitch=v.pitch;monoGlideChannel=v.channel;monoGlideSource=infinity::renderdispatch::sourceOf<SynthOnly>(v);}
            const auto drift=(character>0.0f||detail[0]>0||detail[5]>0||soundLife>0||voiceSignature>0||extensionDriftA>0||extensionDriftB>0)?v.drift.next(driftSlew,driftInterval):std::array<float,2>{};
            const double sampleCents=infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0?(soundLife*(3.5*drift[0]+2*v.calibration.tuneA)+double(drift[0])*detail[0]*wanderScale+board[0]*detail[1]*thermalScale+v.calibration.tuneA*detail[4]*voicePitchScale):0;
            const float pitchOffset=pitchAmount!=0&&(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer||samplePitchMod)
                ?pitchAmount*(1-pitchVelocity+pitchVelocity*v.velocity)*v.pitchEnvelope.next(v.released,sr,pitchAttack,pitchDecay,0,.03f):0;
            double playbackStep=0;
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0){
                const double sampleMotion=samplePitchMod
                    ?pitchOffset+4*(modulation[25]+movingModulation[25]):0.;
                const double sampleGlide=exp2OrUnity((v.pitch-v.note+sampleMotion)/12.+sampleCents/1200.);
                playbackStep=v.sampleStep*sampleOctave*sampleGlide*bendRatio*(concertPitch/440.0)*fineSampleRatio;
            }
            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;
            float sampleEndGain=1.f;
            const auto readRefinedLoop=[&](auto& loop,const float* l,const float* r,int start,int end,double& pos,
                                            double sourceRate,bool reverse,double step){
                auto value=loop.read(l,r,start,end,pos,juce::jmax(sampleLoopFade,declick&&!originalSample?1.5f:0.f)*sourceRate*.001,reverse,step);
                if(wideSampleSeamResearch&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==3&&
                    declick&&!originalSample&&sampleFidelity&&sampleLoopFade==0.f&&
                    infinity::sampleread::wideSeamResearch(loop,l,r,start,end,pos,sourceRate,sr,step,reverse,value))
                    ++candidate17WideSeamFrames;
                return value;
            };
            auto& sampleState=sampleVoiceState[voiceSlot];
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==4&&!originalSample){
                const auto& grainSample=audioSampleForSource(infinity::renderdispatch::sourceOf<SynthOnly>(v),v.sampleZone);
                if(grainFreeze&&!sampleState.cloud.frozen)sampleState.cloud.frozenPosition=grainPosition;sampleState.cloud.frozen=grainFreeze;const float granularPosition=grainFreeze?float(sampleState.cloud.frozenPosition):grainPosition;
                const auto grains=sampleState.granular.next(grainSample.audio->getReadPointer(0),v.sampleStart,v.sampleEnd,
                    std::abs(playbackStep)*grainOctave,sr,granularPosition,grainSize,grainDensity,grainSpray,grainSpread,grainReverse,sampleFidelity);
                if(sampleStereo&&grainSample.audio->getNumChannels()>1){const auto right=sampleState.granularRight.next(grainSample.audio->getReadPointer(1),v.sampleStart,v.sampleEnd,std::abs(playbackStep)*grainOctave,sr,granularPosition,grainSize,grainDensity,grainSpray,grainSpread,grainReverse,sampleFidelity);raw=(grains[0]+right[1])*.5f;rawSide=(grains[0]-right[1])*.5f;}
                else {raw=(grains[0]+grains[1])*.5f;rawSide=(grains[0]-grains[1])*.5f;}
            }else if(infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0){
                const auto& sample=audioSampleForSource(infinity::renderdispatch::sourceOf<SynthOnly>(v),v.sampleZone);
                if(declick&&!v.sampleLoop&&!originalSample)
                    sampleEndGain=infinity::sampleread::endFade(v.samplePosition,v.sampleStart,v.sampleEnd,playbackStep,sr*.0015);
                if(userSample(infinity::renderdispatch::sourceOf<SynthOnly>(v))&&v.sampleZone>=0){
                    const auto& region=renderMedia->sample->regions[size_t(v.sampleZone)];
                    const bool looping=v.sampleLoop&&!(region.loop==2&&v.released);
                    const bool reverse=v.sampleStep<0;
                    if(!refined&&looping&&((!reverse&&v.samplePosition>v.mappedLoopEnd)||(reverse&&v.samplePosition<v.sampleLoopStart))){
                        const double length=v.mappedLoopEnd-v.sampleLoopStart+1;
                        double x=std::fmod(v.samplePosition-v.sampleLoopStart,length);if(x<0)x+=length;v.samplePosition=v.sampleLoopStart+x;
                    }
                    const bool refinedLoop=refined&&looping&&(reverse?v.samplePosition<=v.mappedLoopEnd:v.samplePosition>=v.sampleLoopStart);
                    if(!refinedLoop&&(v.samplePosition<v.sampleStart||v.samplePosition>v.sampleEnd)){
                        v.sampleFinished=true;if(!sampleLayer){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}
                    }
                    if(!v.sampleFinished){
                        const auto* l=sample.audio->getReadPointer(0);const auto* r=sample.audio->getReadPointer(juce::jmin(1,sample.audio->getNumChannels()-1));
                        std::array<float,2> value;
                        const bool inLoop=looping&&v.samplePosition>=v.sampleLoopStart&&v.samplePosition<=v.mappedLoopEnd;
                        const double step=std::abs(playbackStep);
                        if(refinedLoop)value=readRefinedLoop(sampleState.fidelityLoop,l,r,v.sampleLoopStart,v.mappedLoopEnd,v.samplePosition,sample.sampleRate,reverse,step);
                        else if(inLoop&&sampleLoopFade>0&&!refined)value=infinity::sampleread::loop(l,r,v.sampleLoopStart,v.mappedLoopEnd,v.samplePosition,sampleLoopFade*sample.sampleRate*.001,reverse);
                        else if(refined)value=infinity::sampleread::FidelityReader::stereo(l,r,v.sampleStart,v.sampleEnd,v.samplePosition,step);
                        else value={infinity::sampleread::cubic(l,v.sampleStart,v.sampleEnd,v.samplePosition),infinity::sampleread::cubic(r,v.sampleStart,v.sampleEnd,v.samplePosition)};
                        raw=(value[0]+value[1])*.5f;rawSide=(value[0]-value[1])*.5f;
                    }
                }else{
                const int fade=juce::jmin(int(sample.sampleRate*.025),(v.sampleEnd-v.sampleStart)/4);
                const bool smoothLoop=v.sampleLoop&&v.sampleLoopStart>0&&v.sampleStep>0&&fade>2;
                const int loopStart=juce::jlimit(v.sampleStart,juce::jmax(v.sampleStart,v.sampleEnd-2*fade),v.sampleLoopStart);
                if(refined&&sampleFidelity&&v.sampleLoop){
                    const auto* l=sample.audio->getReadPointer(0);const auto* r=sample.audio->getReadPointer(juce::jmin(1,sample.audio->getNumChannels()-1));
                    const bool reverse=v.sampleStep<0;const int sustainStart=juce::jlimit(v.sampleStart,v.sampleEnd,v.sampleLoopStart);
                    const double step=std::abs(playbackStep);
                    const auto value=(reverse||v.samplePosition>=sustainStart)?readRefinedLoop(sampleState.fidelityLoop,l,r,sustainStart,v.sampleEnd,v.samplePosition,sample.sampleRate,reverse,step):infinity::sampleread::FidelityReader::stereo(l,r,v.sampleStart,v.sampleEnd,v.samplePosition,step);
                    raw=(value[0]+value[1])*.5f;rawSide=(value[0]-value[1])*.5f;
                }else if(sampleLoopFade>0&&v.sampleLoop){
                    const auto* l=sample.audio->getReadPointer(0);const auto* r=sample.audio->getReadPointer(juce::jmin(1,sample.audio->getNumChannels()-1));
                    const auto blended=sampleFidelity?infinity::sampleread::loop(l,r,v.sampleStart,v.sampleEnd,v.samplePosition,sampleLoopFade*sample.sampleRate*.001,v.sampleStep<0):infinity::SampleCloud::loop(l,r,v.sampleStart,v.sampleEnd,v.samplePosition,sampleLoopFade*sample.sampleRate*.001,v.sampleStep<0);raw=(blended[0]+blended[1])*.5f;rawSide=(blended[0]-blended[1])*.5f;
                }else{
                if(v.samplePosition<v.sampleStart||v.samplePosition>v.sampleEnd){
                    if(!v.sampleLoop){if(!sampleLayer){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}v.sampleFinished=true;v.samplePosition=juce::jlimit(double(v.sampleStart),double(v.sampleEnd),v.samplePosition);}
                    const double start=smoothLoop?loopStart+fade:v.sampleStart,length=double(v.sampleEnd)-start;
                    const double offset=std::fmod(v.samplePosition-start,juce::jmax(1.0,length));v.samplePosition=start+(offset<0?offset+length:offset);
                }
                const auto read=[&](int channel,double position){const auto* data=sample.audio->getReadPointer(juce::jmin(channel,sample.audio->getNumChannels()-1));if(sampleFidelity)return infinity::sampleread::cubic(data,v.sampleStart,v.sampleEnd,position);const int index=juce::jlimit(v.sampleStart,v.sampleEnd-1,int(position));return data[index]+float(position-index)*(data[index+1]-data[index]);};
                float left,right;
                if(refined&&sampleFidelity){const auto value=infinity::sampleread::FidelityReader::stereo(sample.audio->getReadPointer(0),sample.audio->getReadPointer(juce::jmin(1,sample.audio->getNumChannels()-1)),v.sampleStart,v.sampleEnd,v.samplePosition,std::abs(playbackStep));left=value[0];right=value[1];}
                else {left=read(0,v.samplePosition);right=read(1,v.samplePosition);}
                if(smoothLoop&&v.samplePosition>v.sampleEnd-fade){const float t=float((v.samplePosition-v.sampleEnd+fade)/fade);const double head=loopStart+v.samplePosition-v.sampleEnd+fade;left+=(read(0,head)-left)*t;right+=(read(1,head)-right)*t;}
                raw=v.sampleFinished?0:(left+right)*.5f;rawSide=v.sampleFinished?0:(left-right)*.5f;
                if(declick&&v.sampleLoop&&!smoothLoop){const float edge=juce::jlimit(1.0f,float(v.sampleEnd-v.sampleStart)/4,float(sample.sampleRate*.0015));const float distance=float(std::min(v.samplePosition-v.sampleStart,double(v.sampleEnd)-v.samplePosition));if(distance<edge){const float smooth=.5f-.5f*std::cos(juce::MathConstants<float>::pi*juce::jlimit(0.0f,1.0f,distance/edge));raw*=smooth;rawSide*=smooth;}}
                }
                }
                v.samplePosition+=playbackStep;
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&!v.sampleFinished){
                const auto& sample=audioSampleForSource(infinity::renderdispatch::sourceOf<SynthOnly>(v),v.sampleZone);
                sampleState.cloud.mix+=cloudMixSlew*(cloudMix-sampleState.cloud.mix);
                if(grainFreeze&&!sampleState.cloud.frozen)sampleState.cloud.frozenPosition=juce::jlimit(0.0,1.0,(v.samplePosition-v.sampleStart)/juce::jmax(1,v.sampleEnd-v.sampleStart));
                sampleState.cloud.frozen=grainFreeze;
                if(cloudMix>0||sampleState.cloud.mix>.00001f){
                    const auto wet=sampleState.cloud.next(sample.audio->getReadPointer(0),sample.audio->getReadPointer(juce::jmin(1,sample.audio->getNumChannels()-1)),v.sampleStart,v.sampleEnd,std::abs(playbackStep)*grainOctave,sr,grainFreeze?float(sampleState.cloud.frozenPosition):grainPosition,grainSize,grainDensity,grainSpray,grainSpread,grainReverse,sampleFidelity);
                    raw+=sampleState.cloud.mix*((wet[0]+wet[1])*.5f-raw);rawSide+=sampleState.cloud.mix*((wet[0]-wet[1])*.5f-rawSide);
                }
                if(sampleSmear>0||sampleDarken>0||sampleState.samplePolish.smear>.00001f||sampleState.samplePolish.dark>.00001f){const auto wet=sampleState.samplePolish.process({raw+rawSide,raw-rawSide},sr,sampleSmear,sampleDarken);raw=(wet[0]+wet[1])*.5f;rawSide=(wet[0]-wet[1])*.5f;}
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0){const float scale=sampleEndGain*sampleGain*v.mappedGain*(sampleFidelity?1.0f/.14f:1.0f);raw*=scale;rawSide*=scale*sampleWidth;panSignal(raw,rawSide,juce::jlimit(-1.f,1.f,pan[4]+(sampleFidelity?v.mappedPan:0.f)));if(!declick)v.sampleDirectionFade.resetFade();v.sampleDirectionFade.process(raw,rawSide);bypass+=raw*(1-live[5]);bypassSide+=rawSide*(1-live[5]);raw*=live[5];rawSide*=live[5];}
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer){
            const auto driftRatios=driftControls.ratios(drift,board,v.calibration,voiceSignature,signatureOnlyDrift);
            const double driftA=driftRatios[0],driftB=driftRatios[1];
            const double pitchExponent=(v.pitch+pitchOffset+4*(modulation[25]+movingModulation[25])-69.0)/12.0;
            if(pitchExponent!=v.cachedPitchExponent){v.cachedPitchExponent=pitchExponent;v.cachedPitchRatio=std::pow(2.0,pitchExponent);}
            const double freq=concertPitch*bendRatio*v.cachedPitchRatio;
            const bool shareFoundation=weight>0.f&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&density>0.f&&subRatio==.5;
            // A continuously advanced virtual sub phase prevents added octave
            // foundation from restarting out of phase as SUB is automated.
            const auto readWave=[&](double phase,int shape,float scan,double increment=0,bool force=false,float lodHint=-1){if(shape==1&&detail[5]>0){const double x=phase-std::floor(phase),split=.48+detail[5]*drift[1]*pulseDriftScale;phase=x<split?.48*x/split:.48+.52*(x-split)/(1-split);}return shape==30?(cleanVco?renderTable.quality->sample(phase,scan,increment,lodHint):renderTable.table->sample(phase,scan)):oscillatorFrameSample(phase,shape,scan,increment,cleanVco,force,lodHint);};
            const float scanA=sharedScan?commonScanA:juce::jlimit(0.f,1.f,juce::jlimit(0.f,1.f,scanWithRoutes(0,scanned[0],voiceLfoValues,v.env)+modulation[23])+movingModulation[23]),scanB=sharedScan?commonScanB:independentWTPos?scanWithRoutes(1,scanned[1],voiceLfoValues,v.env):scanA;
            const auto readWarp=[&](double phase,int shape,int mode,float amount,float mod,float scan,double increment=0,bool force=false,float lodHint=-1){
                if(mode==1||mode==4)phase+=mod*amount*1.5;
                else if(mode==2){const double t=phase-std::floor(phase);phase=cleanVco?(t<.5?t*(1+amount):.5*(1+amount)+(t-.5)*(1-amount)):t+((1-std::abs(t*2-1))-t)*amount;}
                else if(mode==3){const double t=phase-std::floor(phase),split=.5+.45*amount;phase=t<split?.5*t/split:.5+.5*(t-split)/(1-split);}
                return readWave(phase,shape,scan,increment,force,lodHint);
            };
            float subModulator=0;
            // Sub phase and the FM source stay independent of its audible gain.
            // The sub follows the same VCA as A/B throughout release.
            v.subEnvelope+=(declick?subGainSmoothing:1.f)*(voiceSubLevel-v.subEnvelope);
            if(voiceSubLevel==0&&v.subEnvelope<1.e-6f)v.subEnvelope=0;
            if(shareFoundation||v.subEnvelope>0||warp1==4||warp2==4){v.subPhase+=freq*subRatio/sr;if(v.subPhase>=1||v.subPhase<0)v.subPhase-=std::floor(v.subPhase);}
            if(v.subEnvelope>0||warp1==4||warp2==4){const double subIncrement=freq*subRatio/sr;subModulator=cleanVco&&subShape>=3?oscillatorFrameSample(v.subPhase,subShape,0,subIncrement,true):oscillatorSample(v.subPhase,subShape);if(cleanVco){const double increment=subIncrement;if(subShape==0)subModulator-=analoguePolyBlep(v.subPhase,increment);if(subShape==1)subModulator+=analoguePolyBlep(v.subPhase,increment)-analoguePolyBlep(v.subPhase-.48,increment);if(std::abs(increment)>=.5)subModulator=0;}
                const float carrier=juce::jlimit(0.f,1.f,baseGain1+baseGain2);
                rawSub=infinity::subVoltage(v.subEnvelope,carrier)*infinity::subBody(subModulator);
            }
            if(weight>0.f&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){
                const float oscillatorLevel=juce::jlimit(0.f,1.f,voiceGain1+voiceGain2);
                const float existingOctaveSub=subRatio==.5?voiceSubLevel:0.f;
                foundation=lowWeight.addFoundation(freq,v.weightPhase,oscillatorLevel,existingOctaveSub,weight);
                // Identical phases in normal note-on use cost nothing extra.
                // Crossfade phase references if SUB/weight were toggled mid-note.
                if(shareFoundation&&std::abs(v.subPhase-v.weightPhase)>1.e-10)
                    foundation+=density*(lowWeight.foundationAtPhase(freq,v.subPhase,oscillatorLevel,existingOctaveSub,weight)-foundation);
            }
            v.idleRateA=freq*tune1*driftA/sr;v.idleRateB=freq*tune2*driftB/sr;
            const auto readModulator=[&](double phase,int shape,float scan,double increment){
                if(cleanVco&&std::abs(increment)>=.5)return 0.f;
                float value=readWave(phase,shape,scan,increment);
                if(cleanVco&&scan==0){
                    if(shape==0)value-=analoguePolyBlep(phase,increment);
                    if(shape==1)value+=analoguePolyBlep(phase,increment)-analoguePolyBlep(phase-(.48+detail[5]*drift[1]*pulseDriftScale),increment);
                }
                return value;
            };
            const float sourceA=warp2==4?subModulator:warp2==1?readModulator(v.phaseA.main(),wave,scanA,v.idleRateA*unisonRates1[0]):0.0f;
            const float sourceB=warp1==4?subModulator:warp1==1?readModulator(v.phaseB.main(),secondWave,scanB,v.idleRateB*unisonRates2[0]):0.0f;
            const auto stack=[&](infinity::OscillatorPhaseBank& phaseBank,double rate,const auto& rates,
                                  int count,int shape,float width,float gain,float /*blend*/,float detuneScale,double offset,int requestedWarp,float amount,float modulator,float scan,int oscillator){
                const int warp=SynthOnly?0:requestedWarp;
                auto& phase=phaseBank.main();auto extras=phaseBank.extras();
                const auto rememberWarp=[&]{v.priorWarpMod[size_t(oscillator)]=modulator;v.priorWarpAmount[size_t(oscillator)]=amount;v.priorWarpSpread[size_t(oscillator)]=manualUnison?warpSpread[size_t(oscillator)]:0;v.priorWarpMode[size_t(oscillator)]=warp;};
                const auto oscIndex=size_t(oscillator);
                const bool sparseEligible=sparseEligibleBlock[oscIndex]&&
                    count==16&&warp==0&&scan==0&&(!manualUnison||wtSpread[oscIndex]==0)&&
                    (shape==0||(shape==1&&detail[5]==0.f))&&width>0.f&&gain>0.f&&
                    voiceDetune==smoothedDetune&&rate>0.&&rate<(shape==0?.006:.004)&&
                    rate<512.*unisonRateRamps[oscIndex].topMipRateLimit()&&
                    stackMinWeight[oscIndex]>0.f&&sparseOscWork.available(oscIndex,voiceSlot);
                if(sparseEligibleBlock[oscIndex]&&!sparseEligible)
                    sparseOscWork.flushOne(oscIndex,voiceSlot,phaseBank.data(),true);
                if(gain==0.0f){
                    rememberWarp();phase+=rate*rates[0];
                    if(!sharedUnison||phase<0||phase>=1)phase-=std::floor(phase);
                    return;
                }
                const auto& geometry=stackGeometry[size_t(oscillator)];const auto& settings=unisonSettings[size_t(oscillator)];
                const float spreadDelta=voiceDetune-smoothedDetune;
                // Unwarped unison taps share their base bandwidth. Add the
                // precomputed detune logarithm instead of calling log2 for
                // every voice. FM/PWM and moving spread retain the full path.
                const bool reuseLod=sharedUnison&&cleanVco&&warp==0&&spreadDelta==0&&(shape>=3||scan>0||(manualUnison&&wtSpread[size_t(oscillator)]>0));
                // When all tap bandwidths are inside mip zero, the cached
                // continuous ramp bound proves the exact existing LOD result.
                const bool allTopMip=reuseLod&&std::abs(rate)<unisonRateRamps[size_t(oscillator)].topMipRateLimit();
                double baseLod=0;
                if(reuseLod&&!allTopMip){
                    const auto index=size_t(oscillator);
                    if(rate!=v.cachedLodRate[index]){
                        v.cachedLodRate[index]=rate;
                        v.cachedBaseLod[index]=std::log2(std::max(1.e-30,std::abs(rate)*1024));
                    }
                    baseLod=v.cachedBaseLod[index];
                }
                const float widthBalance=voiced&&count>1?(width==baseStackWidth[size_t(oscillator)]?baseStackWidthGain[size_t(oscillator)]:1/std::sqrt(1+width*width*geometry.spreadPower)):1.f;
                const float stackLevel=gain*widthBalance*stackInverseNorm[size_t(oscillator)];
                if(sparseEligible&&stackLevel*stackMinWeight[oscIndex]>0.f){
                    sparseOscWork.render(oscIndex,voiceSlot,phaseBank.data(),rates.data(),
                        geometry.weights.data(),geometry.stereoSpread.data(),rate,1.f,stackLevel,width,raw,rawSide);
                    rememberWarp();return;
                }
                if(sparseEligible)sparseOscWork.flushOne(oscIndex,voiceSlot,phaseBank.data(),true);
                const double detuneOffset=0.5198603854*spreadDelta*detuneScale;
#if defined(__x86_64__) || defined(_M_X64)
                // Evaluate only at table/warp dispatch. The actual tap rates
                // are bounded by the continuous cached ratio bank and maximum
                // current spread, with a conservative margin below Nyquist.
                const auto canVectorWarp16=[&]{
                    if(!useAvx2Saw||geometry.total!=16||!(rate>0.)||!(width>0.f)||
                       !(stackLevel*stackMinWeight[oscIndex]>0.f))return false;
                    const double offsetBound=std::abs(detuneOffset)*stackMaxSpread[oscIndex];
                    return offsetBound<.99&&rate*(1.+offsetBound)<511.*unisonRateRamps[oscIndex].topMipRateLimit();
                };
#endif
                if(sharedUnison&&count>1&&shape==0&&warp==0&&scan==0
                    &&(!manualUnison||wtSpread[size_t(oscillator)]==0)){
                    const float edgeAmount=cleanVco?1.f:character;
                    // The ramp's conservative maximum ratio bounds every tap.
                    // Phases are normalized at note-on, idle advance and
                    // every render path; all 16 gains must be nonzero.
                    const bool positiveBound=detuneOffset==0.&&rate>0.&&
                        rate<512.*unisonRateRamps[size_t(oscillator)].topMipRateLimit()&&width>0.f&&
                        stackLevel*stackMinWeight[size_t(oscillator)]>0.f;
                    const bool positive16=geometry.total==16&&positiveBound;
                    const bool positive8=newSaw8&&geometry.total==8&&positiveBound;
#if defined(__x86_64__) || defined(_M_X64)
                    if(useAvx2Saw&&positive8){
                        infinity::renderPositiveSaw8(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        countKernel(8,0);rememberWarp();return;
                    }
                    if(useAvx2Saw&&positive16){
                        infinity::renderPositiveSaw16(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(useAvx2Saw&&geometry.total>=16&&geometry.total%8==0){
                        infinity::renderSawContiguous(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,edgeAmount,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(useAvx2Saw&&geometry.total>=12){
                        infinity::renderSawAvx2(phase,extras.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,edgeAmount,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();
                        return;
                    }
#elif defined(__aarch64__) || defined(_M_ARM64)
                    if(positive8){
                        infinity::positiveNeon::render16<false,8>(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        countKernel(8,0);rememberWarp();return;
                    }
                    if(positive16){
                        infinity::positiveNeon::render16<false>(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    const auto mixTap=[&](size_t tap,double increment,float sample){
                        const float level=stackLevel*geometry.weights[tap];
                        if(level==0||(cleanVco&&std::abs(increment)>=.5))return;
                        raw+=sample*level;
                        if(width>0)rawSide+=sample*level*width*geometry.stereoSpread[tap];
                    };
                    const auto renderTap=[&](size_t tap,double& position){
                        const double increment=rate*rates[tap]*(detuneOffset==0.0?1.0:1.0+detuneOffset*geometry.spread[tap]);
                        position+=increment;
                        if(position<0||position>=1)position-=std::floor(position);
                        const float saw=float(2*position-1);
                        mixTap(tap,increment,edgeAmount==0.f?saw:saw-edgeAmount*sawEdgeCorrection(position,increment));
                    };
                    renderTap(0,phase);
                    size_t tap=1;
#if defined(__SSE2__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
                    for(;tap+1<size_t(geometry.total);tap+=2){
                        auto* positions=extras.data()+tap-1;
                        double increments[2];
                        float saws[2];
                        #if defined(__aarch64__) || defined(_M_ARM64)
                        if(infinity::neon::saw(
#else
                        if(advanceSawPair(
#endif
                            positions,rates.data()+tap,geometry.spread.data()+tap,
                                          rate,detuneOffset,edgeAmount,increments,saws)){
                            mixTap(tap,increments[0],saws[0]);
                            mixTap(tap+1,increments[1],saws[1]);
                        }else{
                            renderTap(tap,positions[0]);
                            renderTap(tap+1,positions[1]);
                        }
                    }
#endif
                    for(;tap<size_t(geometry.total);++tap)renderTap(tap,extras[tap-1]);
                    rememberWarp();
                    return;
                }
                // The common unwarped pulse stack uses the same ordered mix
                // and BLEP correction as the scalar path, two taps per SSE2
                // operation. Pulse drift, scan and PWM keep the full path.
                if(sharedUnison&&count>1&&shape==1&&warp==0&&scan==0&&detail[5]==0.f
                    &&(!manualUnison||wtSpread[size_t(oscillator)]==0)){
                    const float edgeAmount=cleanVco?1.f:character;
                    const bool positiveBound=detuneOffset==0.&&rate>0.&&
                        rate<512.*unisonRateRamps[size_t(oscillator)].topMipRateLimit()&&width>0.f&&
                        stackLevel*stackMinWeight[size_t(oscillator)]>0.f;
                    const bool positive16=geometry.total==16&&positiveBound;
#if defined(__aarch64__) || defined(_M_ARM64)
                    const bool positive8=newPulse8&&geometry.total==8&&positiveBound;
#endif
#if defined(__x86_64__) || defined(_M_X64)
                    if(useAvx2Saw&&positive16){
                        infinity::renderPositivePulse16(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(useAvx2Saw&&geometry.total>=16&&geometry.total%8==0){
                        infinity::renderPulseContiguous(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,edgeAmount,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(useAvx2Saw&&geometry.total>=8){
                        infinity::renderPulseAvx2(phase,extras.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,edgeAmount,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();return;
                    }
#elif defined(__aarch64__) || defined(_M_ARM64)
                    if(positive8){
                        infinity::positiveNeon::render16<true,8>(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        countKernel(8,1);rememberWarp();return;
                    }
                    if(positive16){
                        infinity::positiveNeon::render16<true>(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,edgeAmount,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    const auto mixTap=[&](size_t tap,double increment,float sample){
                        const float level=stackLevel*geometry.weights[tap];
                        if(level==0||(cleanVco&&std::abs(increment)>=.5))return;
                        raw+=sample*level;
                        if(width>0)rawSide+=sample*level*width*geometry.stereoSpread[tap];
                    };
                    const auto renderTap=[&](size_t tap,double& position){
                        const double increment=rate*rates[tap]*(detuneOffset==0.0?1.0:1.0+detuneOffset*geometry.spread[tap]);
                        position+=increment;
                        if(position<0||position>=1)position-=std::floor(position);
                        mixTap(tap,increment,infinity::plainPulse(position,increment,edgeAmount));
                    };
                    renderTap(0,phase);
                    size_t tap=1;
#if defined(__SSE2__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
                    for(;tap+1<size_t(geometry.total);tap+=2){
                        auto* positions=extras.data()+tap-1;
                        double increments[2];float pulses[2];
                        #if defined(__aarch64__) || defined(_M_ARM64)
                        if(infinity::neon::pulse(
#else
                        if(infinity::advancePulsePair(
#endif
                            positions,rates.data()+tap,geometry.spread.data()+tap,
                                                      rate,detuneOffset,edgeAmount,increments,pulses)){
                            mixTap(tap,increments[0],pulses[0]);mixTap(tap+1,increments[1],pulses[1]);
                        }else{renderTap(tap,positions[0]);renderTap(tap+1,positions[1]);}
                    }
#endif
                    for(;tap<size_t(geometry.total);++tap)renderTap(tap,extras[tap-1]);
                    rememberWarp();
                    return;
                }
                // Plain sine and legacy triangle share the same phase SIMD path.
                // Clean band-limited triangles must keep the existing table renderer.
                if(sharedUnison&&count>1&&(shape==2||(shape==3&&!cleanVco))&&warp==0&&scan==0
                    &&(!manualUnison||wtSpread[size_t(oscillator)]==0)){
#if defined(__x86_64__) || defined(_M_X64)
                    if(shape==2&&useAvx2Saw&&geometry.total>=16&&geometry.total%8==0){
                        infinity::renderSineContiguous(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(shape==2&&useAvx2Saw&&geometry.total>=12){
                        infinity::renderSineAvx2(phase,extras.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,detuneOffset,stackLevel,width,cleanVco,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    const auto mixTap=[&](size_t tap,double increment,float sample){
                        const float level=stackLevel*geometry.weights[tap];
                        if(level==0||(cleanVco&&std::abs(increment)>=.5))return;
                        raw+=sample*level;
                        if(width>0)rawSide+=sample*level*width*geometry.stereoSpread[tap];
                    };
                    const auto renderTap=[&](size_t tap,double& position){
                        const double increment=rate*rates[tap]*(detuneOffset==0.0?1.0:1.0+detuneOffset*geometry.spread[tap]);
                        position+=increment;
                        if(position<0||position>=1)position-=std::floor(position);
                        mixTap(tap,increment,infinity::plainSmoothWave(position,shape));
                    };
                    renderTap(0,phase);
                    size_t tap=1;
#if defined(__SSE2__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
                    for(;tap+1<size_t(geometry.total);tap+=2){
                        auto* positions=extras.data()+tap-1;
                        double increments[2];float waveSamples[2];
                        #if defined(__aarch64__) || defined(_M_ARM64)
                        if((shape==2&&geometry.total>=12)
                            ?infinity::neon::preciseSine(positions,rates.data()+tap,geometry.spread.data()+tap,
                                rate,detuneOffset,increments,waveSamples)
                            :infinity::neon::smooth(positions,rates.data()+tap,geometry.spread.data()+tap,
                                rate,detuneOffset,shape,increments,waveSamples)){
#else
                        if(infinity::advanceSmoothPair(positions,rates.data()+tap,geometry.spread.data()+tap,
                                rate,detuneOffset,shape,increments,waveSamples)){
#endif
                            mixTap(tap,increments[0],waveSamples[0]);mixTap(tap+1,increments[1],waveSamples[1]);
                        }else{renderTap(tap,positions[0]);renderTap(tap+1,positions[1]);}
                    }
#endif
                    for(;tap<size_t(geometry.total);++tap)renderTap(tap,extras[tap-1]);
                    rememberWarp();
                    return;
                }
                // A clean, unwarped custom stack shares its two frame pointers
                // and interpolation fraction across all taps of this note.
                if(reuseLod&&count>1&&shape==30&&(!manualUnison||wtSpread[size_t(oscillator)]==0)
                    &&std::isfinite(scan)&&std::isfinite(rate)){
                    const auto frame=renderTable.quality->frameRead(scan);
                    const auto& logarithms=unisonRateRamps[size_t(oscillator)].logarithms;
                    const auto renderTap=[&](size_t tap,double& position){
                        const double increment=rate*rates[tap];
                        position+=increment;
                        if(position<0||position>=1)position-=std::floor(position);
                        const float level=stackLevel*geometry.weights[tap];
                        if(level==0||std::abs(increment)>=.5)return;
                        const float lod=allTopMip?0.f:juce::jlimit(0.f,8.f,float(baseLod+logarithms[tap]));
                        const float weighted=frame.sampleWrapped(position,lod)*level;
                        raw+=weighted;
                        if(width>0)rawSide+=weighted*width*geometry.stereoSpread[tap];
                    };
                    renderTap(0,phase);
                    for(size_t tap=1;tap<size_t(geometry.total);++tap)
                        renderTap(tap,extras[tap-1]);
                    rememberWarp();
                    return;
                }
                // Ordinary bandlimited built-in tables share the same two
                // immutable frame bases across an unwarped unison stack.
                if(reuseLod&&count>1&&rate!=0.0&&std::isfinite(rate)&&std::isfinite(scan)
                    &&((shape>=0&&shape<=2&&scan>0)||shape==3||(shape>=10&&shape<30)||shape>=31)
                    &&(shape!=1||detail[5]==0.f)
                    &&(!manualUnison||wtSpread[size_t(oscillator)]==0)){
                    const auto frame=infinity::BuiltinFrameRead::prepare(builtinMipBank().data(),
                        shape>30?shape-1:shape,scan);
                    const auto& logarithms=unisonRateRamps[size_t(oscillator)].logarithms;
#if defined(__x86_64__) || defined(_M_X64)
                    // Full positive stack: same adjacent float pairs, all mips;
                    // retain original path for every unsupported configuration.
                    if(useAvx2Saw&&geometry.total==16&&rate>0.&&width>0.f&&
                       rate<512.*unisonRateRamps[oscIndex].topMipRateLimit()&&stackLevel*stackMinWeight[oscIndex]>0.f){
                        // Same exact adjacent interpolation, but read the already rounded
                        // value/difference pair rather than load and subtract two floats.
                        // Modes 0/1 use prior adjacent interpolation. Mode 2/4 uses
                        // scalar loads + AVX2 arithmetic; 3 uses AVX2 gather. No change
                        // to phase, mip selection, morph, pan, gain or accumulation.
                        if(packedTableBank!=nullptr&&packedMode>=2){
                            const auto* first=packedTableBank+(frame.first-builtinMipBank().data());
                            const auto* second=packedTableBank+(frame.second-builtinMipBank().data());
                            const infinity::PackedFrameRead packed{first,second,frame.frameMix};
                            if(packedMode==3)
                                infinity::renderPackedTable16(phaseBank.data(),rates.data(),logarithms.data(),geometry.weights.data(),
                                    geometry.stereoSpread.data(),rate,baseLod,allTopMip,packed,stackLevel,width,raw,rawSide);
                            else
                                infinity::renderPackedTable16Scalar(phaseBank.data(),rates.data(),logarithms.data(),geometry.weights.data(),
                                    geometry.stereoSpread.data(),rate,baseLod,allTopMip,packed,stackLevel,width,raw,rawSide);
                            if(packedMode>=2)++candidate14PackedFrames;
                            rememberWarp();return;
                        }
                        infinity::renderAdjacentTable16(phaseBank.data(),rates.data(),logarithms.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                            frame,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
                    // Eight aligned phase lanes measured faster at 8+ taps,
                    // including mip-zero and single-frame interpolation.
                    if(useAvx2Saw&&geometry.total>=8&&geometry.total%8==0){
                        infinity::renderTableContiguous(phaseBank.data(),rates.data(),logarithms.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,baseLod,allTopMip,frame,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
                    if(useAvx2Saw&&!allTopMip&&frame.frameMix!=0.f&&geometry.total>=12){
                        infinity::renderTableAvx2(phase,extras.data(),rates.data(),logarithms.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,
                            rate,baseLod,false,frame,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#elif defined(__aarch64__) || defined(_M_ARM64)
                    if(newPacked&&(geometry.total==8||geometry.total==16)&&rate>0.&&width>0.f&&
                       rate<512.*unisonRateRamps[oscIndex].topMipRateLimit()&&stackLevel*stackMinWeight[oscIndex]>0.f){
                        const auto first=size_t(frame.first-builtinMipBank().data())/(9*512);
                        const auto& packed=diagnosticPackedAllBank();
                        const auto renderPacked=[&](auto n){
                            infinity::renderPackedBuiltinPositive<decltype(n)::value>(phaseBank.data(),rates.data(),logarithms.data(),
                                geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                                packed[first],packed[first+1],frame.frameMix,stackLevel,width,raw,rawSide);
                        };
                        if(geometry.total==8)renderPacked(std::integral_constant<int,8>{});
                        else renderPacked(std::integral_constant<int,16>{});
                        countKernel(geometry.total,2);rememberWarp();return;
                    }
                    if(allTopMip&&geometry.total==16&&rate>0.&&width>0.f&&
                       stackLevel*stackMinWeight[oscIndex]>0.f){
                        const auto first=size_t(frame.first-builtinMipBank().data())/(9*512);
                        const auto& packed=builtinPackedMip0Bank();
                        infinity::renderPackedMip0Positive16(phaseBank.data(),rates.data(),geometry.weights.data(),
                            geometry.stereoSpread.data(),rate,packed[first],packed[first+1],
                            frame.frameMix,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    const auto renderTap=[&](size_t tap,double& position){
                        const double increment=rate*rates[tap];
                        position+=increment;
                        if(position<0||position>=1)position-=std::floor(position);
                        const float level=stackLevel*geometry.weights[tap];
                        if(level==0||std::abs(increment)>=.5)return;
                        const float sample=allTopMip?frame.sampleMip0Wrapped(position):
                            frame.sampleWrapped(position,juce::jlimit(0.f,8.f,float(baseLod+logarithms[tap])));
                        raw+=sample*level;
                        if(width>0)rawSide+=sample*level*width*geometry.stereoSpread[tap];
                    };
                    renderTap(0,phase);
                    for(size_t tap=1;tap<size_t(geometry.total);++tap)
                        renderTap(tap,extras[tap-1]);
                    rememberWarp();
                    return;
                }
                // Voice-local detune/scan (including scanned classic
                // waveforms) must not force generic frame selection per tap.
                // Reuse the uniform exact frame view, but use each actual
                // increment for the original unquantized LOD/zero-rate path.
                if(sharedUnison&&cleanVco&&count>1&&warp==0&&
                    ((shape>=0&&shape<=2&&scan>0)||shape==3||(shape>=10&&shape<30)||(shape>=31&&shape<=51))&&
                    (shape!=1||detail[5]==0.f)&&
                    (!manualUnison||wtSpread[size_t(oscillator)]==0.f)&&
                    std::isfinite(rate)&&std::isfinite(scan)){
                    const auto read=infinity::WarpedFrameRead::prepare(builtinMipBank().data(),builtinTableBank().data(),
                        shape>30?shape-1:shape,juce::jlimit(0.f,1.f,scan));
#if defined(__x86_64__) || defined(_M_X64)
                    if(canVectorWarp16()){
                        infinity::renderVectorWarp16(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,detuneOffset,
                            0,0.f,0.f,false,0.f,0.f,read,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    // Only the existing cached-LOD branch above may consume
                    // reused base LOD. If rate is zero the old reader uses raw.
                    infinity::renderDynamicBuiltinStack(phaseBank.data(),rates.data(),geometry.spread.data(),
                        geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,rate,detuneOffset,
                        read,stackLevel,width,raw,rawSide);
                    rememberWarp();return;
                }
                // Native profile: warp is the dominant oscillator cost. With a
                // uniform warp/scan, a clean built-in frame and the same prior
                // spread, prepare frame views and common PM derivative once.
                // Original mip interpolation, bandwidth, phase and tap order.
                if(sharedUnison&&cleanVco&&count>1&&warp>=1&&warp<=4&&
                    shape>=0&&shape<=51&&shape!=30&&(shape<4||shape>9)&&
                    (shape!=1||detail[5]==0.f)&&
                    (!manualUnison||(wtSpread[size_t(oscillator)]==0.f&&warpSpread[size_t(oscillator)]==0.f))&&
                    v.priorWarpSpread[size_t(oscillator)]==0.f&&
                    std::isfinite(rate)&&std::isfinite(scan)&&std::isfinite(amount)&&std::isfinite(modulator)){
                    const auto index=size_t(oscillator);
                    const auto frame=infinity::WarpedFrameRead::prepare(builtinMipBank().data(),builtinTableBank().data(),
                        shape>30?shape-1:shape,juce::jlimit(0.f,1.f,scan));
#if defined(__x86_64__) || defined(_M_X64)
                    if(canVectorWarp16()&&std::isfinite(v.priorWarpMod[index])&&std::isfinite(v.priorWarpAmount[index])){
                        infinity::renderVectorWarp16(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,detuneOffset,
                            warp,juce::jlimit(0.f,1.f,amount),modulator,v.priorWarpMode[index]==warp,
                            juce::jlimit(0.f,1.f,v.priorWarpAmount[index]),v.priorWarpMod[index],
                            frame,stackLevel,width,raw,rawSide);
                        rememberWarp();return;
                    }
#endif
                    infinity::renderWarpedBuiltinStack(phaseBank.data(),rates.data(),geometry.spread.data(),
                        geometry.weights.data(),geometry.stereoSpread.data(),geometry.total,rate,detuneOffset,
                        warp,juce::jlimit(0.f,1.f,amount),modulator,v.priorWarpMode[index]==warp,
                        juce::jlimit(0.f,1.f,v.priorWarpAmount[index]),v.priorWarpMod[index],frame,stackLevel,width,raw,rawSide);
                    rememberWarp();return;
                }
                for(int i=0;i<geometry.total;++i){
                    auto& position=i==0?phase:extras[size_t(i-1)];
                    const double spread=geometry.spread[size_t(i)];
                    const float knownLod=reuseLod?(allTopMip?0.f:juce::jlimit(0.f,8.f,float(baseLod+unisonRateRamps[size_t(oscillator)].logarithms[size_t(i)]))):-1.f;
                    const float level=stackLevel*geometry.weights[size_t(i)];
                    const double increment=rate*rates[size_t(i)]*(1.0+detuneOffset*spread);
                    position+=increment;
                    if(!sharedUnison||position<0||position>=1)position-=std::floor(position);
                    // Blend can mute outer voices completely. Keep their phases
                    // running, but do not render samples that contribute zero.
                    if(sharedUnison&&level==0)continue;
                    const float frame=juce::jlimit(0.0f,1.0f,scan+(manualUnison?float(spread)*wtSpread[size_t(oscillator)]:0));const float warpAmount=juce::jlimit(0.0f,1.0f,amount+(manualUnison?float(spread)*warpSpread[size_t(oscillator)]:0));
                    // Both stereo taps must use the same anti-alias treatment.
                    // Otherwise single-voice Width subtracts a raw, discontinuous
                    // waveform from the corrected carrier and reintroduces aliases.
                    const auto stereoTap=[&](double tapPhase,float tapAmount,float tapFrame){
                        if(cleanVco&&std::abs(increment)>=.5)return 0.0f;
                        double qualityRate=std::abs(increment);
                        if(cleanVco&&warp!=0){
                            if((warp==1||warp==4)&&v.priorWarpMode[size_t(oscillator)]==warp){const float priorAmount=juce::jlimit(0.f,1.f,v.priorWarpAmount[size_t(oscillator)]+float(spread)*v.priorWarpSpread[size_t(oscillator)]);qualityRate=std::abs(increment+1.5*(double(tapAmount)*modulator-double(priorAmount)*v.priorWarpMod[size_t(oscillator)]));}
                            else if(warp==2)qualityRate*=1.+tapAmount;
                            else if(warp==3)qualityRate*=.5/(.5-.45*tapAmount);
                            qualityRate=std::min(.499,qualityRate);
                        }
                        // A plain saw is the common trance case. Its carrier
                        // phase is already wrapped; bypass frame/mipmap setup
                        // without changing the PolyBLEP or oversampling quality.
                        if(sharedUnison&&warp==0&&shape==0&&tapFrame==0){
                            const double wrapped=tapPhase-std::floor(tapPhase);
                            const float saw=float(2*wrapped-1);
                            return saw-(cleanVco?1.f:character)*analoguePolyBlep(wrapped,increment);
                        }
                        float tap=readWarp(tapPhase,shape,warp,tapAmount,modulator,tapFrame,qualityRate,cleanVco&&warp!=0,knownLod);
                        if(warp==0&&(cleanVco||character>0.0f)&&!(cleanVco&&frame>0)){
                            const float edgeAmount=cleanVco?juce::jlimit(0.0f,1.0f,1-tapFrame*16):character;
                            if(shape==0)tap-=edgeAmount*analoguePolyBlep(tapPhase,increment);
                            if(shape==1)tap+=edgeAmount*(analoguePolyBlep(tapPhase,increment)-analoguePolyBlep(tapPhase-(.48+detail[5]*drift[1]*pulseDriftScale),increment));
                        }
                        return tap;
                    };
                    const float sample=stereoTap(position,warpAmount,frame);
                    raw+=sample*level;
                    if(width>0.0f){
                        if(!voiced&&count==1&&(!manualUnison||settings.groups()==1))rawSide+=width*level*(sample-stereoTap(position+offset,amount,scan))*0.5f;
                        else if(count>1)rawSide+=sample*level*width*geometry.stereoSpread[size_t(i)];
                    }
                }
                rememberWarp();
            };
#if defined(__x86_64__) || defined(_M_X64)
#if defined(__x86_64__) || defined(_M_X64)
            if(packetTableFrame&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&voiceDetune==smoothedDetune&&voiceGain1>0.f&&voiceGain2>0.f&&
               voiceWidth1>0.f&&voiceWidth2>0.f&&scanA==commonScanA&&scanB==commonScanB){
                const std::array<double,2> packetRates{freq*tune1*driftA/sr,
                    freq*tune2*driftB*(1.0+(manualUnison?0:voiceDetune)+0.003*lfo*lfoDepth)/sr};
                const std::array<float,2> packetWidths{voiceWidth1,voiceWidth2};
                const std::array<float,2> packetGains{voiceGain1,voiceGain2};
                std::array<float,2> packetLevels{};
                bool packetPositive=true;
                for(size_t osc=0;osc<2;++osc){
                    const auto& geometry=stackGeometry[osc];
                    const auto width=packetWidths[osc];
                    const float widthBalance=voiced?(width==baseStackWidth[osc]?baseStackWidthGain[osc]:
                        1/std::sqrt(1+width*width*geometry.spreadPower)):1.f;
                    packetLevels[osc]=packetGains[osc]*widthBalance*stackInverseNorm[osc];
                    packetPositive=packetPositive&&packetRates[osc]>0.&&std::isfinite(packetRates[osc])&&
                        packetRates[osc]<512.*unisonRateRamps[osc].topMipRateLimit()&&packetLevels[osc]*stackMinWeight[osc]>0.f;
                }
                if(packetPositive){
                    auto& item=tableNotes[tableCount++];
                    item.slot=voiceSlot;item.freq=freq;item.rate=packetRates;item.stackLevel=packetLevels;item.width=packetWidths;
                    item.amount={juce::jlimit(0.0f,1.0f,warpAmount1+.5f*movingModulation[26])*infinity::warpEnvelopeScale(warpEnvelope1,v.env,filterEnv,layerGainA,warpEnvDepthA),
                                 juce::jlimit(0.0f,1.0f,warpAmount2+.5f*movingModulation[27])*infinity::warpEnvelopeScale(warpEnvelope2,v.env,filterEnv,layerGainB,warpEnvDepthB)};
                    for(size_t osc=0;osc<2;++osc){
                        item.top[osc]=std::abs(packetRates[osc])<unisonRateRamps[osc].topMipRateLimit();
                        if(!packetSaw[osc]&&!item.top[osc]){
                            if(packetRates[osc]!=v.cachedLodRate[osc]){
                                v.cachedLodRate[osc]=packetRates[osc];v.cachedBaseLod[osc]=std::log2(std::max(1.e-30,std::abs(packetRates[osc])*1024));
                            }
                            item.lod[osc]=v.cachedBaseLod[osc];
                        }else item.lod[osc]=-1024.; // exact zero clamp for mixed-mip lanes.
                    }
                    const float packetNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);
                    item.post={raw,rawSide,rawSub,bypass,bypassSide,foundation,voiceGain1,voiceGain2,
                        voiceSubLevel,packetNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG};
                    continue;
                }
            }
#endif
            const float beforeA=raw,beforeSideA=rawSide;
            stack(v.phaseA,freq*tune1*driftA/sr,unisonRates1,unison1,wave,voiceWidth1,infinity::renderdispatch::sourceOf<SynthOnly>(v)==0?voiceGain1:0.0f,blendA,spreadA,0.19,warp1,juce::jlimit(0.0f,1.0f,warpAmount1+.5f*movingModulation[26])*infinity::warpEnvelopeScale(warpEnvelope1,v.env,filterEnv,layerGainA,warpEnvDepthA),sourceB,scanA,0);
            finishOscA(v,raw,rawSide,bypass,bypassSide,beforeA,beforeSideA,
                       voiceSignature,voiceGain1,voiceWidth1,freq);
            const float beforeB=raw,beforeSideB=rawSide;
            stack(v.phaseB,freq*tune2*driftB*(1.0+(manualUnison?0:voiceDetune)+0.003*lfo*lfoDepth)/sr,
                  unisonRates2,unison2,secondWave,voiceWidth2,voiceGain2,blendB,spreadB,0.31,warp2,juce::jlimit(0.0f,1.0f,warpAmount2+.5f*movingModulation[27])*infinity::warpEnvelopeScale(warpEnvelope2,v.env,filterEnv,layerGainB,warpEnvDepthB),sourceA,scanB,1);
            finishOscB(v,raw,rawSide,bypass,bypassSide,beforeB,beforeSideB,
                       voiceSignature,voiceGain2,voiceWidth2,freq);
            }
            const float voiceNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);
            finishNote(voiceSlot,v,{raw,rawSide,rawSub,bypass,bypassSide,foundation,voiceGain1,voiceGain2,
                voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG},movingModulation);
#else
            const float beforeA=raw,beforeSideA=rawSide;
            stack(v.phaseA,freq*tune1*driftA/sr,unisonRates1,unison1,wave,voiceWidth1,infinity::renderdispatch::sourceOf<SynthOnly>(v)==0?voiceGain1:0.0f,blendA,spreadA,0.19,warp1,juce::jlimit(0.0f,1.0f,warpAmount1+.5f*movingModulation[26])*infinity::warpEnvelopeScale(warpEnvelope1,v.env,filterEnv,layerGainA,warpEnvDepthA),sourceB,scanA,0);
            if(voiceSignature>0&&voiceGain1>1.e-8f){
                float mid=raw-beforeA,stereo=rawSide-beforeSideA;
                v.signature.oscillator(0,mid,stereo,voiceSignature,stackGeometry[0].total,voiceWidth1>0,signatureCoefficients,freq*tune1);
                if(bodyProbeA>0.f){
                    const auto& t=v.signature.tone[0];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[0].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth1>0.f)stereo+=h*voiceSignature*bodyProbeA*(t.body[1]-t.low[1]);
                    if(midProbeA>0.f)mid+=h*voiceSignature*midProbeA*(t.body[0]-t.low[0]);
                }
                raw=beforeA+mid;rawSide=beforeSideA+stereo;
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)
                v.unisonFades[0].apply(unisonTopology[0],beforeA,beforeSideA,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)sourcePanGains[0].apply(raw,rawSide);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){bypass+=raw*(1-live[5]);bypassSide+=rawSide*(1-live[5]);raw*=live[5];rawSide*=live[5];}
            const float beforeB=raw,beforeSideB=rawSide;
            stack(v.phaseB,freq*tune2*driftB*(1.0+(manualUnison?0:voiceDetune)+0.003*lfo*lfoDepth)/sr,
                  unisonRates2,unison2,secondWave,voiceWidth2,voiceGain2,blendB,spreadB,0.31,warp2,juce::jlimit(0.0f,1.0f,warpAmount2+.5f*movingModulation[27])*infinity::warpEnvelopeScale(warpEnvelope2,v.env,filterEnv,layerGainB,warpEnvDepthB),sourceA,scanB,1);
            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;
                if(voiceSignature>0&&voiceGain2>1.e-8f)v.signature.oscillator(1,mid,sidePart,voiceSignature,stackGeometry[1].total,voiceWidth2>0,signatureCoefficients,freq*tune2);
                if(bodyProbeB>0.f&&voiceSignature>0&&voiceGain2>1.e-8f){
                    const auto& t=v.signature.tone[1];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[1].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth2>0.f)sidePart+=h*voiceSignature*bodyProbeB*(t.body[1]-t.low[1]);
                    if(midProbeB>0.f)mid+=h*voiceSignature*midProbeB*(t.body[0]-t.low[0]);
                }
                sourcePanGains[1].apply(mid,sidePart);raw=beforeB+mid;rawSide=beforeSideB+sidePart;}
            v.unisonFades[1].apply(unisonTopology[1],beforeB,beforeSideB,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            bypass+=(raw-beforeB)*(1-live[6]);bypassSide+=(rawSide-beforeSideB)*(1-live[6]);raw=beforeB+(raw-beforeB)*live[6];rawSide=beforeSideB+(rawSide-beforeSideB)*live[6];
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f){const auto filtered=studio::oscillatorMelt(raw,rawSide,melt),direct=studio::oscillatorMelt(bypass,bypassSide,melt);raw=filtered[0];rawSide=filtered[1];bypass=direct[0];bypassSide=direct[1];}
            // Reserve mixer headroom before either filter path. Never attenuate
            // a sub-only patch or change the phase-modulation source.
            if(v.subEnvelope>0.f&&(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0||sampleLayer)){
                const float headroom=infinity::mainVoltageHeadroom(v.subEnvelope,juce::jlimit(0.f,1.f,voiceGain1+voiceGain2));
                raw*=headroom;rawSide*=headroom;bypass*=headroom;bypassSide*=headroom;
            }
            float subSide=0;sourcePanGains[2].apply(rawSub,subSide);raw+=rawSub*live[7];rawSide+=subSide*live[7];bypassSide+=subSide*(1-live[7]);rawSub*=1-live[7];
            const float voiceNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);
            if(voiceNoise>0.0f){
                auto& rng=v.noiseState;
                rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
                const float white=(float(rng>>8)*(2.0f/16777215.0f)-1.0f)*noiseBandwidthGain;
                v.noiseMemory+=noiseMemoryCoefficient*(white-v.noiseMemory);
                float noise=noiseAttackType?noiseAttacks.sample(noiseAttackType,v.noisePosition):noiseMode==1?freeNoise:noiseType==1?v.noiseMemory*2.5f:noiseType==2?white-v.noiseMemory:white;
                if(pinkMix>0.f&&noiseAttackType==0){
                    const float excitation=noiseMode==1?freeWhite:white;
                    constexpr float pinkGains[]{3.9f,1.52f,.6f,.24f};
                    float pink=0;
                    for(size_t band=0;band<pinkNoisePoles.size();++band){
                        auto& low=v.pinkNoiseState[band];
                        low+=pinkNoisePoles[band]*(excitation-low);
                        pink+=low*pinkGains[band];
                    }
                    noise+=pinkMix*(pink-noise);
                }
                if(airMix>0.f)v.airNoiseMemory+=airCoefficient*(noise-v.airNoiseMemory);
                float mid=(noise-airMix*v.airNoiseMemory)*voiceNoise*.5f,sidePart=0;sourcePanGains[3].apply(mid,sidePart);raw+=mid*live[8];rawSide+=sidePart*live[8];bypass+=mid*(1-live[8]);bypassSide+=sidePart*(1-live[8]);
            }
            if(noiseAttackType)v.noisePosition=std::min(double(infinity::NoiseTransients::points),v.noisePosition+noisePitchRate*v.noiseVariation);
            if(voiceSignature>0)v.signature.preFilter(raw,rawSide,voiceSignature,signatureCoefficients);
            const float sourceCircuitScale=voiced&&infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&sampleFidelity?.14f:1.f;
            if(character>0.0f){
                if(stereoFilters){const float l=(infinity::floatTanh((raw+rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale,r=(infinity::floatTanh((raw-rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*((l+r)*.5f-raw);rawSide+=character*((l-r)*.5f-rawSide);}
                else{const float warmed=(infinity::floatTanh(raw*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*(warmed-raw);rawSide+=character*(infinity::floatTanh(rawSide*sourceCircuitScale*warmthDrive)*warmthScale/sourceCircuitScale-rawSide);}
            }
            if(preFilterDrive>0&&filterMode!=6){
                if(refined){const float l=inputColour.process((raw+rawSide)*sourceCircuitScale)/sourceCircuitScale,r=inputColour.process((raw-rawSide)*sourceCircuitScale)/sourceCircuitScale;raw=.5f*(l+r);rawSide=.5f*(l-r);}
                else{
                const auto saturate=[&](float x){return std::tanh(x*legacyInputGain)*legacyInputNormalisation+(studioFlow?(x-std::tanh(x))*(1-preFilterDrive):0);};
                const float l=saturate(raw+rawSide),r=saturate(raw-rawSide);raw=.5f*(l+r);rawSide=.5f*(l-r);
                }
            }
            float filtered;
            float filteredSide=0.0f;
            if(filterMode>=7){
                const infinity::CharacterFilter::Settings settings{filterMode,voiceFc,voiceRes,filterVowel,filterMorph,sr};
                auto& pair=(*characterFilters)[size_t(&v-voices.data())];
                pair[0].prepareCoefficients(settings);
                const float left=pair[0].processPrepared(raw+rawSide,settings,pair[0]),
                            right=pair[1].processPrepared(raw-rawSide,settings,pair[0]);
                filtered=.5f*(left+right);filteredSide=.5f*(left-right);
            }else if(filterMode==6){
                // Pole spacing is calibrated so the resonance travels with CUTOFF.
                const double g=v.filterCoefficients.acidG;
                const auto& coefficients=v.acidFilter[0].prepare(g,voiceRes,preFilterDrive);
                const float left=v.acidFilter[0].processPrepared(raw+rawSide,coefficients);
                const float right=v.acidFilter[1].processPrepared(raw-rawSide,coefficients);
                filtered=.5f*(left+right);filteredSide=.5f*(left-right);
            }else if(filterMode==5){
                const double coefficient=voiceG/(1.0+voiceG);
                const float preDrive=upgraded?1+character*(.6f+drive*1.5f):1;
                const auto& coefficients=v.ladder[0].prepare(coefficient,juce::jlimit(0.0f,.95f,circuitResonance+.4f*movingModulation[10]),circuitDrive,refined?.4f:.25f);
                const float left=v.ladder[0].processPrepared((raw+rawSide)*preDrive,coefficients,(v.musicalTail.active&&v.env<.055f)?2.e-6:(voiced?1.e-10:1.e-12));
                const float right=v.ladder[1].processPrepared((raw-rawSide)*preDrive,coefficients,(v.musicalTail.active&&v.env<.055f)?2.e-6:(voiced?1.e-10:1.e-12));
                filtered=0.5f*(left+right);
                filteredSide=0.5f*(left-right);
            }else if(filterMode==0){
                v.cutoff+=voiceOnePole*(raw*(1+voiceRes*0.7f)-v.cutoff);
                filtered=v.cutoff;
            }else{
                v.svf.prepare(voiceG,1.4142f-voiceRes*1.34f);
                if(filterMode==4)v.svfCascade.prepare(voiceG,1.4142f);
                if(stereoFilters){
                    #if defined(__aarch64__) || defined(_M_ARM64)
                    const auto channelResponse=filterMode==4?0:filterMode-1;
                    std::array<float,2> response{v.svf.process(raw,v.filterState)[size_t(channelResponse)],
                        v.svf.process(rawSide,v.filterSideState)[size_t(channelResponse)]};
                    if(filterMode==4)response={v.svfCascade.process(response[0],v.filterCascade)[0],
                        v.svfCascade.process(response[1],v.filterSideCascade)[0]};
#else
                    auto response=infinity::svfStereoPair(v.svf,raw,rawSide,v.filterState,v.filterSideState,filterMode==4?0:filterMode-1);
                    if(filterMode==4)response=infinity::svfStereoPair(v.svfCascade,response[0],response[1],v.filterCascade,v.filterSideCascade,0);
#endif
                    filtered=response[0];filteredSide=response[1];
                }else{
                    const auto response=v.svf.process(raw,v.filterState);
                    filtered=filterMode==4?v.svfCascade.process(response[0],v.filterCascade)[0]:response[size_t(filterMode-1)];
                }
            }
            if(filterMode<5&&(!stereoFilters||filterMode==0)){
                v.stereoSide+=voiceOnePole*(rawSide*(stereoFilters?1+voiceRes*.7f:1)-v.stereoSide);filteredSide=v.stereoSide;
            }
            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);
            v.secondaryFilter.process(filtered,filteredSide,secondary);
            if(character>0.0f){
                float channels[]{filtered+filteredSide,filtered-filteredSide};
                for(size_t channel=0;channel<2;++channel){
                    const float input=channels[channel];
                    channels[channel]=input-v.dcInput[channel]+dcCoefficient*v.dcOutput[channel];
                    v.dcInput[channel]=input;
                    v.dcOutput[channel]=channels[channel];
                }
                filtered=0.5f*(channels[0]+channels[1]);
                filteredSide=0.5f*(channels[0]-channels[1]);
            }
            if(movingModulation[5]!=0.0f){
                const float ratio=(1.0f+9.0f*juce::jlimit(0.0f,1.0f,drive+.45f*movingModulation[5]))/(1.0f+9.0f*drive);
                filtered=std::tanh(filtered*ratio);
                filteredSide=std::tanh(filteredSide*ratio);
            }
            const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);
            float body=filtered+rawSub+bypass;
            if(foundation!=0)body+=foundation;
            const float voltageL=body+filteredSide+bypassSide,voltageR=body-filteredSide-bypassSide;
            if(matchFilter){float inputMid=raw+rawSub+bypass;if(foundation!=0)inputMid+=foundation;
                const double powerWeight=double(level)*level;filterInputPower+=powerWeight*(inputMid*inputMid+(rawSide+bypassSide)*(rawSide+bypassSide));filterOutputPower+=powerWeight*(double(voltageL)*voltageL+double(voltageR)*voltageR)*.5;}
            float voiceL=voltageL*level,voiceR=voltageR*level;
            if(voltageBlend<.999999f){const auto result=infinity::colourPair(v.colour,colour,voiceL,voiceR);voiceL=result[0];voiceR=result[1];}
            if(voltageBlend>.000001f){
                // Fidelity samples carry the inverse VCA calibration so their
                // clean output matches the recording. Present actual audio
                // voltage to the colour circuit, rather than overdriving it by
                // 7x merely because the source is a sample; restore that scale
                // before applying the existing voice level.
                const float circuitScale=infinity::renderdispatch::sourceOf<SynthOnly>(v)!=0&&voltageColour.active?.14f:1.f;
                const auto result=infinity::colourPair(v.voltageColour,voltageColour,voltageL*circuitScale,voltageR*circuitScale);const float colouredL=result[0]*(level/circuitScale),colouredR=result[1]*(level/circuitScale);voiceL+=voltageBlend*(colouredL-voiceL);voiceR+=voltageBlend*(colouredR-voiceR);
            }
#if defined(__x86_64__) || defined(_M_X64)
            if(useAvx2Saw&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){
                float centreWeight=0.f;
                if(voiced){centreWeight=1-std::max({voiceGain1>1.e-8f?std::abs(pan[0]):0.f,voiceGain2>1.e-8f?std::abs(pan[1]):0.f,voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,voiceNoise>1.e-8f?std::abs(pan[3]):0.f});}
                if(batchPost){
                    postFrame.audio[2*voiceSlot]=voiceL;postFrame.audio[2*voiceSlot+1]=voiceR;
                    postFrame.centreWeight[voiceSlot]=centreWeight;
                    postFrame.mask|=uint32_t(1)<<voiceSlot;continue;
                }
                infinity::postsoa::scalarOne(postVoiceBank,int(voiceSlot),voiceL,voiceR,centreWeight,voiced,postControls,signatureCoefficients);
            }else
#endif
            {
            if(voiced&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){v.voicing.prepare(sr);
#if defined(__aarch64__) || defined(_M_ARM64)
            // Restore the previously verified scalar ARM circuit until a
            // native whole-callback gain is established for the NEON probe.
            voiceL=v.voicing.process(voiceL,0,voiceSignature,density);
            voiceR=v.voicing.process(voiceR,1,voiceSignature,density);
#else
            const auto pair=infinity::circuitVoicingPair(v.voicing,voiceL,voiceR,voiceSignature,density);voiceL=pair[0];voiceR=pair[1];
#endif
            const float centreWeight=1-std::max({voiceGain1>1.e-8f?std::abs(pan[0]):0.f,voiceGain2>1.e-8f?std::abs(pan[1]):0.f,voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,voiceNoise>1.e-8f?std::abs(pan[3]):0.f});const float lowSide=float((v.voicing.bass[0]-v.voicing.bass[1])*(.175*centreWeight));voiceL-=lowSide;voiceR+=lowSide;}
            if(voiceSignature>0)v.signature.postVca(voiceL,voiceR,voiceSignature,signatureCoefficients);
            }

            finishVoice(v,voiceL,voiceR);sumVoice(voiceSlot,v.lastL,v.lastR);
#endif
        }
        if(memoFilterCoefficients)candidate16MemoShares+=filterCoefficientMemo.shares;
#if defined(__x86_64__) || defined(_M_X64)
        // Canonical per-note phases are loaded/stored at each packet. A
        // note-on, voice steal or fallback never sees a deferred phase bank.
        if(tableCount!=0){
            const std::array<infinity::BuiltinFrameRead,2> packetFrames{
                infinity::BuiltinFrameRead::prepare(builtinMipBank().data(),wave>30?wave-1:wave,commonScanA),
                infinity::BuiltinFrameRead::prepare(builtinMipBank().data(),secondWave>30?secondWave-1:secondWave,commonScanB)};
            for(size_t group=0;group<tableCount;group+=8){
                const size_t lanes=std::min(size_t(8),tableCount-group);
                for(size_t osc=0;osc<2;++osc){
                    alignas(32) double rates[8]{},lod[8]{};
                    alignas(32) float level[8]{},width[8]{},raw[8]{},side[8]{},prior[8]{},priorSide[8]{};
                    double* phases[8]{};bool allTop=true;
                    for(size_t lane=0;lane<lanes;++lane){
                        auto& item=tableNotes[group+lane];auto& v=voices[item.slot];
                        phases[lane]=osc==0?v.phaseA.data():v.phaseB.data();
                        rates[lane]=item.rate[osc];lod[lane]=item.lod[osc];level[lane]=item.stackLevel[osc];width[lane]=item.width[osc];
                        prior[lane]=raw[lane]=item.post.raw;priorSide[lane]=side[lane]=item.post.rawSide;allTop=allTop&&item.top[osc];
                    }
                    const auto& ratios=osc==0?unisonRates1:unisonRates2;
                    const auto& logs=unisonRateRamps[osc].logarithms;
                    const auto& geometry=stackGeometry[osc];
                    const auto& frame=packetFrames[osc];
                    const auto* flatFirst=packedTableBank+(frame.first-builtinMipBank().data());
                    const auto* flatSecond=packedTableBank+(frame.second-builtinMipBank().data());
                    const infinity::PackedFrameRead packedFrame{flatFirst,flatSecond,frame.frameMix};
                    if(packetSaw[osc]){
                        if(lanes==8){
                            infinity::renderPositiveSawNotePacket8(phases,ratios.data(),geometry.weights.data(),
                                geometry.stereoSpread.data(),rates,level,width,raw,side);
                            candidate15SawPacketFrames+=8;
                        } else for(size_t lane=0;lane<lanes;++lane)
                            infinity::renderPositiveSaw16(phases[lane],ratios.data(),geometry.weights.data(),
                                geometry.stereoSpread.data(),rates[lane],1.f,level[lane],width[lane],raw[lane],side[lane]);
                    } else {
                        if(lanes==8){
                            infinity::renderPackedNotePacket8(phases,ratios.data(),logs.data(),geometry.weights.data(),
                                geometry.stereoSpread.data(),rates,lod,allTop,packedFrame,level,width,raw,side);
                            candidate15TablePacketFrames+=8;
                        } else for(size_t lane=0;lane<lanes;++lane){
                            auto& item=tableNotes[group+lane];
                            infinity::renderPackedTable16Scalar(phases[lane],ratios.data(),logs.data(),geometry.weights.data(),
                                geometry.stereoSpread.data(),rates[lane],lod[lane],item.top[osc],packedFrame,level[lane],width[lane],raw[lane],side[lane]);
                        }
                        candidate14PackedFrames+=lanes;
                    }
                    for(size_t lane=0;lane<lanes;++lane){
                        auto& item=tableNotes[group+lane];auto& v=voices[item.slot];auto& data=item.post;
                        v.priorWarpMod[osc]=0.f;v.priorWarpAmount[osc]=item.amount[osc];v.priorWarpSpread[osc]=manualUnison?warpSpread[osc]:0;v.priorWarpMode[osc]=0;
                        data.raw=raw[lane];data.rawSide=side[lane];
                        if(osc==0)finishOscA(v,data.raw,data.rawSide,data.bypass,data.bypassSide,prior[lane],priorSide[lane],
                                            data.voiceSignature,data.voiceGain1,item.width[0],item.freq);
                        else finishOscB(v,data.raw,data.rawSide,data.bypass,data.bypassSide,prior[lane],priorSide[lane],
                                        data.voiceSignature,data.voiceGain2,item.width[1],item.freq);
                    }
                }
                for(size_t lane=0;lane<lanes;++lane){auto& item=tableNotes[group+lane];
                    finishNote(item.slot,voices[item.slot],item.post,sharedMovingModulation);
                }
            }
        }
#endif
#if defined(__x86_64__) || defined(_M_X64)
        if(useNoteFilterBank&&filterBankFrame->mask){
            auto& frame=*filterBankFrame;
            infinity::filterbank::vector(*filterBank,frame,filterMode,signatureCoefficients);
            for(size_t slot=0;slot<voices.size();++slot)if(frame.mask&(uint32_t(1)<<slot)){
                finishNoteAfterFilter(slot,voices[slot],pendingFilterNotes[slot],
                    frame.audio[2*slot],frame.audio[2*slot+1],sharedMovingModulation);
                ++candidate16FilterNoteFrames;
            }
        }
        if(batchPost){
            // Deferred stage touches independent per-note histories only.
            // Render the exact two-channel circuit and post-signature response.
            if(postFrame.mask!=0)infinity::postsoa::vectorBank(postVoiceBank,postFrame,postControls,signatureCoefficients);
            // Preserve the previous ascending voice-slot floating-point
            // summation, including retirement fades and mixed sample sources.
            for(size_t slot=batchBegin;slot<batchEnd;++slot){
                const auto bit=uint32_t(1)<<slot;
                if(postFrame.mask&bit){
                    auto& v=voices[slot];
                    finishVoice(v,postFrame.audio[2*slot],postFrame.audio[2*slot+1]);
                    out+=(v.lastL+v.lastR)*.5f;side+=(v.lastL-v.lastR)*.5f;
                }else if(outputMask&bit){
                    const float l=postFrame.audio[2*slot],r=postFrame.audio[2*slot+1];
                    out+=(l+r)*.5f;side+=(l-r)*.5f;
                }
            }
        }
#endif
        const float matched=studioFlow?filterLevelMatch.process(matchFilter,filterInputPower,filterOutputPower):1;
        out*=matched;side*=matched;
        const float smoothedCoreDrive=scalar.coreDrive,actualDrive=originalSample?drive:(studioFlow||declick?smoothedCoreDrive:drive),driveGain=1+actualDrive*9;
        if(refined&&(!fixedScalarFrame||s==0))outputColour.configure(actualDrive);
        const auto saturate=[&](float x){if(refined)return outputColour.process(x);if(studioFlow)return std::tanh(x*driveGain)+(x-std::tanh(x))*(1-actualDrive);return source!=0&&sampleFidelity&&drive==0?x:std::tanh(x*driveGain);};
        const float dryLeft=out+side,dryRight=out-side;
        const float minimumGain=refined?1/(1-outputColour.wet+outputColour.wet*outputColour.gain*outputColour.normalisation):1;
        const auto matchedSaturation=saturationLevelMatch.process(dryLeft,dryRight,saturate(dryLeft),saturate(dryRight),minimumGain,refined&&actualDrive>0);
        if(weight>0.f){
            const float mid=(matchedSaturation[0]+matchedSaturation[1])*.5f;
            const float added=lowWeight.processCentre(mid,weight)-mid;
            left[s]=matchedSaturation[0]+added;
            right[s]=matchedSaturation[1]+added;
        }else{
            left[s]=matchedSaturation[0];right[s]=matchedSaturation[1];
        }
    }
    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase[lfo].store(timing[lfo].position(designerPhase[lfo]),std::memory_order_relaxed);
#if defined(__x86_64__) || defined(_M_X64)
    flushFilterBank();
#endif
    flushSparse(false);
    if(upgraded)flushIdlePhases(b.getNumSamples());
    const auto oldTempo=displayedBpm.exchange(delayBpm,std::memory_order_relaxed);
    if(std::abs(oldTempo-delayBpm)>.001&&param("irSync")>0)impulseRequest.fetch_add(1,std::memory_order_relaxed);
    // Publish routing at a block boundary under a short fade. No audio-thread
    // allocation, locks or state-tree reads are needed for a rack edit.
    const auto requestedOrder=presetFxOrderBits.load(std::memory_order_relaxed);
    if(requestedOrder!=appliedPresetFxOrder){
        presetFxTransition.setTargetValue(0);
        if(!presetFxTransition.isSmoothing()&&presetFxTransition.getCurrentValue()==0){appliedPresetFxOrder=requestedOrder;presetFxTransition.setTargetValue(1);}
    }else presetFxTransition.setTargetValue(1);
    juce::dsp::AudioBlock<float> block(b);
    juce::dsp::ProcessContextReplacing<float> context(block);
    configureWetEQ();
    for(int position=0;position<9;++position)switch(int((appliedPresetFxOrder>>(position*4))&15)){
    case 8: {
    beginEffect(8,b);
    const bool distort=param("distEnabled")>.5f;
    distortion.beginBlock();
    if(distort){studio::Distortion::Settings settings;settings.type=int(param("distType"));settings.inputDb=param("distInput");settings.tone=param("distTone");settings.hq=param("distHQ")>.5f;settings.hot=param("distHot")>.5f;settings.drive=param("distDrive");settings.mix=param("distMix");settings.filterPosition=int(param("distFilterPosition"));settings.frequency=param("distFrequency");if(param("distFollowCutoff")>.5f){settings.frequency=juce::jlimit(20.0f,20000.0f,visualCutoff*4);settings.filterPosition=2;settings.filterMorph=0;}settings.q=param("distQ");settings.filterMorph=param("distFollowCutoff")>.5f?0:param("distFilterMorph");static constexpr const char* distortionShapeIds[2][9]{
        {"distShape0_0","distShape0_1","distShape0_2","distShape0_3","distShape0_4","distShape0_5","distShape0_6","distShape0_7","distShape0_8"},
        {"distShape1_0","distShape1_1","distShape1_2","distShape1_3","distShape1_4","distShape1_5","distShape1_6","distShape1_7","distShape1_8"}
    };for(size_t i=0;i<9;++i){settings.a[i]=param(distortionShapeIds[0][i]);settings.b[i]=param(distortionShapeIds[1][i]);}distortion.configure(settings);for(int i=0;i<b.getNumSamples();++i){const auto value=distortion.process(left[i],right[i]);left[i]=value[0];right[i]=value[1];}}
    distortion.endBlock();finishEffect(8,b,distort);
    break; }
    case 3: {
    beginEffect(3,b);
    studio::Rhythm::Settings rhythmSettings;
    rhythmSettings.gate=param("gateEnabled")>.5f;rhythmSettings.pump=param("pumpEnabled")>.5f;
    rhythmSettings.split=int(param("gateSplit"));rhythmSettings.rate=int(param("gateRate"));rhythmSettings.pumpRate=int(param("pumpRate"));rhythmSettings.sidechain=int(param("sidechainSource"));
    rhythmSettings.stepWidth=param("gateStepWidth");rhythmSettings.stepCount=int(param("gateStepCount"));rhythmSettings.delay=param("gateDelay");rhythmSettings.fade=param("gateFade");
    rhythmSettings.depth=juce::jlimit(0.0f,1.0f,param("gateDepth")+fxModulation[24]);rhythmSettings.swing=param("gateSwing");rhythmSettings.pumpDepth=param("pumpDepth");rhythmSettings.attack=param("gateAttack");rhythmSettings.release=param("gateRelease");
    rhythmSettings.pumpAttack=param("pumpAttack");rhythmSettings.pumpRelease=param("pumpRelease");rhythmSettings.threshold=param("sidechainThreshold");rhythmSettings.ratio=param("sidechainRatio");rhythmSettings.low=param("gateLow");rhythmSettings.high=param("gateHigh");
    for(int i=0;i<16;++i)rhythmSettings.steps[size_t(i)]=gateParameters[size_t(i)]->load();
    rhythmSettings.curveMode=param("gateMode")>.5f;rhythmSettings.phase=param("gatePhase");rhythmSettings.pwm=param("gatePWM");rhythmSettings.smooth=param("gateSmooth");rhythmSettings.retrigger=param("gateRetrigger")>.5f;rhythmSettings.noteGate=param("gateNoteGate")>.5f;rhythmSettings.curveRate=int(param("gateCurveRate"));rhythmSettings.curve.count=juce::jlimit(2,33,int(param("gateCurveCount")));
    for(int i=0;i<33;++i){rhythmSettings.curve.x[size_t(i)]=gateCurveParameters[0][size_t(i)]->load();rhythmSettings.curve.y[size_t(i)]=gateCurveParameters[1][size_t(i)]->load();rhythmSettings.curve.bend[size_t(i)]=gateCurveParameters[2][size_t(i)]->load();}
    rhythmSettings.multi=true;rhythmSettings.curves=gateShapesForAudio();rhythmSettings.volumeSource=int(param("gateVolSource"));rhythmSettings.cutSource=int(param("gateCutSource"));rhythmSettings.resSource=int(param("gateResSource"));rhythmSettings.panSource=int(param("gatePanSource"));rhythmSettings.cutDepth=param("gateCutDepth");rhythmSettings.resDepth=param("gateResDepth");rhythmSettings.panDepth=param("gatePanDepth");rhythmSettings.filterOn=param("gateFilterOn")>.5f;rhythmSettings.filterCutoff=param("gateFilterCutoff");rhythmSettings.filterRes=param("gateFilterRes");rhythmSettings.filterType=int(param("gateFilterType"));rhythmSettings.sync=param("gateSync")>.5f;rhythmSettings.hz=param("gateHz");rhythmSettings.velocityPWM=param("gateVelPWM")>.5f;rhythmSettings.pitchRate=param("gatePitchRate")>.5f;rhythmSettings.midiShapes=param("gateMidiShapes")>.5f;
    rhythm.configure(rhythmSettings,delayBpm);
    if(auto* head=getPlayHead())if(auto info=head->getPosition())if(info->getIsPlaying()&&rhythmSettings.sync&&!rhythmSettings.retrigger&&!rhythmSettings.pitchRate)if(auto ppq=info->getPpqPosition())rhythm.setBeat(*ppq);
    auto rhythmEvent=midi.begin();
    if(rhythmSettings.gate||rhythmSettings.pump)for(int i=0;i<b.getNumSamples();++i){while(rhythmEvent!=midi.end()&&(*rhythmEvent).samplePosition<=i){rhythm.midi((*rhythmEvent).getMessage());++rhythmEvent;}const auto result=rhythm.process(left[i],right[i],sidechainHigh.getSample(0,juce::jmin(i,sidechainHigh.getNumSamples()-1)));
        if(rhythmSettings.gate||rhythmSettings.pump){left[i]=result[0];right[i]=result[1];}}
    else {int previous=0;for(const auto event:midi){const int at=juce::jlimit(previous,b.getNumSamples(),event.samplePosition);rhythm.advance(at-previous);rhythm.midi(event.getMessage());previous=at;}rhythm.advance(b.getNumSamples()-previous);}
    gateViewPhase.store(rhythm.displayPhase);
    displayedGateStep.store(rhythm.displayStep,std::memory_order_relaxed);
    finishEffect(3,b,rhythmSettings.gate||rhythmSettings.pump);
    break; }
    case 0: {
    beginEffect(0,b);
    const int compressorMode=int(param("compMode"));
    if(compressorMode==0){
    // Compress the dry synth in three bands before the time-based effects.
    const auto amount=param("compEnabled")>0.5f?param("compAmount"):0.0f;
    bandMix.setTargetValue(amount>0.001f?1.0f:0.0f);
    for(size_t i=0;i<bandCompressors.size();++i){
        bandCompressors[i].setThreshold(param("compThreshold")-30.0f*amount-3.0f*float(i));
        bandCompressors[i].setAttack(param("compAttack"));
        bandCompressors[i].setRelease(param("compRelease"));
        bandCompressors[i].setRatio(1.0f+(param("compRatio")-1.0f)*amount);
    }
    for(int s=0;s<b.getNumSamples();++s){
        const auto mix=bandMix.getNextValue();
        for(int ch=0;ch<2;++ch){
            auto* output=ch==0?left:right;
            const auto dry=output[s];
            float low, upper, mid, high;
            crossoverLow.processSample(ch,dry,low,upper);
            crossoverHigh.processSample(ch,upper,mid,high);
            low=alignLow.processSample(ch,low);
            const auto compressed=bandCompressors[0].processSample(ch,low)
                +bandCompressors[1].processSample(ch,mid)+bandCompressors[2].processSample(ch,high);
            output[s]=dry+mix*(compressed-dry);
        }
    }
    }else{
        studio::Compressor::Settings c;c.mode=compressorMode;c.threshold=param("compThreshold");c.ratio=param("compRatio");c.attack=param("compAttack");c.release=param("compRelease");
        c.low=param("compXLow");c.high=param("compXHigh");c.below=param("compBelow");c.gain=param("compGain");c.output=param("compOutput");c.limit=param("compLimit")>.5f;
        c.bandGain={param("compLowGain"),param("compMidGain"),param("compHighGain")};c.offset={param("compLowOffset"),param("compMidOffset"),param("compHighOffset")};
        studioCompressor.configure(c,b.getNumSamples(),studioFlow);bandMix.setTargetValue(param("compEnabled")>.5f&&param("compMix")>.0001f?1.0f:0.0f);studioCompWet.setTargetValue(param("compMix"));
        for(int i=0;i<b.getNumSamples();++i){const auto wet=studioCompressor.process(left[i],right[i]);const float enabled=bandMix.getNextValue(),mix=studioCompWet.getNextValue();
            left[i]+=enabled*(studioCompressor.dry[0]+mix*(wet[0]-studioCompressor.dry[0])-left[i]);
            right[i]+=enabled*(studioCompressor.dry[1]+mix*(wet[1]-studioCompressor.dry[1])-right[i]);}
        for(size_t i=0;i<3;++i){compLevels[i].store(studioCompressor.input[i],std::memory_order_relaxed);compReduction[i].store(studioCompressor.reduction[i],std::memory_order_relaxed);}
    }
    finishEffect(0,b,param("compEnabled")>.5f);
    break; }
    case 4: {
    beginEffect(4,b);
    chorus.setRate(param("chorusRate"));
    chorus.setDepth(param("chorusDepth"));
    chorus.setCentreDelay(param("chorusDelay"));
    chorus.setFeedback(param("chorusFeedback"));
    chorus.setMix(juce::jlimit(0.0f,1.0f,param("chorus")+0.4f*fxModulation[7]));
    if(param("chorusEnabled")>0.5f){if(param("chorusEngine")>.5f){dimensionChorus.configure(int(param("dimensionMode")),param("dimensionWidth"),param("dimensionTone"),juce::jlimit(0.0f,1.0f,param("chorus")+.4f*fxModulation[7]));for(int i=0;i<b.getNumSamples();++i){const auto value=dimensionChorus.process(left[i],right[i]);left[i]=value[0];right[i]=value[1];}}else chorus.process(context);}
    finishEffect(4,b,param("chorusEnabled")>.5f);
    break; }
    case 5: {
    beginEffect(5,b);
    const float flangeMix=param("flangerEnabled")>0.5f?param("flanger"):0.0f;
    flanger.setRate(param("flangerRate"));
    flanger.setDepth(param("flangerDepth"));
    flanger.setCentreDelay(param("flangerDelay"));
    flanger.setFeedback(param("flangerFeedback"));
    if(param("flangerMode")>.5f){smoothFlanger.configure(param("flangerRate"),param("flangerDepth"),param("flangerDelay"),param("flangerFeedback"),param("flangerStereo"),flangeMix);for(int i=0;i<b.getNumSamples();++i){const auto v=smoothFlanger.process(left[i],right[i]);left[i]=v[0];right[i]=v[1];}}
    else if(flangeMix>0.0f){
        if(!flangerActive)flanger.reset();
        flanger.setMix(flangeMix);
        flanger.process(context);
    }
    flangerActive=flangeMix>0.0f;
    finishEffect(5,b,flangeMix>0);
    break; }
    case 6: {
    beginEffect(6,b);
    const float phaseMix=param("phaserEnabled")>0.5f?param("phaser"):0.0f;
    phaser.setRate(param("phaserRate"));
    phaser.setDepth(param("phaserDepth"));
    phaser.setCentreFrequency(juce::jmin(float(sr*0.45),param("phaserFrequency")));
    phaser.setFeedback(param("phaserFeedback"));
    if(phaseMix>0.0f){
        if(!phaserActive)phaser.reset();
        phaser.setMix(phaseMix);
        phaser.process(context);
    }
    phaserActive=phaseMix>0.0f;


    finishEffect(6,b,phaseMix>0);
    break; }
    case 1: {
    beginEffect(1,b);
    studio::DelayRepeatShaper::Settings repeatSettings;repeatSettings.mode=int(param("echoShapeMode"));repeatSettings.softness=param("echoSoftness");
    static constexpr double lengthBeats[]{0,.0625,.125,.25,.5,1,2,4};
    const bool lengthLinked=param("echoLengthLink")>.5f;const int lengthSyncL=int(param("echoLengthSyncL")),lengthSyncR=lengthLinked?lengthSyncL:int(param("echoLengthSyncR"));
    repeatSettings.left=float(lengthSyncL?60/delayBpm*lengthBeats[lengthSyncL]:param("echoLengthL"));repeatSettings.right=lengthLinked?repeatSettings.left:float(lengthSyncR?60/delayBpm*lengthBeats[lengthSyncR]:param("echoLengthR"));
    repeatShaper.configure(repeatSettings);auto repeatMidi=midi.begin();const auto repeatNote=[&](int at){while(repeatMidi!=midi.end()&&(*repeatMidi).samplePosition<=at){if((*repeatMidi).getMessage().isNoteOn())repeatShaper.noteOn();++repeatMidi;}};
    if(int(param("echoMode"))==0){
    static constexpr double divisions[]{0,.25,.5,.75,1};
    const int division=int(param("delaySync"));
    const bool ping=param("delayMode")>=1;
    const double seconds=division==0?param("delayTime"):60.0/delayBpm*divisions[division];
    delaySamples.setTargetValue(juce::jlimit(1.0f,float(delayL.getMaximumDelayInSamples()-1),float(seconds*sr)));
    delayWet.setTargetValue(param("delayEnabled")>0.5f?juce::jlimit(0.0f,0.8f,param("delay")+0.4f*fxModulation[6]):0.0f);
    const float tone=float(1.0-std::exp(-juce::MathConstants<double>::twoPi*juce::jmin(double(sr*0.45),double(param("delayTone")))/sr));
    const float feedback=param("delayFeedback");
    for(int s=0;s<b.getNumSamples();++s){
        const auto time=delaySamples.getNextValue(), wet=delayWet.getNextValue();
        const auto dl=delayL.popSample(0,time),dr=delayR.popSample(0,time*(ping?1.0f:.75f));
        delayToneL+=tone*(dl-delayToneL);delayToneR+=tone*(dr-delayToneR);
        delayL.pushSample(0,left[s]+(ping?delayToneR:delayToneL)*feedback);
        delayR.pushSample(0,(ping?0.0f:right[s])+ (ping?delayToneL:delayToneR)*feedback);
        repeatNote(s);const auto colour=delayWetEQ.process(dl,dr);const auto shaped=repeatShaper.process(colour[0],colour[1],time,time*(ping?1.f:.75f),ping?4:1,feedback);left[s]+=shaped[0]*wet;right[s]+=shaped[1]*wet;
    }
    }else{
        static constexpr double beats[]{0,.0625,.125,.25,.5,1,2,4};
        const bool linked=param("echoLink")>.5f;const int syncL=int(param("echoSyncL")),syncR=linked?syncL:int(param("echoSyncR"));
        studio::Delay::Settings e;e.mode=int(param("echoMode"));e.hq=param("echoHQ")>.5f;e.feedback=param("delayFeedback");e.frequency=param("echoFrequency");e.bandwidth=param("echoBandwidth");e.output=param("echoOutput");
        e.left=float((syncL?60.0/delayBpm*beats[syncL]:param("echoTimeL"))*param("echoOffsetL"));
        e.right=linked?e.left:float((syncR?60.0/delayBpm*beats[syncR]:param("echoTimeR"))*param("echoOffsetR"));
        studioDelay.configure(e,studioFlow);echoWet.setTargetValue(param("delayEnabled")>.5f?juce::jlimit(0.0f,1.0f,param("echoMix")+.4f*fxModulation[6]):0);
        for(int i=0;i<b.getNumSamples();++i){repeatNote(i);const auto unshaped=studioDelay.process(left[i],right[i]);const auto colour=delayWetEQ.process(unshaped[0],unshaped[1]);const auto times=studioDelay.timeSamples();const auto wet=repeatShaper.process(colour[0],colour[1],times[0],times[1],e.mode,e.feedback);const float mix=echoWet.getNextValue();left[i]=(1-mix)*left[i]+mix*wet[0];right[i]=(1-mix)*right[i]+mix*wet[1];}
    }
    finishEffect(1,b,param("delayEnabled")>.5f);
    break; }
    case 7: {
    beginEffect(7,b);
    for(int ch=0;ch<2;++ch)workflowDry.copyFrom(ch,0,b,ch,0,b.getNumSamples());
    auto params=reverb.getParameters();
    const int space=juce::jlimit(0,2,int(param("reverbSpace")));
    static constexpr float spaceSize[]{-.36f,0.0f,.17f},spaceDamping[]{.11f,0.0f,-.13f};
    params.roomSize=juce::jlimit(0.0f,1.0f,param("reverbSize")+spaceSize[space]);
    params.damping=juce::jlimit(0.0f,1.0f,param("reverbDamping")+spaceDamping[space]);
    params.wetLevel=param("reverbEnabled")>0.5f?juce::jlimit(0.0f,0.8f,param("reverb")+0.4f*fxModulation[3])*.65f:0.0f;
    reverbDryGain.setTargetValue(studioFlow?1-params.wetLevel:(source!=0&&sampleFidelity?1.0f:2.0f)*(1-params.wetLevel*.35f));
    if(studioFlow)params.wetLevel/=3; // JUCE internally multiplies its wet return by three.
    params.dryLevel=0;params.width=param("reverbWidth");
    reverb.setParameters(params);reverb.processStereo(left,right,b.getNumSamples());
    for(int i=0;i<b.getNumSamples();++i){const auto wet=reverbWetEQ.process(left[i],right[i]);const float reverbDry=reverbDryGain.getNextValue();left[i]=workflowDry.getSample(0,i)*reverbDry+wet[0];right[i]=workflowDry.getSample(1,i)*reverbDry+wet[1];}
    finishEffect(7,b,param("reverbEnabled")>.5f);
    break; }
    case 2: {
    beginEffect(2,b);
    // Consume newest worker-prepared IR without acquiring a lock or
    // copying its audio. JUCE's buffer overload takes ownership and queues
    // convolution-engine construction away from process().
    impulseMailbox.consumeLatest([&](PreparedImpulse& pending){
        convolver.loadImpulseResponse(std::move(pending.audio),pending.sampleRate,juce::dsp::Convolution::Stereo::yes,juce::dsp::Convolution::Trim::no,juce::dsp::Convolution::Normalise::no);
    });
    const bool enabled=param("convolverEnabled")>.5f;
    convolutionWet.setTargetValue(enabled?param("convolverMix"):0.0f);
    irLevel.setTargetValue(juce::Decibels::decibelsToGain(param("irOutput")));
    if(!convolutionWet.isSmoothing()&&convolutionWet.getCurrentValue()==0.0f){
        if(convolutionHasHistory){
            convolver.reset();
            convolutionHasHistory=false;
        }
        irLevel.skip(b.getNumSamples());
        finishEffect(2,b,enabled);
        break;
    }
    convolutionHasHistory=true;
    for(int offset=0;offset<b.getNumSamples();){
        const int n=std::min(convolutionDry.getNumSamples(),b.getNumSamples()-offset);
        for(int channel=0;channel<2;++channel)convolutionDry.copyFrom(channel,0,b,channel,offset,n);
        auto chunk=juce::dsp::AudioBlock<float>(b).getSubBlock(size_t(offset),size_t(n));
        juce::dsp::ProcessContextReplacing<float> convContext(chunk);convolver.process(convContext);
        for(int i=0;i<n;++i){const float wet=convolutionWet.getNextValue(),level=irLevel.getNextValue();for(int channel=0;channel<2;++channel){
            const float dry=convolutionDry.getSample(channel,i);b.setSample(channel,offset+i,dry+wet*(b.getSample(channel,offset+i)*level-dry));}}
        offset+=n;
    }
    finishEffect(2,b,enabled);
    break; }
    }
    if(presetFxTransition.isSmoothing()||presetFxTransition.getCurrentValue()!=1)for(int n=0;n<b.getNumSamples();++n){const float fade=presetFxTransition.getNextValue();left[n]*=fade;right[n]*=fade;}
    if(param("eqEnabled")>0.5f){
        for(size_t band=0;band<eqParameters.size();++band){
            const auto& values=eqParameters[band];
            const float gain=readParameter(values[1]);
            const int mode=int(eqTypes[band]->load());
            const int stages=(mode==3||mode==4)?int(eqSlopes[band]->load())+1:1;
            if(mode==0&&std::abs(gain)<0.0001f){
                eqState[0][band]={};
                eqState[1][band]={};
                continue;
            }
            const float frequency=readParameter(values[0]), q=readParameter(values[2]);
            auto& cache=eqCoefficientCache[band];
            if(cache.sampleRate!=sr || cache.frequency!=frequency || cache.q!=q
                || cache.gain!=gain || cache.mode!=mode || cache.stages!=stages){
                // Retired stages must not resume from a previous note or tail.
                for(int stage=stages;stage<cache.stages;++stage){
                    eqState[0][band][size_t(stage)]={};
                    eqState[1][band][size_t(stage)]={};
                }
                cache.sampleRate=sr;
                cache.frequency=frequency;
                cache.q=q;
                cache.gain=gain;
                cache.mode=mode;
                cache.stages=stages;
                for(int stage=0;stage<stages;++stage){
                    const auto co=studio::eqCoefficients(sr,frequency,q,gain,mode,stages,stage);
                    const float scale=1/co[3];
                    cache.coefficients[size_t(stage)]={float(co[0]*scale),float(co[1]*scale),
                        float(co[2]*scale),float(co[4]*scale),float(co[5]*scale)};
                }
            }
            for(int stage=0;stage<stages;++stage){
                const auto [b0,b1,b2,a1,a2]=cache.coefficients[size_t(stage)];
                for(int channel=0;channel<2;++channel){
                    auto* samples=b.getWritePointer(channel);
                    auto& memory=eqState[size_t(channel)][band][size_t(stage)];
                    for(int i=0;i<b.getNumSamples();++i){
                        const float in=samples[i], out=b0*in+memory.z1;
                        memory.z1=b1*in-a1*out+memory.z2;
                        memory.z2=b2*in-a2*out;
                        samples[i]=out;
                    }
                }
            }
        }
    }else eqState={};
    const bool match=!studioFlow&&param("levelMatch")>.5f;
    if(match&&!levelMatchActive){levelMatchEnergy=levelMatchReference=0;levelMatchSamples=0;levelMatchGain=1;}
    levelMatchActive=match;
    const double energyCoefficient=1-std::exp(-1/(sr*.04)),gainCoefficient=1-std::exp(-1/(sr*.035));
    if(!studioFlow)for(int sample=0;sample<b.getNumSamples();++sample){
        const double l=b.getSample(0,sample),r=b.getSample(1,sample);
        levelMatchEnergy+=energyCoefficient*(.5*(l*l+r*r)-levelMatchEnergy);
        double desired=1;
        if(match){const double rms=std::sqrt(juce::jmax(0.0,levelMatchEnergy));
            if(levelMatchSamples<int(sr*.25)){if(rms>.001){levelMatchReference=juce::jmax(levelMatchReference,rms);++levelMatchSamples;}}
            else if(rms>.0001)desired=juce::jlimit(.125,1.0,levelMatchReference/rms);
        }
        levelMatchGain+=gainCoefficient*(desired-levelMatchGain);
        if(levelMatchGain<.999999){b.setSample(0,sample,float(l*levelMatchGain));b.setSample(1,sample,float(r*levelMatchGain));}
    }
    const float outputGain=juce::jlimit(0.0f,1.2f,param("gain")+0.5f*fxModulation[14])*juce::Decibels::decibelsToGain(param("presetTrim")+param("presetReferenceGain"));
    suiteMasterTarget=outputGain;
    if(!suiteForChunk){
    b.applyGainRamp(0,b.getNumSamples(),previousOutputGain,outputGain);
    previousOutputGain=outputGain;
    const float peak=b.getMagnitude(0,b.getNumSamples());
    auto previous=outputPeak.load(std::memory_order_relaxed);
    while(peak>previous&&!outputPeak.compare_exchange_weak(previous,peak,std::memory_order_relaxed)) {}
    }
    if(param("outputSafety")<.5f&&!suiteForChunk)for(int c=0;c<2;++c){
        auto* dst=b.getWritePointer(c);
        for(int s=0;s<b.getNumSamples();++s)dst[s]=std::tanh(dst[s]);
    }
    displayedFilterVowel.store(float(filterVowel),std::memory_order_relaxed);displayedFilterMorph.store(float(filterMorph),std::memory_order_relaxed);
    displayedFilterCutoff.store(visualCutoff,std::memory_order_relaxed);
    displayedFilterResonance.store(visualResonance,std::memory_order_relaxed);
    displayedSamplePosition.store(-1,std::memory_order_relaxed);
    for(const auto& voice:voices)if(voice.active&&infinity::renderdispatch::sourceOf<SynthOnly>(voice)!=0&&infinity::renderdispatch::sourceOf<SynthOnly>(voice)==source&&(!userSample(infinity::renderdispatch::sourceOf<SynthOnly>(voice))||voice.sampleRevision==renderMedia->sample->revision)){const auto& sample=audioSampleForSource(infinity::renderdispatch::sourceOf<SynthOnly>(voice),voice.sampleZone);
        double at=voice.samplePosition;if(infinity::renderdispatch::sourceOf<SynthOnly>(voice)==4)for(const auto& grain:sampleVoiceState[size_t(&voice-voices.data())].granular.grains)if(grain.active){const double length=juce::jmax(1,voice.sampleEnd-voice.sampleStart);double offset=std::fmod(grain.position-voice.sampleStart,length);if(offset<0)offset+=length;at=voice.sampleStart+offset;break;}
        displayedSamplePosition.store(float(at/juce::jmax(1,sample.audio->getNumSamples()-1)),std::memory_order_relaxed);break;}
}
juce::Result SpaceInfinityProcessor::ensureBundledPresets(bool repair){
    auto result=library->clearInstalledFactoryBank();
    if(result.wasOk()){
        const auto module=juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        const auto factory=module.getParentDirectory().getSiblingFile("Resources")
            .getChildFile("Space-Infinity-Factory-Batch.zip");
        if(factory.existsAsFile()){
            juce::MemoryBlock bank;
            if(factory.getSize()>8*1024*1024||!factory.loadFileAsData(bank))
                result=juce::Result::fail("Cannot read the factory batch.");
            else
                result=library->ensureBundled(PresetLibrary::currentFactoryBankId,bank.getData(),bank.getSize(),repair);
        }
    }
    bundledPresetError=result.failed()?result.getErrorMessage():juce::String{};
    return result;
}

void SpaceInfinityProcessor::getStateInformation(juce::MemoryBlock& m){if(comparisonOriginal&&!comparisonSwitching&&comparisonEdited.getSize()){m=comparisonEdited;return;}auto t=state.copyState();juce::StringArray order;for(int stage:presetFxOrder())order.add(juce::String(stage));t.setProperty("presetFxOrder",order.joinIntoString(","),nullptr);t.setProperty("presetFxPresence",presetFxPresence(),nullptr);t.setProperty("presetFxCollapsed",presetFxCollapsed.load(),nullptr);t.setProperty("signalFlowRevision",studioSignalFlow.load()?1:0,nullptr);t.setProperty("soundQualityRevision",refinedSound.load()?1:0,nullptr);t.setProperty("expressionRevision",expressionRevision.load()?1:0,nullptr);t.setProperty("circuitVoicingRevision",circuitVoicing.load()?1:0,nullptr);t.setProperty("gateShapeBank",gateShapeState(),nullptr);t.setProperty("gateEditorSlot",gateEditorShape(),nullptr);std::unique_ptr<juce::XmlElement> xml(t.createXml());
    std::shared_ptr<const SampleArchive> archive;
    std::shared_ptr<const infinity::Wavetable> table;
    {
        const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        archive=sampleArchive;table=wavetableForDisplay();
    }
    if(archive){
        if(!archive->wave.isEmpty())xml->setAttribute("sampleWav",archive->wave.toBase64Encoding());
        saveSampleMap(*xml,*archive);
    }
    // User exports embed the actual recordings; only shipped thin states use a
    // built-in resource reference, so saved projects remain self-contained.
    xml->removeAttribute("factorySampleMap");
    xml->setAttribute("tableFrames",table->count);
    xml->setAttribute("tableData",juce::MemoryBlock(table->frames.data(),sizeof(table->frames)).toBase64Encoding());

    {const juce::ScopedLock lock(impulseSourceLock);if(impulseBytes.getSize())xml->setAttribute("impulseWav",impulseBytes.toBase64Encoding());}juce::MemoryBlock suite;spaceStack->save(suite);if(suite.getSize())xml->setAttribute("spaceStackRack",suite.toBase64Encoding());copyXmlToBinary(*xml,m);}
void SpaceInfinityProcessor::setStateInformation(const void* data,int size){auto xml=getXmlFromBinary(data,size);if(!xml||!xml->hasTagName(state.state.getType()))return;
    juce::MemoryBlock suite;const auto suiteText=xml->getStringAttribute("spaceStackRack");if(suiteText.length()<720*1024*1024&&suiteText.upToFirstOccurrenceOf(".",false,false).getLargeIntValue()<=512*1024*1024)suite.fromBase64Encoding(suiteText);xml->removeAttribute("spaceStackRack");
    if(!xml->getChildByAttribute("id","samplePan")){
        const auto* source=xml->getChildByAttribute("id","source");
        const auto* fidelity=xml->getChildByAttribute("id","sampleFidelity");
        const auto* oldPan=xml->getChildByAttribute("id","osc1Pan");
        const bool wasSample=source&&source->getDoubleAttribute("value")>.5&&fidelity&&fidelity->getDoubleAttribute("value")>.5;
        auto* value=xml->createNewChildElement("PARAM");
        value->setAttribute("id","samplePan");
        value->setAttribute("value",wasSample&&oldPan?oldPan->getDoubleAttribute("value"):0.);
        if(wasSample)
            for(int route=0;route<11;++route)for(int slot=0;slot<16;++slot){
                const auto destination=flexibleTargetId(route,slot);
                if(xml->getStringAttribute(destination)=="osc1Pan")xml->setAttribute(destination,"samplePan");
            }
    }
    for(const auto* id:{"echoShapeMode","echoLengthL","echoLengthR","echoLengthSyncL","echoLengthSyncR","echoLengthLink","echoSoftness","sampleSemitone","grainSemitone","noiseAttackType","noisePitch","lfoBendRange0","lfoBendRange1","lfoBendRange2"})if(!xml->getChildByAttribute("id",id)){auto* a=state.getParameter(id);auto* value=xml->createNewChildElement("PARAM");value->setAttribute("id",id);value->setAttribute("value",a->convertFrom0to1(a->getDefaultValue()));}
    // Prior projects and presets must recall the exact old tone, regardless
    // of the Signature setting in the patch that was playing before restore.
    if(!xml->getChildByAttribute("id","signatureVoicing")){
        auto* value=xml->createNewChildElement("PARAM");value->setAttribute("id","signatureVoicing");value->setAttribute("value",0.);
    }
    // Missing extension controls must not inherit settings from the prior patch.
    const auto restoreDefault=[&](const juce::String& id){if(!xml->getChildByAttribute("id",id)){auto* a=state.getParameter(id);auto* value=xml->createNewChildElement("PARAM");value->setAttribute("id",id);value->setAttribute("value",a->convertFrom0to1(a->getDefaultValue()));}};
    for(const auto* id:{"filterKeyTrack","filter2Mode","filter2Cutoff","filter2Res","freeMacro3","bodyDensity"})restoreDefault(id);
    for(int i=1;i<=2;++i)for(const auto* suffix:{"LayerEnv","LayerAttack","LayerDecay","LayerSustain","LayerRelease","DriftCents","WarpEnvDepth","WarpLayer"})restoreDefault("osc"+juce::String(i)+suffix);
    for(int slot=0;slot<16;++slot)restoreDefault(flexibleDepthId(10,slot));
    expressionRevision.store(xml->getIntAttribute("expressionRevision",0)>0);
    circuitVoicing.store(xml->getIntAttribute("circuitVoicingRevision",0)>0);
    sampleOriginal.store(false);
    for(auto& comparison:fxCompare)comparison.store(false);
    studioSignalFlow.store(xml->getIntAttribute("signalFlowRevision",0)>0);
    Sample next;
    juce::MemoryBlock bytes;
    std::vector<MappedAsset> assets;std::vector<infinity::samplemap::Region> regions;
    if(auto* map=xml->getChildByName("SAMPLE_MAP")){
        // Validate the whole embedded instrument before replacing live audio.
        if(restoreSampleMap(*map,assets,regions).failed())return;
        xml->removeChildElement(map,true);
    }
    else if(xml->hasAttribute("factorySampleMap")&&readFactorySampleMap(xml->getStringAttribute("factorySampleMap"),assets,regions).failed())return;
    const auto encoded=xml->getStringAttribute("sampleWav");
    if(encoded.isNotEmpty()&&encoded.length()<=23*1024*1024){
        if(!bytes.fromBase64Encoding(encoded)||bytes.getSize()>16*1024*1024||decodeSample(bytes,next,xml->getChildByAttribute("id","sampleStereo")&&xml->getChildByAttribute("id","sampleStereo")->getDoubleAttribute("value")>.5).failed())
            bytes.reset();
    }
    xml->removeAttribute("sampleWav");
    for(const auto* id:{"sampleOscEnabled","sampleStereo","sampleFidelity","sampleGain"})if(!xml->getChildByAttribute("id",id)){auto* value=xml->createNewChildElement("PARAM");value->setAttribute("id",id);value->setAttribute("value",0);}

    infinity::Wavetable nextTable;juce::MemoryBlock tableData;
    const auto encodedTable=xml->getStringAttribute("tableData");
    if(encodedTable.length()<300000&&tableData.fromBase64Encoding(encodedTable)&&tableData.getSize()==sizeof(nextTable.frames)){
        std::memcpy(nextTable.frames.data(),tableData.getData(),sizeof(nextTable.frames));
        nextTable.count=juce::jlimit(1,infinity::Wavetable::maxFrames,xml->getIntAttribute("tableFrames",1));
        for(auto& frame:nextTable.frames)for(auto& value:frame)value=std::isfinite(value)?juce::jlimit(-1.0f,1.0f,value):0.0f;
    }
    auto nextQuality=infinity::CustomTableQuality::build(nextTable);
    auto nextDisplay=std::make_shared<const infinity::Wavetable>(nextTable);
    juce::MemoryBlock ir;const auto encodedIr=xml->getStringAttribute("impulseWav");
    if(encodedIr.length()<6000000)ir.fromBase64Encoding(encodedIr);
    Sample decodedIr;if(ir.getSize()&&decodeSample(ir,decodedIr).failed())ir.reset();
    xml->removeAttribute("tableData");xml->removeAttribute("tableFrames");xml->removeAttribute("impulseWav");
    auto archive=makeSampleArchive(std::move(bytes),assets,regions);
    {
        const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        std::swap(importedSample,next);
        sampleArchive.swap(archive);
        importedAssets.swap(assets);importedRegions.swap(regions);
        wavetable=nextTable;
        ++sampleRevision;
        publishRenderTable(nextDisplay,nextQuality,true);++tableRevision;
        nextDisplay=std::atomic_exchange(&displayWavetable,std::move(nextDisplay));
    }
    queueImpulse(ir);
    std::unordered_set<std::string> presentParameters;
    for(auto* child:xml->getChildIterator())presentParameters.insert(child->getStringAttribute("id").toStdString());
    for(auto* parameter:getParameters()){
        if(auto* ranged=dynamic_cast<juce::RangedAudioParameter*>(parameter))
            if(presentParameters.find(ranged->paramID.toStdString())==presentParameters.end())
                ranged->setValueNotifyingHost(ranged->getDefaultValue());
    }
    restorePresetFxLayout(*xml);
    if(!xml->getChildByAttribute("id","samplePitchMod")){
        auto* setting=xml->createNewChildElement("PARAM");
        setting->setAttribute("id","samplePitchMod");
        setting->setAttribute("value",0);
    }
    if(!xml->getChildByAttribute("id","ensembleUnison")){
        auto* setting=xml->createNewChildElement("PARAM");
        setting->setAttribute("id","ensembleUnison");
        setting->setAttribute("value",0);
    }
    if(!xml->getChildByAttribute("id","softUnison")){
        auto* voicing=xml->createNewChildElement("PARAM");
        voicing->setAttribute("id","softUnison");
        voicing->setAttribute("value",0);
    }
    if(!xml->getChildByAttribute("id","labVoiceStereo")){
        auto* voiceStereo=xml->createNewChildElement("PARAM");
        voiceStereo->setAttribute("id","labVoiceStereo");
        voiceStereo->setAttribute("value",0.0);
    }
    const auto* custom=xml->getChildByAttribute("id","tranceArpCustom");const auto* pattern=xml->getChildByAttribute("id","tranceArpPreset");const bool oldCustom=custom&&custom->getDoubleAttribute("value")>.5;const int oldPattern=pattern?juce::jlimit(0,99,pattern->getIntAttribute("value")):0;
    for(int step=0;step<16;++step){const auto id="arpStepGate"+juce::String(step);const double saved=xml->getDoubleAttribute(id,0);const float value=std::isfinite(saved)&&saved>0?juce::jlimit(.01f,32.f,float(saved)):oldCustom?infinity::trancearp::legacyGates[size_t(oldPattern)][size_t(step)]:0;arpNoteGates[size_t(step)].store(value,std::memory_order_relaxed);if(value>0)xml->setAttribute(id,double(value));}
    refinedSound.store(xml->getIntAttribute("soundQualityRevision",0)>0);state.replaceState(juce::ValueTree::fromXml(*xml));spaceStack->restore(suite);syncSuiteLatency();restoreGateShapes();restoreFlexibleRoutes();resetVoicesRequested.store(true);if(!comparisonSwitching)captureComparisonBaseline();}
namespace {
const juce::var& tranceFactoryBank(){
    static const auto bank=juce::JSON::parse(juce::String::fromUTF8(
        FactoryBankData::TranceFactoryBank_json,FactoryBankData::TranceFactoryBank_jsonSize));
    return bank;
}
}
const juce::StringArray& SpaceInfinityProcessor::presetNames(){
    static const auto names=[] {juce::StringArray result{"Init"};for(const auto& patch:*tranceFactoryBank()["presets"].getArray())result.add(patch["name"].toString());return result;}();
    return names;
}
juce::String SpaceInfinityProcessor::presetCategory(int index){
    return index==0?"Init":index>0&&index<presetNames().size()?tranceFactoryBank()["presets"][index-1]["category"].toString():juce::String{};
}
juce::String SpaceInfinityProcessor::presetCreator(int index){return index>0?tranceFactoryBank()["presets"][index-1].getProperty("creator","Orbital Audio").toString():juce::String{};}
juce::String SpaceInfinityProcessor::presetTags(int index){return index>0?tranceFactoryBank()["presets"][index-1].getProperty("tags",presetCategory(index)).toString():juce::String("Init");}
void SpaceInfinityProcessor::loadPreset(int index){
    presetFxOrderBits.store(defaultFxOrderBits);presetFxMask.store(-1);presetFxCollapsed.store(0);
    if(spaceStack)spaceStack->reset();
    if(index<0||index>=presetNames().size())return;
    for(auto& comparison:fxCompare)comparison.store(false);
    sampleOriginal.store(false);
    const juce::ScopeGuard capture{[this]{if(!comparisonSwitching)captureComparisonBaseline();}};
    const float retainedMode=param("engineMode");
    circuitVoicing.store(true);state.state.setProperty("circuitVoicingRevision",1,nullptr);expressionRevision.store(true);state.state.setProperty("expressionRevision",1,nullptr);studioSignalFlow.store(true);state.state.setProperty("signalFlowRevision",1,nullptr);refinedSound.store(true);state.state.setProperty("soundQualityRevision",1,nullptr);
    if(index>0){int size=0;const auto resource=library->keyForFactory(index)+"_sipreset";if(const auto* data=FactoryBankData::getNamedResource(resource.toRawUTF8(),size)){if(size>0){{const juce::ScopedValueSetter<bool> loading(comparisonSwitching,true);setStateInformation(data,size);}state.getParameter("engineMode")->setValueNotifyingHost(retainedMode);state.state.setProperty("presetKey",library->keyForFactory(index),nullptr);state.state.setProperty("creator",presetCreator(index),nullptr);state.state.setProperty("tags",presetTags(index),nullptr);state.state.setProperty("presetDisplayName",presetNames()[index],nullptr);return;}}}
    state.state.setProperty("creator",presetCreator(index),nullptr);state.state.setProperty("tags",presetTags(index),nullptr);state.state.setProperty("presetDisplayName",presetNames()[index],nullptr);
    clearFlexibleRoutes();
    for(const auto* property:{"gatePresetName","factoryReference","factoryDescription","macroLabel0","macroLabel1","macroLabel2","macroLabel3","factorySampleMap"})state.state.removeProperty(property,nullptr);
    for(auto* parameter:getParameters())if(auto* ranged=dynamic_cast<juce::RangedAudioParameter*>(parameter))ranged->setValueNotifyingHost(ranged->getDefaultValue());
    const auto set=[this](const juce::String& id,float value){if(auto* p=state.getParameter(id))p->setValueNotifyingHost(p->convertTo0to1(value));};
    const auto apply=[&](const juce::var& settings){if(const auto* obj=settings.getDynamicObject())for(const auto& property:obj->getProperties())set(property.name.toString(),float(property.value));};
    apply(tranceFactoryBank()["init_settings"]);
    if(index==0){set("signatureVoicing",.65f);set("samplePitchMod",1);set("ensembleUnison",1);set("tranceArpNoteMode",1);set("compMode",1);set("gateMode",1);set("distHot",1);set("noiseMode",1);set("chorusEngine",1);set("outputSafety",1);}
    if(index==0){
        state.state.setProperty("macroLabel0","TONE",nullptr);state.state.setProperty("macroLabel2","BODY",nullptr);
        const auto assign=[&](int source,int slot,const char* target,float amount){assignFlexibleSource(source,slot,flexibleTargetIndex(target));set(flexibleDepthId(source,slot),amount);};
        assign(0,0,"cutoff",.3f);assign(2,0,"filterInputDrive",.18f);assign(2,1,"presetTrim",-.025f);
        for(int source:{1,2})for(int slot=0;slot<3;++slot)set(macroRouteId(source,slot,false),0);
        assign(7,0,"osc1Width",.25f);assign(7,1,"osc2Width",.3f);
        for(const auto* id:effectEnableIds)set(id,0);
        for(const auto* id:{"gateEnabled","pumpEnabled","convolverEnabled","distEnabled","eqEnabled","levelMatch"})set(id,0);
        presetFxMask.store(0);
        set("echoMode",2);
        set("echoMix",0);
    }
    Sample imported;juce::MemoryBlock bytes;
    if(index>0){
        const auto& patch=tranceFactoryBank()["presets"][index-1];studioSignalFlow.store(int(patch.getProperty("signalFlowRevision",0))>0);state.state.setProperty("signalFlowRevision",studioSignalFlow.load()?1:0,nullptr);apply(patch["settings"]);for(int m=0;m<3;++m)state.state.setProperty("macroLabel"+juce::String(m),juce::StringArray{"TONE","PUNCH","CHARACTER"}[m],nullptr);
        if(const auto* labels=patch["macro_labels"].getArray())for(int m=0;m<juce::jmin(3,labels->size());++m)state.state.setProperty("macroLabel"+juce::String(m),(*labels)[m],nullptr);
        state.state.setProperty("factoryReference",patch["reference"],nullptr);state.state.setProperty("factoryDescription",patch["play"],nullptr);
        std::array<int,9> slots{};
        const auto assign=[&](int source,const juce::String& target,float depth){const int t=flexibleTargetIndex(target);if(t>=0&&source>=0&&source<9&&slots[size_t(source)]<16){const int slot=slots[size_t(source)]++;assignFlexibleSource(source,slot,t);set(flexibleDepthId(source,slot),depth);}};
        if(const auto* macros=patch["macros"].getArray())for(const auto& macro:*macros)assign(int(macro["source"]),macro["target"].toString(),float(macro["depth"]));
        const auto& lfo=patch["lfo"];
        if(lfo.isObject()){
            set(lfoParameterId(0,"Enabled"),1);set(lfoParameterId(0,"Sync"),lfo.hasProperty("hz")?0:1);
            set(lfoParameterId(0,lfo.hasProperty("hz")?"Speed":"Bars"),float(lfo[lfo.hasProperty("hz")?"hz":"bars"]));
            if(lfo.hasProperty("smooth_ms"))set(lfoParameterId(0,"Smooth"),float(lfo["smooth_ms"]));
            for(int point=0;point<17;++point)set(lfoPointId(0,point),1-std::abs(float(point)/8-1));
            enableLfoCurve(0);assign(3,lfo["target"].toString(),float(lfo["depth"]));
        }
        if(patch.hasProperty("space_stack_chain"))spaceStack->loadFactory(int(patch["space_stack_chain"]));
        const auto resource=patch["grain_resource"].toString();
        if(resource.isNotEmpty()){int size=0;const auto* data=BinaryData::getNamedResource(resource.toRawUTF8(),size);if(data&&size>0){bytes=juce::MemoryBlock(data,size_t(size));decodeSample(bytes,imported);}}
    }
    std::vector<MappedAsset> oldAssets;std::vector<infinity::samplemap::Region> oldRegions;
    auto archive=makeSampleArchive(std::move(bytes),oldAssets,oldRegions);
    {const juce::ScopedLock snapshotLock(mediaSnapshotLock);
        const juce::SpinLock::ScopedLockType lock(sampleLock);std::swap(importedSample,imported);sampleArchive.swap(archive);importedAssets.swap(oldAssets);importedRegions.swap(oldRegions);++sampleRevision;publishMediaSnapshot(true);}
    for(int step=0;step<16;++step){arpNoteGates[size_t(step)].store(0,std::memory_order_relaxed);state.state.removeProperty("arpStepGate"+juce::String(step),nullptr);}
    set("engineMode",retainedMode);resetGateShapes();state.state.setProperty("presetKey",library->keyForFactory(index),nullptr);resetVoicesRequested.store(true);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new SpaceInfinityProcessor();}


void SpaceInfinityProcessor::syncSuiteLatency(){setLatencySamples(int(std::ceil(activeOversampler().getLatencyInSamples()))+outputSafetyLimiter.latencySamples()+(suiteProcessing()?spaceStack->latency():0));}


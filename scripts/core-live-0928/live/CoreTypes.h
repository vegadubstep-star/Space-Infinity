#pragma once
#include "AnalogueCircuit.h"
#include "AnalogueResponse.h"
#include "SignatureVoicing.h"
#include "StereoCircuitKernels.h"
#include "PhysicalWaveBank.h"
#include "CustomTableQuality.h"
#include "BuiltinFrameRead.h"
#include "PostVoiceSoA.h"
#include "BroadStageBank.h"
#include <cassert>
#include <vector>
#include <cstring>
constexpr int notes=24;
constexpr double pi=3.14159265358979323846;
using D16=std::array<double,16>;
using F16=std::array<float,16>;
struct Bank{struct Phase{alignas(32) D16 p[2]{};};};
struct ActualNote {
    infinity::SignatureVoice sig;
    AnalogueColour colour;
    double svf[2][2]{},cascade[2][2]{};
    float pole[2]{};
    double subPhase=0;
    uint32_t noise=194372;
    float sub=0;
};
struct Tables {
    std::unique_ptr<const infinity::PhysicalWaveBank> physical=infinity::PhysicalWaveBank::build();
    std::shared_ptr<const infinity::CustomTableQuality> custom;
    // Each fixture represents an exact adjacent-pair slice of a source:
    // physical 4,6,7 (actual); type38 follows the original source generator;
    // custom is a declared synthetic harmonic table, not factory sample.
    std::shared_ptr<const infinity::CustomTableQuality> skew;
    Tables() {
        infinity::Wavetable w;w.count=2;
        for(int f=0;f<2;++f){
            float mean=0,peak=0;
            for(int i=0;i<512;++i){
                double x=double(i)/512;float value=0;
                for(int h=1;h<=64;++h){float k=float(h),morph=float(f+5)/16;
                    float a=std::sin(k*float(::pi)*(.22f+.15f*morph))/(k*k);
                    value+=a*std::exp(-k*.05f*morph)*std::sin(float(x*2*::pi*h));
                }
                w.frames[f][i]=value;mean+=value/512.f;
            }
            for(auto& x:w.frames[f]){x-=mean;peak=std::max(peak,std::abs(x));}
            for(auto& x:w.frames[f])x/=peak;
        }
        skew=infinity::CustomTableQuality::build(w);
        for(int f=0;f<2;++f)for(int i=0;i<512;++i)
            w.frames[f][i]=float(.67*std::sin(2*::pi*i/512.)+.19*std::sin(14*::pi*i/512.)+.1*std::cos((28+f*8)*::pi*i/512.)+.05*std::sin((196+f*36)*::pi*i/512.));
        custom=infinity::CustomTableQuality::build(w);
    }
    infinity::BuiltinFrameRead frame(int wave)const {
        auto t=wave==30?custom->frameRead(0):wave==38?skew->frameRead(0):physical->frameRead(wave,5.f/16);
        return {t.first,t.second,0};
    }
};

struct CoreFormat {
    int rate,mode;
    F16 weights[2]{},stereo[2]{};
    D16 ratio[2]{},log[2]{};
    CoreFormat(int host,int filter):rate(host*4),mode(filter){
        for(int o=0;o<2;++o){weights[o][0]=1;ratio[o][0]=1;}
    }
};

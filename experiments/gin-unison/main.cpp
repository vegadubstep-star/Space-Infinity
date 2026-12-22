#include <gin_dsp/gin_dsp.h>
#include "UnisonTableAvx2.h"
#include "UnisonTableNeonProbe.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Buffer=juce::AudioSampleBuffer;
constexpr int maxTaps = 16;
constexpr int callbacks = 400;
constexpr int warmup = 60;
constexpr double pi = std::numbers::pi_v<double>;
constexpr float spread = 0.85f;
constexpr float gain = 0.15f;
double hz(double note){return 440.0*std::exp2((note-69.0)/12.0);}
float phaseAt(int osc,int tap){return float(std::fmod(0.137+0.38196601125*tap+0.61803398875*osc,1.0));}
float midi(int osc){return float(48+((osc/2)%12) + (osc%2)*12);}
float detune(int block,bool moving){
    return moving ? float(0.425+0.325*std::sin(2*pi*block/97.0)) : 0.75f;
}

struct Stats {
    std::vector<double> ms;
    double sumL=0,sumR=0,sqL=0,sqR=0,cross=0,peak=0;
    std::uint64_t samples=0,misses=0;
    void collect(const Buffer& b){
        const float* l=b.getReadPointer(0); const float* r=b.getReadPointer(1);
        for(int i=0;i<b.getNumSamples();++i){
            if(!std::isfinite(l[i])||!std::isfinite(r[i])) throw std::runtime_error("nonfinite output");
            double x=l[i],y=r[i]; sumL+=x;sumR+=y;sqL+=x*x;sqR+=y*y;cross+=x*y;
            peak=std::max({peak,std::abs(x),std::abs(y)});++samples;
        }
    }
    double percentile(double p) const {
        auto t=ms;std::sort(t.begin(),t.end());
        return t[std::min(t.size()-1,std::size_t(std::ceil(p*t.size())-1))];
    }
    void write(std::ostream& o,const char* name,int host,int factor,int block,int notes,int taps,bool moving,int repeat) const{
        const double n=double(samples), energy=(sqL+sqR)*0.5/n;
        if(!(energy>1e-15)||!std::isfinite(energy))throw std::runtime_error("silent output");
        double monoEnergy=(sqL+sqR+2*cross)*0.25/n;
        const double cov=cross-sumL*sumR/n;
        const double variance=(sqL-sumL*sumL/n)*(sqR-sumR*sumR/n);
        double corr=variance>0?cov/std::sqrt(variance):0;
        o<<name<<','<<host<<','<<factor<<','<<block<<','<<notes<<','<<taps<<','<<moving<<','<<repeat<<','
         <<std::accumulate(ms.begin(),ms.end(),0.)/ms.size()<<','<<percentile(0.5)<<','<<percentile(0.95)<<','<<percentile(0.99)<<','
         <<*std::max_element(ms.begin(),ms.end())<<','<<misses<<','<<ms.size()<<','<<std::sqrt(energy)<<','<<peak<<','
         <<std::max(std::abs(sumL),std::abs(sumR))/n<<','<<corr<<','<<std::sqrt(std::max(0.,monoEnergy)/energy)<<'\n';
    }
};

// Same original Gin library as FigBug/Wavetable, with its original WT unison
// routine. No rewritten DSP, no upstream factory assets. Build an original
// saw waveform offline; the upstream library handles its FFT mip preparation.
struct GinTables {
    gin::Wavetable wt;
    explicit GinTables(int sr){
        Buffer source(1,2048);
        for(int i=0;i<source.getNumSamples();++i)source.setSample(0,i,2.f*i/source.getNumSamples()-1.f);
        std::unique_ptr<juce::dsp::FFT> fft;
        auto t=std::make_unique<gin::BandLimitedLookupTable>();
        t->loadFromBuffer(fft,float(sr),source,float(sr),6);
        wt.addTable(t.release());
    }
};
struct GinEngine {
    std::vector<std::unique_ptr<gin::WTVoicedStereoOscillator>> osc;
    Buffer scratch;
    int taps;
    GinEngine(GinTables& table,int sr,int frames,int notes,int count):scratch(2,frames),taps(count){
        for(int i=0;i<notes*2;++i){
            auto o=std::make_unique<gin::WTVoicedStereoOscillator>(maxTaps);
            o->setSampleRate(sr);o->setWavetable(&table.wt);
            float phases[maxTaps];for(int t=0;t<maxTaps;++t)phases[t]=phaseAt(i,t);
            o->noteOn(phases);osc.push_back(std::move(o));
        }
    }
    void render(Buffer& out,float d){
        out.clear();
        gin::WTVoicedStereoOscillatorParams p;
        p.position=0;p.voices=taps;p.detune=d;p.spread=spread;p.gain=gain;
        for(int i=0;i<int(osc.size());++i){
            osc[i]->process(midi(i),p,scratch);
            out.addFrom(0,0,scratch,0,0,scratch.getNumSamples());
            out.addFrom(1,0,scratch,1,0,scratch.getNumSamples());
        }
    }
};

// Fixed, synthetic saw mip bank in Infinity's native 512 x 9 representation.
// Not the shipping preset bank; identical nominal waveform but each engine's
// original interpolation and DC treatment differ.
struct InfinityTables {
    std::array<float,9*512> bank{};
    InfinityTables(){
        for(int mip=0;mip<9;++mip){
            int harmonics=std::max(1,255>>mip);
            for(int i=0;i<512;++i){
                double x=0;
                for(int k=1;k<=harmonics;++k) x-=2.0/pi*std::sin(2*pi*i*k/512.0)/k;
                bank[mip*512+i]=float(x);
            }
        }
    }
};
struct InfinityEngine {
    struct State {
        std::array<double,maxTaps> phases{},rates{},logs{};
        std::array<float,maxTaps> weights{},pan{};
        double pitch=0;
    };
    std::vector<State> osc;
    infinity::BuiltinFrameRead frame;
    int taps,sr;
    float last=-1;
    InfinityEngine(InfinityTables& tables,int sampleRate,int notes,int count):frame{tables.bank.data(),tables.bank.data(),0},taps(count),sr(sampleRate){
        osc.resize(notes*2);
        for(int i=0;i<int(osc.size());++i){
            auto& v=osc[i];v.pitch=hz(midi(i))/sr;
            for(int t=0;t<taps;++t){
                v.phases[t]=phaseAt(i,t);
                v.weights[t]=1/std::sqrt(float(taps));
                v.pan[t]=taps==1?0.f:1.f-2.f*float(t)/float(taps-1);
            }
        }
    }
    void render(Buffer& out,float d){
        out.clear();
        if(d!=last){
            // Geometry and pitch ratios set once per changing block, not per sample.
            for(auto& v:osc)for(int t=0;t<taps;++t){
                v.logs[t]=taps==1?0.:(-0.5+double(t)/(taps-1))*d/12.;
                v.rates[t]=std::exp2(v.logs[t]);
            }
            last=d;
        }
        auto* l=out.getWritePointer(0);auto* r=out.getWritePointer(1);
#if defined(__x86_64__) || defined(_M_X64)
        const bool useAvx=taps>=4 && juce::SystemStats::hasAVX2();
#endif
        for(auto& v:osc){
            double lod=std::log2(std::max(1.e-30,v.pitch*1024));
            bool top=lod+d/24.<=0;
            for(int i=0;i<out.getNumSamples();++i){
                float mid=0,side=0;
#if defined(__x86_64__) || defined(_M_X64)
                if(useAvx)
                    infinity::renderTableAvx2(v.phases[0],v.phases.data()+1,v.rates.data(),v.logs.data(),v.weights.data(),v.pan.data(),taps,v.pitch,lod,top,frame,gain,spread,mid,side);
                else
#endif
                    infinity::tableprobe::scalar(v.phases.data(),v.rates.data(),v.logs.data(),v.weights.data(),v.pan.data(),taps,v.pitch,lod,top,frame,gain,spread,mid,side);
                l[i]+=mid+side;r[i]+=mid-side;
            }
        }
    }
};

template<class Engine> Stats measure(Engine& engine,int host,int block,int factor,bool moving){
    Buffer out(2,block*factor); Stats s;s.ms.reserve(callbacks);
    const double deadline=1000.0*block/host;
    for(int i=-warmup;i<callbacks;++i){
        float d=detune(i,moving);
        const auto a=std::chrono::steady_clock::now();engine.render(out,d);
        const auto b=std::chrono::steady_clock::now();
        if(i>=0){
            double ms=std::chrono::duration<double,std::milli>(b-a).count();
            s.ms.push_back(ms);s.misses+=ms>deadline;s.collect(out);
        }
    }
    return s;
}
}

int main(int argc,char** argv){
    if(argc!=2){std::cerr<<"Usage: InfinityGinProbe results.csv\n";return 2;}
    try{
        juce::ScopedNoDenormals noDenormals;
        std::ofstream csv(argv[1]);
        if(!csv)throw std::runtime_error("cannot open output CSV");
        csv<<std::setprecision(10);
        csv<<"engine,host_rate,internal_factor,host_block,notes,taps,moving_detune,repeat,mean_ms,p50_ms,p95_ms,p99_ms,max_ms,deadline_misses,callbacks,rms,peak,abs_dc,correlation,mono_rms_ratio\n";
        InfinityTables baseline;
        struct Setting{int rate,factor,block;};
        constexpr Setting settings[]={{44100,1,64},{48000,1,64},{48000,1,128},{48000,1,256},{48000,2,128},{48000,4,128},{96000,1,128}};
        for(auto cfg:settings){
            GinTables original(cfg.rate*cfg.factor);
            for(int notes:{1,4,8,24})for(int taps:{1,4,8,16})for(bool moving:{false,true}){
                // Keep native CI bounded; moving detune at the common block and full load.
                if(moving && (cfg.rate!=48000 || cfg.block!=128 || notes!=24))continue;
                for(int repeat=0;repeat<2;++repeat){
                    auto ginRun=[&]{
                        GinEngine e(original,cfg.rate*cfg.factor,cfg.block*cfg.factor,notes,taps);
                        measure(e,cfg.rate,cfg.block,cfg.factor,moving).write(csv,"gin_original",cfg.rate,cfg.factor,cfg.block,notes,taps,moving,repeat);
                    };
                    auto infRun=[&]{
                        InfinityEngine e(baseline,cfg.rate*cfg.factor,notes,taps);
                        measure(e,cfg.rate,cfg.block,cfg.factor,moving).write(csv,"infinity_table_kernel",cfg.rate,cfg.factor,cfg.block,notes,taps,moving,repeat);
                    };
                    if(repeat==0){infRun();ginRun();}else{ginRun();infRun();}
                }
                csv.flush();if(!csv)throw std::runtime_error("CSV write error");
            }
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

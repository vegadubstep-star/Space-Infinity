#include "../Source/PluginProcessor.h"
#include <iostream>
#include <stdexcept>

namespace {
constexpr int size=4096,fundamental=137;
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Measurement{double alias=0,fundamentalAmplitude=0,dc=0;};
Measurement measure(int wave,float scan,bool quality,int bin){
    juce::dsp::FFT fft(12);std::array<float,size*2> data{};
    const double increment=double(bin)/size;
    for(int n=0;n<size;++n){data[size_t(n)]=SpaceInfinityProcessor::oscillatorFrameSample(n*increment,wave,scan,increment,quality);need(std::isfinite(data[size_t(n)]),"non-finite oscillator");}
    fft.performFrequencyOnlyForwardTransform(data.data());double total=0,unwanted=0;
    for(int i=1;i<size/2;++i){const double energy=double(data[size_t(i)])*data[size_t(i)];total+=energy;bool wanted=false;
        for(int h=1;h*bin<size/2;++h)if(std::abs(i-h*bin)<=1){wanted=true;break;}
        if(!wanted)unwanted+=energy;
    }
    return {unwanted/std::max(total,1.e-30),2*data[size_t(bin)]/size,data[0]/size};
}
}
int main(){try{juce::ScopedJuceInitialiser_GUI gui;
    // Constructor must prepare shared tables before a host starts its callback.
    const auto start=juce::Time::getMillisecondCounterHiRes();auto synth=std::make_unique<SpaceInfinityProcessor>();
    const double startup=juce::Time::getMillisecondCounterHiRes()-start;
    int scenarios=0,aliasCases=0;double worstRatio=0,maxLowShift=0;
    for(int wave=0;wave<52;++wave){if(wave==30)continue;
        for(float scan:{0.f,.375f,1.f}){
            // Raw base saw/pulse/sine/triangle retain their existing BLEP path.
            if(wave<4&&scan==0)continue;
            const auto raw=measure(wave,scan,false,fundamental),clean=measure(wave,scan,true,fundamental);
            if(wave<37&&raw.alias>1.e-5){const double ratio=clean.alias/raw.alias;worstRatio=std::max(worstRatio,ratio);need(ratio<.65,"Clean VCO fails to reduce non-harmonic foldback");++aliasCases;}
            const auto lowRaw=measure(wave,scan,false,1),lowClean=measure(wave,scan,true,1);
            if(lowRaw.fundamentalAmplitude>1.e-5){const double shift=20*std::log10(lowClean.fundamentalAmplitude/lowRaw.fundamentalAmplitude);maxLowShift=std::max(maxLowShift,std::abs(shift));need(std::abs(shift)<.01,"Clean VCO weakens bass fundamental");}
            need(std::abs(clean.dc)<1.e-5,"Clean VCO introduces DC");
            for(double rate:{-.5,.5,.8})need(SpaceInfinityProcessor::oscillatorFrameSample(.31,wave,scan,rate,true)==0,"beyond-Nyquist oscillator is not muted");
            ++scenarios;
        }
    }
    need(aliasCases>=20,"insufficient alias comparison coverage");
    std::cout<<"Waveform/scan scenarios "<<scenarios<<"; alias comparisons "<<aliasCases
             <<"; worst cleaned/raw alias-energy ratio "<<worstRatio
             <<"; max low-fundamental shift dB "<<maxLowShift
             <<"; cold processor construction ms "<<startup<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

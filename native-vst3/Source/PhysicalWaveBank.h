#pragma once
#include "CustomTableQuality.h"

namespace infinity {
// Authored continuous waveform definitions. The quality bank is built offline
// from oversampled cycles; legacy/raw tables are retained separately.
class PhysicalWaveBank {
public:
    static constexpr int first=4,families=6,frames=17;
    static double shape(double phase,int family,double morph) noexcept {
        phase-=std::floor(phase);morph=std::clamp(morph,0.,1.);
        const double sine=std::sin(2*pi*phase);
        if(family==0||family==1){const double duty=family==0?.125+.1*morph:.72-.12*morph;return phase<duty?1.:-1.;}
        if(family==2){double value=0;for(int h=1;h<=255;++h)value-=2/(pi*h)*std::exp(-h*(.06+.22*morph))*std::sin(2*pi*h*phase);return value;}
        if(family==3)return 2/pi*std::asin(std::sin(pi*.5*(1.6+2.2*morph)*sine));
        if(family==4)return sine+(.45+.55*morph)*std::sin(4*pi*phase+.15*pi*morph);
        return (1-.75*morph)*std::abs(sine)+.75*morph*std::max(0.,sine);
    }
    static std::unique_ptr<const PhysicalWaveBank> build(){
        auto result=std::make_unique<PhysicalWaveBank>();
        juce::dsp::FFT fft(12);
        for(int family=0;family<families;++family){
            auto& bank=result->raw[size_t(family)];bank.count=frames;
            for(int frame=0;frame<frames;++frame){
                std::array<float,8192> spectrum{};
                for(int n=0;n<4096;++n)spectrum[size_t(n)]=float(shape(double(n)/4096,family,double(frame)/16));
                fft.performRealOnlyForwardTransform(spectrum.data());
                for(int bin=256;bin<=2048;++bin){spectrum[size_t(bin*2)]=0;spectrum[size_t(bin*2+1)]=0;}
                fft.performRealOnlyInverseTransform(spectrum.data());
                auto& table=bank.frames[size_t(frame)];double mean=0;float peak=0;
                for(int n=0;n<512;++n){table[size_t(n)]=spectrum[size_t(n*8)];mean+=table[size_t(n)]/512.;}
                for(auto& x:table){x-=float(mean);peak=std::max(peak,std::abs(x));}
                if(peak>0)for(auto& x:table)x/=peak;
            }
            result->quality[size_t(family)]=CustomTableQuality::build(bank);
        }
        return result;
    }
    CustomTableQuality::FrameRead frameRead(int wave,float scan)const noexcept {
        if(wave<first||wave>=first+families)return {};
        return quality[size_t(wave-first)]->frameRead(scan);
    }
    float sample(double phase,int wave,float scan,double increment,float lodHint=-1) const noexcept {
        if(wave<first||wave>=first+families)return 0;
        return quality[size_t(wave-first)]->sample(phase,scan,increment,lodHint);
    }
private:
    std::array<Wavetable,families> raw{};
    std::array<std::shared_ptr<const CustomTableQuality>,families> quality;
};
}

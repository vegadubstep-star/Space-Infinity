#pragma once
#include "ExtendedEngine.h"
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

namespace infinity {
// Immutable render cache, prepared by the editing/loading thread. The original
// frame bank remains the saved asset; rendering neither allocates nor performs FFTs.
class CustomTableQuality {
public:
    static std::shared_ptr<const CustomTableQuality> build(const Wavetable& source){
        auto result=std::make_shared<CustomTableQuality>();
        result->count=std::clamp(source.count,1,Wavetable::maxFrames);
        result->tables.resize(size_t(result->count*levels*Wavetable::points));
        juce::dsp::FFT fft(9);
        for(int frame=0;frame<result->count;++frame){
            std::array<float,1024> spectrum{};
            const auto& original=source.frames[size_t(frame)];
            std::copy(original.begin(),original.end(),spectrum.begin());
            // Level zero is exact, keeping the low-register/raw frame relationship.
            std::copy(original.begin(),original.end(),result->tables.begin()+frame*levels*Wavetable::points);
            fft.performRealOnlyForwardTransform(spectrum.data());
            for(int level=1;level<levels;++level){
                auto filtered=spectrum;const int harmonics=256>>level;
                for(int bin=harmonics+1;bin<=256;++bin){filtered[size_t(bin*2)]=0;filtered[size_t(bin*2+1)]=0;}
                fft.performRealOnlyInverseTransform(filtered.data());
                std::copy_n(filtered.begin(),Wavetable::points,result->tables.begin()+(frame*levels+level)*Wavetable::points);
            }
        }
        return result;
    }
    float sample(double phase,float scan,double increment,float lodHint=-1) const noexcept {
        if(!std::isfinite(phase)||!std::isfinite(scan)||!std::isfinite(increment)||std::abs(increment)>=.5)return 0;
        if(lodHint<0||phase<0||phase>=1)phase-=std::floor(phase);const double x=phase*Wavetable::points;
        const int i=int(x),j=(i+1)&511;const float fraction=float(x-i);
        const float frame=std::clamp(scan,0.f,1.f)*(count-1);const int a=int(frame),b=std::min(count-1,a+1);
        const double bandwidth=std::abs(increment)*1024;
        const float lod=lodHint>=0?std::clamp(lodHint,0.f,8.f):bandwidth<=1?0.f:std::clamp(float(std::log2(bandwidth)),0.f,8.f);
        const int low=int(lod),high=std::min(8,low+1);
        const auto read=[&](int f,int level){const auto* table=tables.data()+(f*levels+level)*Wavetable::points;return table[i]+fraction*(table[j]-table[i]);};
        const auto at=[&](int f){const float first=read(f,low);return lod==low?first:first+(read(f,high)-first)*(lod-low);};
        const float first=at(a);return frame==a?first:first+(at(b)-first)*(frame-a);
    }
private:
    static constexpr int levels=9;
    int count=1;
    std::vector<float> tables;
};
}

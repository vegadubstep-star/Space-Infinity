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
    struct FrameRead {
        const float* first=nullptr;
        const float* second=nullptr;
        float blend=0;

        float sampleWrapped(double phase,float lod) const noexcept {
            const double x=phase*Wavetable::points;
            const int point=int(x);
            const int i=point&(Wavetable::points-1),j=(i+1)&(Wavetable::points-1);
            const float fraction=float(x-point);
            const int level=int(lod);
            const float levelBlend=lod-float(level);
            const int offset=level*Wavetable::points;
            const auto read=[&](const float* frame){
                const auto* low=frame+offset;
                const float a=low[i]+fraction*(low[j]-low[i]);
                if(levelBlend==0.f)return a;
                const auto* high=low+Wavetable::points;
                const float b=high[i]+fraction*(high[j]-high[i]);
                return a+(b-a)*levelBlend;
            };
            const float a=read(first);
            return blend==0.f?a:a+(read(second)-a)*blend;
        }
    };

    FrameRead frameRead(float scan) const noexcept {
        const float frame=std::clamp(scan,0.f,1.f)*(count-1);
        const int a=int(frame),b=std::min(count-1,a+1);
        return {tables.data()+a*levels*Wavetable::points,tables.data()+b*levels*Wavetable::points,frame-float(a)};
    }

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
        if(lodHint<0||phase<0||phase>=1)phase-=std::floor(phase);
        const double bandwidth=std::abs(increment)*1024;
        const float lod=lodHint>=0?std::clamp(lodHint,0.f,8.f):bandwidth<=1?0.f:std::clamp(float(std::log2(bandwidth)),0.f,8.f);
        return frameRead(scan).sampleWrapped(phase,lod);
    }
private:
    static constexpr int levels=9;
    int count=1;
    std::vector<float> tables;
};
}


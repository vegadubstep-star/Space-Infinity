#pragma once
#include "SampleRead.h"

namespace infinity::sampleread_baseline {
using infinity::sampleread::smoothSeam;
// Fixed polyphase kernels. prepare() is called off the audio thread; reads do
// not allocate or evaluate trigonometric functions. Kernel sums preserve DC.
class FidelityReader {
    static constexpr int taps=16, phases=512, bands=16;
    using Kernel=std::array<float,taps>;
    using Table=std::array<std::array<Kernel,phases+1>,bands+1>;
    static const Table& table() {
        static const Table kernels=[] {
            Table result{};
            constexpr double pi=3.14159265358979323846;
            for(int band=0;band<=bands;++band)for(int phase=0;phase<=phases;++phase){
                const double cutoff=std::max(.00001,double(band)/bands),fraction=double(phase)/phases;
                double sum=0;
                for(int tap=0;tap<taps;++tap){
                    const double distance=tap-(taps/2-1)-fraction;
                    const double x=cutoff*distance;
                    const double sinc=std::abs(x)<1.e-12?1:std::sin(pi*x)/(pi*x);
                    const double window=.42+.5*std::cos(pi*distance/(taps/2))+.08*std::cos(2*pi*distance/(taps/2));
                    const double value=cutoff*sinc*window;
                    result[size_t(band)][size_t(phase)][size_t(tap)]=float(value);sum+=value;
                }
                for(auto& weight:result[size_t(band)][size_t(phase)])weight=float(weight/sum);
            }
            return result;
        }();
        return kernels;
    }
public:
    static void prepare(){(void)table();}
    template<size_t channels> static std::array<float,channels> readChannels(const std::array<const float*,channels>& data,int start,int end,double position,double step,bool periodic) noexcept {
        std::array<float,channels> output{};
        const int length=end-start+1;if(length<2){for(size_t c=0;c<channels;++c)output[c]=data[c][start];return output;}
        if(periodic){if(position<start||position>=start+double(length)){position=start+std::fmod(position-start,double(length));if(position<start)position+=length;}}
        else position=std::clamp(position,double(start),double(end));
        const int index=int(std::floor(position));const double fraction=position-index;
        const bool interior=index>=start+(taps/2-1)&&index+(taps/2)<=end;
        step=std::abs(step);
        if(step<=1&&fraction<1.e-12){for(size_t c=0;c<channels;++c)output[c]=data[c][index];return output;}
        const double phase=fraction*phases;const int p=std::min(phases-1,int(phase));const float mix=float(phase-p);
        const double band=std::clamp(1/std::max(1.,step),0.,1.)*bands;
        const int b=std::min(bands-1,int(band));const float blend=float(band-b);
        const auto& kernels=table();const auto& a=kernels[size_t(b)][size_t(p)];const auto& c=kernels[size_t(b)][size_t(p+1)];
        const auto& d=kernels[size_t(b+1)][size_t(p)];const auto& e=kernels[size_t(b+1)][size_t(p+1)];
        const auto& full=kernels[bands][size_t(p)];const auto& fullNext=kernels[bands][size_t(p+1)];
        for(int tap=0;tap<taps;++tap){
            int sample=index+tap-(taps/2-1);
            if(!interior){if(periodic){sample=start+(sample-start)%length;if(sample<start)sample+=length;}
                else sample=std::clamp(sample,start,end);}
            float weight;
            if(step<=1)weight=mix==0?full[size_t(tap)]:full[size_t(tap)]+mix*(fullNext[size_t(tap)]-full[size_t(tap)]);
            else {const float lower=a[size_t(tap)]+mix*(c[size_t(tap)]-a[size_t(tap)]);const float upper=d[size_t(tap)]+mix*(e[size_t(tap)]-d[size_t(tap)]);weight=lower+blend*(upper-lower);}
            for(size_t channel=0;channel<channels;++channel)output[channel]+=weight*data[channel][sample];
        }
        return output;
    }
    static float read(const float* data,int start,int end,double position,double step=1,bool periodic=false) noexcept {return readChannels<1>({data},start,end,position,step,periodic)[0];}
    static std::array<float,2> stereo(const float* left,const float* right,int start,int end,double position,double step=1,bool periodic=false) noexcept {
        if(left==right){const float value=read(left,start,end,position,step,periodic);return {value,value};}
        return readChannels<2>({left,right},start,end,position,step,periodic);
    }
};

// One cache per voice/granular layer: selected region and source buffers define
// a seam. A stable periodic bass loop keeps its original period and phase.
struct FidelityLoop {
    const float* previousLeft=nullptr;const float* previousRight=nullptr;
    int previousStart=-1,previousEnd=-1;bool smooth=false;
    std::array<float,2> read(const float* left,const float* right,int start,int end,double& position,double fade,bool reverse,double step=1) noexcept {
        if(left!=previousLeft||right!=previousRight||start!=previousStart||end!=previousEnd){
            previousLeft=left;previousRight=right;previousStart=start;previousEnd=end;
            smooth=smoothSeam(left,start,end)&&smoothSeam(right,start,end);
        }
        if(smooth){
            const double length=std::max(1,end-start+1);if(position<start||position>=start+length){position=start+std::fmod(position-start,length);if(position<start)position+=length;}
            return FidelityReader::stereo(left,right,start,end,position,step,true);
        }
        const double length=std::max(1,end-start);fade=std::clamp(fade,0.,length*.45);
        const double low=reverse?start:start+fade,high=reverse?end-fade:end,span=std::max(1.,high-low);
        if(position<start||position>end){double x=std::fmod(position-low,span);if(x<0)x+=span;position=low+x;}
        auto value=FidelityReader::stereo(left,right,start,end,position,step);
        if(fade>0&&((!reverse&&position>end-fade)||(reverse&&position<start+fade))){
            const double t=reverse?(start+fade-position)/fade:(position-end+fade)/fade;
            const double head=reverse?end-fade+position-start:start+position-end+fade;
            const float blend=float(.5-.5*std::cos(3.14159265358979323846*std::clamp(t,0.,1.)));
            const auto incoming=FidelityReader::stereo(left,right,start,end,head,step);
            value[0]+=blend*(incoming[0]-value[0]);value[1]+=blend*(incoming[1]-value[1]);
        }
        return value;
    }
};
}


#pragma once
#include "SampleRead.h"
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#endif

namespace infinity::sampleread {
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
        // SIMD only for the full contiguous interior support. Preserve the
        // original kernel interpolation and ordered float accumulation.
        // Boundary, periodic wrap and every other configuration use the
        // original path unchanged.
#if defined(__SSE2__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
        if(interior){
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
            const int first=index-(taps/2-1);
            alignas(16) float product[channels][taps];
            const bool fullBand=step<=1;
#if defined(__SSE2__) || defined(_M_X64)
            const auto m=_mm_set1_ps(mix),f=_mm_set1_ps(blend);
            auto stereoSum=_mm_setzero_ps();
            for(int k=0;k<taps;k+=4){
                __m128 w;
                if(fullBand){
                    const auto x=_mm_loadu_ps(full.data()+k);
                    w=mix==0?x:_mm_add_ps(x,_mm_mul_ps(m,_mm_sub_ps(_mm_loadu_ps(fullNext.data()+k),x)));
                }else{
                    const auto x=_mm_loadu_ps(a.data()+k),y=_mm_loadu_ps(d.data()+k);
                    const auto lo=_mm_add_ps(x,_mm_mul_ps(m,_mm_sub_ps(_mm_loadu_ps(c.data()+k),x)));
                    const auto hi=_mm_add_ps(y,_mm_mul_ps(m,_mm_sub_ps(_mm_loadu_ps(e.data()+k),y)));
                    w=_mm_add_ps(lo,_mm_mul_ps(f,_mm_sub_ps(hi,lo)));
                }
                if constexpr(channels==2){
                    const auto l=_mm_mul_ps(w,_mm_loadu_ps(data[0]+first+k));
                    const auto r=_mm_mul_ps(w,_mm_loadu_ps(data[1]+first+k));
                    const auto low=_mm_unpacklo_ps(l,r),high=_mm_unpackhi_ps(l,r);
                    stereoSum=_mm_add_ps(stereoSum,low);
                    stereoSum=_mm_add_ps(stereoSum,_mm_movehl_ps(low,low));
                    stereoSum=_mm_add_ps(stereoSum,high);
                    stereoSum=_mm_add_ps(stereoSum,_mm_movehl_ps(high,high));
                }else for(size_t ch=0;ch<channels;++ch)_mm_store_ps(product[ch]+k,_mm_mul_ps(w,_mm_loadu_ps(data[ch]+first+k)));
            }
            if constexpr(channels==2){alignas(16) float sums[4];_mm_store_ps(sums,stereoSum);output[0]=sums[0];output[1]=sums[1];return output;}
#else
            const auto m=vdupq_n_f32(mix),f=vdupq_n_f32(blend);
            auto stereoSum=vdup_n_f32(0.f);
            for(int k=0;k<taps;k+=4){
                float32x4_t w;
                if(fullBand){
                    const auto x=vld1q_f32(full.data()+k);
                    w=mix==0?x:vaddq_f32(x,vmulq_f32(m,vsubq_f32(vld1q_f32(fullNext.data()+k),x)));
                }else{
                    const auto x=vld1q_f32(a.data()+k),y=vld1q_f32(d.data()+k);
                    const auto lo=vaddq_f32(x,vmulq_f32(m,vsubq_f32(vld1q_f32(c.data()+k),x)));
                    const auto hi=vaddq_f32(y,vmulq_f32(m,vsubq_f32(vld1q_f32(e.data()+k),y)));
                    w=vaddq_f32(lo,vmulq_f32(f,vsubq_f32(hi,lo)));
                }
                if constexpr(channels==2){
                    const auto l=vmulq_f32(w,vld1q_f32(data[0]+first+k));
                    const auto r=vmulq_f32(w,vld1q_f32(data[1]+first+k));
                    const auto low=vzip1q_f32(l,r),high=vzip2q_f32(l,r);
                    stereoSum=vadd_f32(stereoSum,vget_low_f32(low));
                    stereoSum=vadd_f32(stereoSum,vget_high_f32(low));
                    stereoSum=vadd_f32(stereoSum,vget_low_f32(high));
                    stereoSum=vadd_f32(stereoSum,vget_high_f32(high));
                }else for(size_t ch=0;ch<channels;++ch)vst1q_f32(product[ch]+k,vmulq_f32(w,vld1q_f32(data[ch]+first+k)));
            }
            if constexpr(channels==2){vst1_f32(output.data(),stereoSum);return output;}
#endif
            for(size_t ch=0;ch<channels;++ch)for(int k=0;k<taps;++k)output[ch]+=product[ch][k];
            return output;
        }
#endif
        for(int tap=0;tap<taps;++tap){
            int sample=index+tap-(taps/2-1);
            if(!interior){if(periodic){
                // At most seven samples left/eight right of the normalized
                // cursor. With at least a full kernel in the region, a single
                // wrap is exactly equivalent to the original integer modulo.
                if(length>=taps){if(sample<start)sample+=length;else if(sample>end)sample-=length;}
                else{sample=start+(sample-start)%length;if(sample<start)sample+=length;}
                }else sample=std::clamp(sample,start,end);}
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



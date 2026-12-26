#pragma once
// Native-rate port and optimisation of FigBug/Gin wavetable oscillator techniques.
// Original source retained in ThirdParty/FigBug; see its BSD-3-Clause licences.
// No JUCE, heap allocations,
// locks, jobs, or oversampling in render(). Not wired into the released plugin.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#if defined(__AVX2__) || (defined(_MSC_VER) && defined(__AVX2__))
#include <immintrin.h>
#define INFINITY_REBUILD_AVX2 1
#else
#define INFINITY_REBUILD_AVX2 0
#endif

namespace infinity::rebuild {
constexpr int kTaps=16, kTableBits=11, kTableSize=1<<kTableBits;
constexpr int kFracBits=32-kTableBits, kLevels=10, kShapes=4;
constexpr uint32_t kFracMask=(uint32_t(1)<<kFracBits)-1;
constexpr float kFracScale=1.f/float(uint32_t(1)<<kFracBits);
constexpr double kPi=3.1415926535897932384626433832795;
enum class Wave : int { Saw, Pulse, Triangle, Sine };
struct TableBank {
    using Table=std::array<float,kTableSize+1>;
    std::array<std::array<Table,kLevels>,kShapes> tables{};
    // Build once off the audio thread. Every level has a strict harmonic cap.
    void prepare() noexcept {
        for(int shape=0;shape<kShapes;++shape) {
            auto& bank=tables[size_t(shape)];
            for(int i=0;i<kTableSize;++i) {
                const double x=2*kPi*i/kTableSize;
                double sum=0;
                int next=kLevels-1;
                for(int n=1;n<=512;++n) {
                    double a=0;
                    switch(Wave(shape)) {
                        case Wave::Saw: a=-2.0/(kPi*n)*(n%2?-1:1); break;
                        case Wave::Pulse: if(n%2) a=4.0/(kPi*n); break;
                        case Wave::Triangle: if(n%2) a=8.0/(kPi*kPi*n*n)*(n%4==1?1:-1); break;
                        case Wave::Sine: if(n==1) a=1; break;
                    }
                    if(a!=0) sum+=a*std::sin(x*n);
                    if(next>=0 && n==(512>>next)) bank[size_t(next--)][size_t(i)]=float(sum);
                }
            }
            for(auto& t:bank) t[kTableSize]=t[0];
        }
    }
    static int level(double maxFrequency,double sr) noexcept {
        if(!(maxFrequency>0) || !(sr>0)) return kLevels-1;
        int l=0;
        while(l<kLevels-1 && (512>>l)*maxFrequency>.45*sr) ++l;
        return l;
    }
    const float* get(Wave w,int level) const noexcept {
        return tables[size_t(w)][size_t(level)].data();
    }
};

struct Plan {
    int count=1;
    std::array<double,kTaps> ratio{1};
    std::array<float,kTaps> left{1.f},right{1.f};
};
// Example independent mapping, not a new preset parameter schema. Production
// adapter can populate Plan from Infinity's existing rate/weight/pan geometry.
inline Plan ensemble(int count,float cents,float width,float blend=.75f) noexcept {
    Plan p; p.count=std::clamp(count,1,kTaps);
    cents=std::clamp(cents,0.f,100.f); width=std::clamp(width,0.f,1.f);
    blend=std::clamp(blend,0.f,1.f);
    float total=0; int centres=(p.count%2?1:2);
    const int first=(p.count-1)/2;
    for(int i=0;i<p.count;++i) {
        double x=0;
        if(p.count==2) x=i==0?-1:1;
        else if(i<first) x=-double(first-i)/first;
        else if(i>=first+centres) x=double(i-first-centres+1)/first;
        const float w=p.count==2?1.f:(x==0?1.f:blend);
        p.ratio[size_t(i)]=std::exp2(double(cents)*x/1200.);
        p.left[size_t(i)]=w*(1.f-float(x)*width);
        p.right[size_t(i)]=w*(1.f+float(x)*width);
        total+=w;
    }
    for(int i=0;i<p.count;++i) {
        p.left[size_t(i)]/=total; p.right[size_t(i)]/=total;
    }
    return p;
}

struct Ramp {
    float value=0,target=0,delta=0;
    int left=0;
    void set(float x,int samples) noexcept {
        if(x==target) return;
        target=x; left=samples;
        if(left<=0) {value=x;delta=0;left=0;}
        else delta=(target-value)/left;
    }
    void advance(int n) noexcept {
        value+=delta*n;
        if(left && (left-=n)==0) {value=target;delta=0;}
    }
};
struct Tap {
    uint32_t phase=0,step=0,targetStep=0;
    int64_t slope=0;
    int pitchLeft=0;
    Ramp left,right;
    void tune(uint32_t target,int frames) noexcept {
        if(target==targetStep) return;
        targetStep=target; pitchLeft=frames;
        if(frames<=0){step=target;slope=0;pitchLeft=0;}
        else slope=(int64_t(target)-int64_t(step))/frames;
    }
    void advancePitch(int n) noexcept {
        phase+=uint32_t(uint64_t(step)*uint64_t(n)+uint64_t(slope*int64_t(n)*(n-1)/2));
        step+=uint32_t(slope*n);
        if(pitchLeft && (pitchLeft-=n)==0){step=targetStep;slope=0;}
    }
};

inline float lookup(const float* table,uint32_t phase) noexcept {
    const uint32_t i=phase>>kFracBits;
    const float frac=float(phase&kFracMask)*kFracScale;
    return (table[i]*(1.f-frac))+(table[i+1]*frac);
}
#if INFINITY_REBUILD_AVX2
inline __m256 lookup8(const float* table,__m256i phase) noexcept {
    const auto i=_mm256_srli_epi32(phase,kFracBits);
    const auto f=_mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_and_si256(phase,_mm256_set1_epi32(kFracMask))),_mm256_set1_ps(kFracScale));
    const auto a=_mm256_i32gather_ps(table,i,4);
    const auto b=_mm256_i32gather_ps(table,_mm256_add_epi32(i,_mm256_set1_epi32(1)),4);
    return _mm256_add_ps(_mm256_mul_ps(a,_mm256_sub_ps(_mm256_set1_ps(1.f),f)),_mm256_mul_ps(b,f));
}
#endif

class Oscillator {
public:
    void reset(uint32_t seed,int count=8,bool retrig=false) noexcept {
        if(seed==0)seed=1;
        int index=0;
        count=std::clamp(count,1,kTaps);
        for(auto& t:taps) {
            seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
            t=Tap{}; t.phase=retrig?uint32_t((uint64_t(index%count)<<32)/uint64_t(count)):seed;
            ++index;
        }
        current=previous=nullptr; fade=0;
        active=kTaps; fresh=true;
    }
    // maxFrequency is a conservative bound for all detune settings at this
    // note pitch, to avoid mip switches merely from automating detune.
    void configure(const TableBank& bank,Wave wave,const Plan& plan,double hz,double maxFrequency,
                   double rate,int rampFrames) noexcept {
        const int n=std::clamp(plan.count,1,kTaps);
        const int ramp=fresh?0:std::max(1,rampFrames);
        double upper=std::max(hz,maxFrequency);
        for(int i=0;i<n;++i) upper=std::max(upper,hz*plan.ratio[size_t(i)]);
        const float* chosen=bank.get(wave,TableBank::level(upper,rate));
        if(!current){current=previous=chosen;}
        else if(chosen!=current){
            // One short transition; choose current as the old source. A second
            // rapid wave change should be handled by an adapter with hysteresis.
            previous=current; current=chosen; fade=kFade;
        }
        for(int i=0;i<kTaps;++i){
            auto& t=taps[size_t(i)];
            const double f=i<n?hz*plan.ratio[size_t(i)]:hz;
            const bool valid=i<n&&std::isfinite(f)&&f>0&&f<.45*rate&&rate>0;
            const uint32_t increment=valid?uint32_t(std::llround(f/rate*4294967296.0)):t.step;
            t.tune(increment,ramp);
            t.left.set(valid?plan.left[size_t(i)]:0.f,ramp);
            t.right.set(valid?plan.right[size_t(i)]:0.f,ramp);
        }
        active=fresh?n:std::max(active,n);
        targetActive=n;fresh=false;
    }
    // Add a complete note stack to caller-owned scratch. Each lane gets its
    // own phase and pitch ramp. SIMD is across time rather than across taps:
    // no per-sample horizontal reductions, no expensive transcendental ops.
    void render(float* l,float* r,int frames) noexcept {
        if(!current||frames<=0) return;
        for(int i=0;i<active;++i){
            auto& t=taps[size_t(i)];
            if(t.left.value==0&&t.right.value==0&&t.left.target==0&&t.right.target==0){
                // Keep its clock running for topology restoration.
                int off=0;
                while(off<frames){int n=t.pitchLeft?std::min(t.pitchLeft,frames-off):frames-off;t.advancePitch(n);off+=n;}
                continue;
            }
            int off=0;
            while(off<frames){
                int n=frames-off;
                if(t.pitchLeft) n=std::min(n,t.pitchLeft);
                if(t.left.left) n=std::min(n,t.left.left);
                if(t.right.left) n=std::min(n,t.right.left);
                if(fade>off) n=std::min(n,fade-off);
                const bool mixing=fade>off;
                int k=0;
#if INFINITY_REBUILD_AVX2
                const __m256i lane=_mm256_setr_epi32(0,1,2,3,4,5,6,7);
                const __m256i triangular=_mm256_setr_epi32(0,0,1,3,6,10,15,21);
                const __m256 pos=_mm256_cvtepi32_ps(lane);
                for(;k+8<=n;k+=8){
                    const auto phases=_mm256_add_epi32(_mm256_set1_epi32(int32_t(t.phase)),
                        _mm256_add_epi32(_mm256_mullo_epi32(lane,_mm256_set1_epi32(int32_t(t.step))),
                        _mm256_mullo_epi32(triangular,_mm256_set1_epi32(int32_t(t.slope)))));
                    auto v=lookup8(current,phases);
                    if(mixing){
                        auto old=lookup8(previous,phases);
                        auto a=_mm256_mul_ps(_mm256_add_ps(_mm256_set1_ps(float(kFade-fade+off+k)),pos),_mm256_set1_ps(1.f/kFade));
                        v=_mm256_add_ps(old,_mm256_mul_ps(_mm256_sub_ps(v,old),a));
                    }
                    auto gL=_mm256_add_ps(_mm256_set1_ps(t.left.value),_mm256_mul_ps(pos,_mm256_set1_ps(t.left.delta)));
                    auto gR=_mm256_add_ps(_mm256_set1_ps(t.right.value),_mm256_mul_ps(pos,_mm256_set1_ps(t.right.delta)));
                    _mm256_storeu_ps(l+off+k,_mm256_add_ps(_mm256_loadu_ps(l+off+k),_mm256_mul_ps(v,gL)));
                    _mm256_storeu_ps(r+off+k,_mm256_add_ps(_mm256_loadu_ps(r+off+k),_mm256_mul_ps(v,gR)));
                    t.advancePitch(8); t.left.advance(8);t.right.advance(8);
                }
#endif
                for(;k<n;++k){
                    float v=lookup(current,t.phase);
                    if(mixing){const float old=lookup(previous,t.phase);v=old+(v-old)*float(kFade-fade+off+k)/kFade;}
                    l[off+k]+=v*t.left.value; r[off+k]+=v*t.right.value;
                    t.advancePitch(1);t.left.advance(1);t.right.advance(1);
                }
                off+=n;
            }
        }
        if(fade) fade=std::max(0,fade-frames);
        if(active>targetActive){
            bool finished=true;
            for(int i=targetActive;i<active;++i)finished&=taps[size_t(i)].left.left==0&&taps[size_t(i)].right.left==0;
            if(finished)active=targetActive;
        }
    }
    int voices() const noexcept {return targetActive;}
    uint32_t phaseForTesting(int i) const noexcept {return taps[size_t(i)].phase;}
    uint32_t stepForTesting(int i) const noexcept {return taps[size_t(i)].step;}
private:
    static constexpr int kFade=64;
    std::array<Tap,kTaps> taps{};
    const float *current=nullptr,*previous=nullptr;
    int fade=0,active=0,targetActive=0;
    bool fresh=true;
};
} // namespace infinity::rebuild
#undef INFINITY_REBUILD_AVX2

#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
namespace filtermatch0928 {
struct Window {
    uint64_t frames=0, enabledFrames=0, visits=0, hash=14695981039346656037ull, invalid=0, shared=0;
    double input=0, output=0, pre=0, post=0, gainSum=0;
    float loGain=1,hiGain=0,loTarget=std::numeric_limits<float>::infinity(),hiTarget=0,loSmooth=std::numeric_limits<float>::infinity(),hiSmooth=0;
    void mix(uint64_t x) noexcept {hash^=x;hash*=1099511628211ull;}
    void mixFloat(float x) noexcept {uint32_t u;std::memcpy(&u,&x,4);mix(u);if(!std::isfinite(x))++invalid;}
};
struct Trace {
    uint64_t age=0, width; std::vector<Window> windows; uint64_t overflow=0;
    explicit Trace(uint64_t total,uint64_t samplesPerWindow):width(std::max(uint64_t(1),samplesPerWindow)),windows((total+width-1)/width){}
    Window* current() noexcept {auto i=age/width;if(i>=windows.size()){++overflow;return nullptr;}return &windows[size_t(i)];}
    void voice(int slot,uint64_t gen,int note,bool shared,float target,float smooth,float raw,float rawSide,float filtered,float filteredSide,float bypass,float bypassSide) noexcept {
        auto* w=current();if(!w)return;++w->visits;w->shared+=shared;w->mix(age);w->mix(uint64_t(slot));w->mix(gen);w->mix(uint64_t(note));w->mix(shared);
        for(float x:{target,smooth,raw,rawSide,filtered,filteredSide,bypass,bypassSide})w->mixFloat(x);
        w->loTarget=std::min(w->loTarget,target);w->hiTarget=std::max(w->hiTarget,target);w->loSmooth=std::min(w->loSmooth,smooth);w->hiSmooth=std::max(w->hiSmooth,smooth);
    }
    void frame(bool on,double before,double after,float gain,float mid,float side) noexcept {
        auto* w=current();++age;if(!w)return;++w->frames;w->enabledFrames+=on;w->input+=before;w->output+=after;w->gainSum+=gain;
        const double power=double(mid)*mid+double(side)*side;w->pre+=power;w->post+=power*gain*gain;
        w->loGain=std::min(w->loGain,gain);w->hiGain=std::max(w->hiGain,gain);
        if(!std::isfinite(before)||!std::isfinite(after)||!std::isfinite(power)||!std::isfinite(gain)||gain<.2499f||gain>1.0001f||(!on&&gain!=1))++w->invalid;
    }
};
inline thread_local Trace* trace=nullptr;
struct Scope { Trace* prior; explicit Scope(Trace& t):prior(trace){trace=&t;} ~Scope(){trace=prior;} };
}

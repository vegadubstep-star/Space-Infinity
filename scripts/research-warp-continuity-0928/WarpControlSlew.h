#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace warpstudy {
// QA-only global warp amount slew. No waveform/phase/tap changes or audio
// latency. The per-note, per-sample modulation is added AFTER this ramp.
struct ControlSlew {
    int duration=1,remaining=0,priorMode=-1;
    float origin=0,target=0,current=0;
    uint64_t starts=0,advances=0,completed=0;
    bool count=false;
    void prepare(double rate,bool track=false) noexcept {
        *this={};
        duration=std::max(1,int(std::round(rate*.002)));
        count=track;
    }
    void set(int mode,float value) noexcept {
        // First value, unsupported mode, or mode switch is not a parameter
        // automation transition. Preserve original immediate behaviour there.
        if(priorMode!=mode||(mode!=2&&mode!=3)){
            priorMode=mode;origin=target=current=value;remaining=0;return;
        }
        if(value==target)return; // repeated host chunks must not restart
        origin=current;target=value;remaining=duration;
        if(count)++starts;
    }
    float next() noexcept {
        if(remaining==0)return current;
        --remaining;
        if(count)++advances;
        if(remaining==0){
            current=target;
            if(count)++completed;
        }else{
            const float t=float(duration-remaining)/float(duration);
            const float blend=t*t*(3.f-2.f*t);
            current=std::clamp(origin+(target-origin)*blend,
                               std::min(origin,target),std::max(origin,target));
        }
        return current;
    }
};
}

#include "GinCutoffCohort0928.h"
namespace infinity::gin0928::control {
void scalar(Lane& l,const Config& c,ExactExp2Cache* shared,Counts* count) noexcept {
    float target=l.target;
    if(!l.sharedTarget){
        float ratio=1;
        if(l.octave!=0.f){
            auto& cache=*l.cache;
            if(l.octave!=cache.exponent){
                if(c.bounded){
                    if(shared){
                        if(l.octave!=shared->exponent){shared->exponent=l.octave;shared->ratio=math::exp2(l.octave);if(count)++count->approx;}
                        cache.ratio=shared->ratio;
                    }else{cache.ratio=math::exp2(l.octave);if(count)++count->approx;}
                    cache.exponent=l.octave;
                }else{if(count)++count->exact;ratio=shared?cache.getShared(l.octave,*shared):cache.get(l.octave);}
            }
            ratio=cache.ratio;
        }
        target=std::clamp(l.base*ratio,20.f,float(c.sr*.4));
    }
    auto& smooth=*l.smooth;
    if(smooth<=0)smooth=target;else smooth+=c.smoothing*(target-smooth);
    const auto& fc=*l.coeff;
    const bool same=c.sr==fc.previousRate&&c.mode==fc.previousMode&&fc.previousStereo&&fc.previousContinuous;
    if(count){if(smooth==fc.previousFrequency&&same)++count->held;else if(!same||std::abs((double(smooth)-fc.anchorFrequency)*fc.anglePerHz)>.002)++count->anchors;else ++count->continuous;}
    l.coeff->update(smooth,c.sr,c.mode,true,true);
}
}

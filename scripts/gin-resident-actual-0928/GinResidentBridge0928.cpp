#include "GinResidentBridge0928.h"
#include "GinResidentControl0928.h"
#include <new>
#include <type_traits>
namespace infinity::gin0928::resident_bridge {
using resident::Core8;
static_assert(sizeof(Core8)<=sizeof(Workspace) && alignof(Core8)<=alignof(Workspace));
static_assert(std::is_trivially_destructible_v<Core8>);
static Core8& get(Workspace& w) { return *std::launder(reinterpret_cast<Core8*>(w.storage)); }
void begin(Workspace& w,const Lane* v) noexcept {
    auto& b=*::new(static_cast<void*>(w.storage)) Core8;
    for(int i=0;i<8;++i){
        const auto& x=v[i];
        b.filter.put(i,x.filter);b.amp.put(i,x.amp);b.tail.put(i,x.tail);b.coeff.put(i,x.coeff);b.exactCutoff[i]=x.cutoffCache;
        b.env[i]=x.env;b.smooth[i]=x.smooth;b.cal[i]=x.cal;b.velocity[i]=x.velocity;b.tuneA[i]=x.tuneA;b.tuneB[i]=x.tuneB;
        b.life[i]=x.life;b.noteSeconds[i]=x.noteSeconds;b.pitch[i]=x.pitch;b.note[i]=x.note;b.glide[i]=x.glide;b.glideStart[i]=x.glideStart;
        b.cachedExponent[i]=x.exponent;b.cachedPitch[i]=x.pitchRatio;b.drift[i]=x.drift;b.rateA[i]=x.rateA;b.rateB[i]=x.rateB;
    }
}
void step(Workspace& w,const Frame& f,Output* out) noexcept {
    auto& b=get(w);
    for(int i=0;i<8;++i){
        b.filter.setTimes(i,f.filterTimes[i]);b.amp.setTimes(i,f.ampTimes[i]);
    }
    b.filter.step(255u,f.released,f.sr,f.filterS,f.filterCurves);
    b.cutoff(f.c,f.sr,0.f,f.motion);
    b.coeff.step(b.smooth,f.sr,f.mode,f.stereo,true);
    b.amp.step(255u^f.released,0u,f.sr,0.f,f.ampCurves,f.sustain);
    for(int i=0;i<8;++i)if(!(f.released&(1u<<i)))b.env[i]=b.amp.level[i];
    if(f.released)b.tail.step(f.released,f.sr,f.tailSeconds,f.ampCurves[2],b.env);
    b.pitchAndDrift(f.sr,f.glideSeconds,f.glideStep,f.driftSlew,f.driftInterval,f.drift,f.board,f.signature,
                    f.concertPitch,f.bendRatio,0.f,f.static25,f.pitchOffset,f.tune1,f.tune2,f.motion25);
    for(int i=0;i<8;++i)out[i]={b.env[i],b.smooth[i],b.coeff.onePole[i],b.filter.level[i],b.coeff.g[i],b.noteSeconds[i],
        b.frequency[i],b.rateA[i],b.rateB[i],b.ratioA[i],b.ratioB[i],b.amp.stage[i],b.tail.active[i]!=0};
}
void finish(Workspace& w,Lane* v) noexcept {
    auto& b=get(w);
    for(int i=0;i<8;++i){
        auto& x=v[i];
        x.filter=b.filter.get(i);x.amp=b.amp.get(i);x.tail=b.tail.get(i);x.coeff=b.coeff.get(i);x.cutoffCache=b.exactCutoff[i];
        x.env=b.env[i];x.smooth=b.smooth[i];x.life=b.life[i];x.noteSeconds=b.noteSeconds[i];x.pitch=b.pitch[i];x.glide=b.glide[i];
        x.exponent=b.cachedExponent[i];x.pitchRatio=b.cachedPitch[i];x.drift=b.drift[i];x.rateA=b.rateA[i];x.rateB=b.rateB[i];
    }
    b.~Core8();
}
}

#include "WarpControlSlew.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <cstring>
int main(){
    std::mt19937 rng(1834);
    std::uniform_real_distribution<float> d(0.f,1.f);
    unsigned long long samples=0;
    for(double rate:{44100.,48000.,96000.,192000.,384000.}){
        warpstudy::ControlSlew s;
        s.prepare(rate,true);
        for(int mode:{2,3}){
            s.set(mode,.4f);assert(s.next()==.4f);
            for(int i=0;i<1000;++i){
                const float start=s.current,v=d(rng);s.set(mode,v);int duration=s.duration;
                auto remaining=s.remaining;float before=start;
                for(int n=0;n<duration;++n){
                    // Same-value host updates do not restart the ramp.
                    if(n%7==0){s.set(mode,v);assert(s.remaining==remaining);}
                    float y=s.next();--remaining;++samples;
                    assert(y>=std::min(start,v)&&y<=std::max(start,v));
                    assert((v>=start&&y>=before)||(v<start&&y<=before));before=y;
                }
                assert(s.current==v&&s.remaining==0);
                // Retarget before the old ramp settles, then hold.
                const float a=d(rng);s.set(mode,a);
                for(int n=0;n<duration/3;++n){s.next();++samples;}
                const float retargetStart=s.current,b=d(rng);s.set(mode,b);
                assert(s.origin==retargetStart||s.target==a);
                for(int n=0;n<duration;++n){float y=s.next();++samples;
                    assert(y>=std::min(retargetStart,b)&&y<=std::max(retargetStart,b));}
                assert(s.current==b&&s.remaining==0);
            }
        }
        s.set(1,.9f);assert(s.next()==.9f);s.set(1,.1f);assert(s.next()==.1f);
        s.set(3,.73f);assert(s.next()==.73f); // mode changes have no prior ramp
    }
    std::printf("ControlSlew exact endpoints and monotone bounded retarget: %llu samples\n",samples);
}

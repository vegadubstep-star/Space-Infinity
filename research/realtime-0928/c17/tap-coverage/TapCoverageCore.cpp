#include "RealtimeTapCoverage.h"
#include "StackGeometryCache.h"
#include <cstdlib>
#include <iostream>
#include <sstream>
using namespace infinity;
using namespace infinity::rtcoverage;
void check(bool v){if(!v)std::abort();}
int main(){
    uint64_t configurations=0,frames=0,expectedFull1=0,expectedFull4=0,expectedFull8=0,expectedFull16=0,expectedFull24=0,expectedFull24release=0;
    std::array<double,128> ratios{};
    for(int tap=0;tap<128;++tap)ratios[tap]=1.+tap*.0001;
    // Actual production geometry; vary weight, manual stack group and ensemble
    // settings. Expected independent weighted/inband counts from geometry.
    for(int count:{1,4,7,8,12,16})
    for(int groups:{1,2,4,7})
    for(bool ensemble:{false,true})
    for(bool soft:{false,true})
    for(bool voiced:{false,true})
    for(float blend:{0.f,.25f,.75f,1.f})
    for(bool clean:{false,true})
    for(double rate:{.001,.501})
    for(int n:{1,4,8,16,24}){
        UnisonSettings settings;settings.blend=blend;settings.stack=0;
        StackGeometryCache::Key k{count,groups,0,0,true,ensemble,soft,voiced,blend,blend};
        const auto g=StackGeometryCache::calculate(k,settings);
        check(g.total==count*groups);
        unsigned weight=0,inband=0;
        for(int tap=0;tap<g.total;++tap)if(.1f*g.weights[tap]!=0.f){
            ++weight;if(!clean||std::abs(rate*ratios[tap])<.5)++inband;
        }
        reset();beginFrame(true);
        for(int i=0;i<n;++i){
            enteredNote(true,i<16&&n==24,false,true);
            for(unsigned o=0;o<2;++o)stack(o,g.total,.1f,g.weights,rate,ratios,0.,g.spread,clean,true,false);
        }
        endFrame();++frames;++configurations;
        check(session.peakActive==unsigned(n));
        check(session.peakReleased==unsigned(n==24?16:0));
        check(session.peakTotalWeighted==2u*unsigned(n)*weight);
        check(session.osc[0].represented==uint64_t(n)*g.total);
        check(session.osc[1].weighted==uint64_t(n)*weight);
        check(session.osc[1].nominalRetained==uint64_t(n)*inband);
        check(session.osc[1].sparse==uint64_t(n));
        check(session.osc[1].widths[g.total]==uint64_t(n));
        const bool full=g.total==16&&weight==16&&inband==16;
        check(session.full1==uint64_t(full&&n==1));
        check(session.full4==uint64_t(full&&n==4));
        check(session.full8==uint64_t(full&&n==8));
        check(session.full16==uint64_t(full&&n==16));
        check(session.full24==uint64_t(full&&n==24));
        check(session.full24release16==uint64_t(full&&n==24));
        expectedFull1+=session.full1;expectedFull4+=session.full4;expectedFull8+=session.full8;expectedFull16+=session.full16;expectedFull24+=session.full24;expectedFull24release+=session.full24release16;
        // Next internal frame contains a retiring note and only one weighted
        // oscillator, so cannot provide simultaneous full-stack coverage.
        beginFrame(false);
        enteredNote(false,true,true,true);enteredNote(true,true,false,true);
        phaseOnly(0);
        stack(1,g.total,.1f,g.weights,rate,ratios,0.,g.spread,clean,false,true);
        endFrame();++frames;
        check(session.osc[0].phaseOnly==1&&session.osc[1].packet==1);
        check(session.retireFrames==1&&session.specialized==1&&session.frames==2);
        check(session.full1==uint64_t(full&&n==1));
        check(session.full4==uint64_t(full&&n==4));
        check(session.full8==uint64_t(full&&n==8));
        check(session.full16==uint64_t(full&&n==16));
        check(session.full24release16==uint64_t(full&&n==24));
        std::ostringstream output;header(output);write(output,48000,128,count,n,23,37,0,37,37,1,blend);
        const auto data=output.str();
        check(std::count(data.begin(),data.end(),'\n')==2);
        const auto split=data.find('\n');
        check(std::count(data.begin(),data.begin()+split,',')==
              std::count(data.begin()+split,data.end(),','));
        check(!session.enabled);
        const auto pre=session.frames;beginFrame(false);endFrame();check(session.frames==pre);
    }
    std::cout<<configurations<<" actual-geometry combinations, "<<frames<<" synthetic internal frames, "
             <<expectedFull1<<" full 1-note, "<<expectedFull4<<" full 4-note, "<<expectedFull8<<" full 8-note, "<<expectedFull16<<" full 16-note frames, "<<expectedFull24<<" full 24-note frames, "
             <<expectedFull24release<<" with 16 released; all exact checks passed\n";
}

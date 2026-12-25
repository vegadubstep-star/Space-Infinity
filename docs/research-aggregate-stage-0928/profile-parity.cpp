#include "AggregateBank.h"
#include "QaStageProfile0928.h"
#include <array>
#include <cassert>
#include <cstring>
#include <cmath>
#include <iostream>
int main(){
    using namespace warpstudy;using namespace infinity::qaStage;
    AggregateBank a,b;a.prepare(true,true,true);b.prepare(true,true,true);
    std::array<double,16> ratios{},spreads{};std::array<float,16>w{},st{};
    for(int i=0;i<16;++i){ratios[i]=1+.001*(i-7);spreads[i]=(i-7.)/7.;w[i]=.0625f;st[i]=float(spreads[i]*.8);}
    for(int o=0;o<2;++o){a.configureGeometry(o,16,w.data(),st.data());b.configureGeometry(o,16,w.data(),st.data());}
    double pha[24][2][16]{},phb[24][2][16]{};uint64_t n=0,events=0;
    for(int f=0;f<2400;++f){
        a.advance();b.advance();
        uint64_t observed=0;
        for(int slot=0;slot<24;++slot)for(int o=0;o<2;++o){
            auto age=1+(f+slot*17)/320;
            if(f==0||(f+slot*17)%320==0){
                for(int i=0;i<16;++i)pha[slot][o][i]=phb[slot][o][i]=std::fmod(.173*i+.012*slot,1.);
            }
            const double rate=.004+.001*slot+.001*o,detune=.016;
            const float amount=.5f+.37f*float(std::sin(f*.021+slot*.027));
            const float gain=.43f,width=.87f;
            float m0=0,s0=0,m1=0,s1=0;
            begin(0,0);warpSample=false;
            a.render(slot,o,age,pha[slot][o],ratios.data(),spreads.data(),rate,detune,o+2,amount,gain,width,m0,s0);
            begin(4,0);warpSample=true;
            b.render(slot,o,age,phb[slot][o],ratios.data(),spreads.data(),rate,detune,o+2,amount,gain,width,m1,s1);
            warpSample=false;
            assert(std::memcmp(&m0,&m1,sizeof(float))==0&&std::memcmp(&s0,&s1,sizeof(float))==0);
            assert(std::memcmp(pha[slot][o],phb[slot][o],16*sizeof(double))==0);
            assert(record.calls[AggregatePrepare]==1&&record.calls[AggregateTick]==1&&record.calls[AggregateOutput]==1);
            observed+=record.routes[AggregateWrap]+record.routes[AggregateSplit];
            assert(record.calls[AggregateEvent]==record.routes[AggregateWrap]+record.routes[AggregateSplit]);
            ++n;
        }
        events+=observed;
    }
    assert(a.calls==b.calls&&a.starts==b.starts&&a.steals==b.steals&&a.wraps==b.wraps&&a.splits==b.splits&&a.backwards==b.backwards&&a.phaseChecks==b.phaseChecks);
    std::cout<<n<<" exact phase/stereo calls, "<<events<<" clocked event depositions including bounded startup prehistory; original counted events equal\n";
}

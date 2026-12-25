// Standalone source-only, frozen terminal extension. No production policy.
#include "AggregateBank.h"
#include <array>
#include <vector>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <memory>
#include <algorithm>
using warpstudy::AggregateBank;
constexpr int D=32,N=24,O=2,F=1300,ring=64;
struct In {
    uint64_t age=0;
    double rate=0,detune=0;
    float amount=0,gain=0,width=0;
    std::array<double,16> ph{};
};
struct Out {uint64_t age=0; float m=0,s=0;};
std::array<double,16> ratios,spreads;
std::array<float,16>w,st;
void configure(AggregateBank& b){
    b.prepare(true,true,false);
    for(int o=0;o<O;++o)b.configureGeometry(o,16,w.data(),st.data());
}
void tick(AggregateBank& b,int slot,int o,In& x,Out& y){
    y={x.age,0,0};
    b.render(slot,o,x.age,x.ph.data(),ratios.data(),spreads.data(),x.rate,x.detune,2+o,x.amount,x.gain,x.width,y.m,y.s);
}
struct Slot {
    In previous{};int last=-1,first=-1;
    std::array<Out,ring> pending{};
    std::array<int,ring> stamps{};
    Slot(){stamps.fill(-1);}
};
struct Transport {
    AggregateBank bank;
    std::array<std::array<Slot,O>,N> slots{};
    uint64_t terminalTicks=0,queued=0;bool fast=false;
    explicit Transport(bool useFast=false):fast(useFast){configure(bank);}
    void end(int slot,int o,int f){
        auto& s=slots[slot][o];if(!s.previous.age)return;
        assert(f==s.last+1);
        const auto saved=bank.frame;
        // A new age may not touch the old source state until these <=D
        // bounded extrapolated ticks have supplied delayed prior-age samples.
        std::array<std::array<float,2>,D> terminal{};
        if(fast){auto& x=s.previous;bank.terminal(slot,o,ratios.data(),spreads.data(),x.rate,x.detune,2+o,x.amount,terminal);terminalTicks+=25;}
        for(int t=f;t<f+D;++t){
            Out y;
            if(fast)y={s.previous.age,terminal[t-f][0],terminal[t-f][1]};
            else{bank.frame=uint64_t(t+1);tick(bank,slot,o,s.previous,y);++terminalTicks;}
            if(t-D<s.first)continue;
            // t-D denotes exactly one actual input frame in this old age.
            assert(t-D<=s.last);
            const auto k=t&(ring-1);
            assert(s.stamps[k]==-1);
            s.pending[k]=y;s.stamps[k]=t;++queued;
        }
        bank.frame=saved;
        bank.states[slot][o].live=false;
        s.previous={};s.last=s.first=-1;
    }
    Out render(int slot,int o,int f,In x){
        bank.frame=uint64_t(f+1);
        auto& s=slots[slot][o];
        if(s.previous.age&&s.previous.age!=x.age)end(slot,o,f);
        Out live{};
        if(x.age){
            if(!s.previous.age)s.first=f;
            else x.ph=s.previous.ph;
            tick(bank,slot,o,x,live);
            s.last=f;s.previous=x;
            if(f-D<s.first)live={};
        }
        const int k=f&(ring-1);
        if(s.stamps[k]==f){
            assert(!live.age);
            live=s.pending[k];s.stamps[k]=-1;
        }else assert(s.stamps[k]==-1);
        return live;
    }
};
using Line=std::array<In,F>;
In input(int slot,int o,int t,uint64_t age){
    In x;x.age=age;if(!age)return x;
    x.rate=.002+.0008*slot+.001*o+.0008*std::sin(t*.032);
    x.detune=.025+.014*std::sin(t*.019+slot);
    x.amount=float(.5+.45*std::sin(t*.043+o));
    x.gain=float(.3+.1*std::sin(t*.021));x.width=float(.8+.2*std::sin(t*.07));
    for(int i=0;i<16;++i)x.ph[i]=std::fmod(.123*age+.173*i+.014*slot,1.);
    return x;
}
int main(){
    for(int i=0;i<16;++i){ratios[i]=1+.001*(i-7);spreads[i]=(i-7.)/7.;w[i]=.0625f;st[i]=float(spreads[i]*.8);}
    auto source=std::make_unique<std::array<Line,O>[]>(N);
    auto expected=std::make_unique<std::array<Out,F+D>[] >(N*O);
    auto ref=std::make_unique<AggregateBank>();configure(*ref);
    // Generate isolated irregular age intervals: at simultaneous boundaries,
    // rapid repeated steals/gaps and long stable stretches. No musical content.
    for(int s=0;s<N;++s)for(int o=0;o<O;++o){
        uint64_t age=0;int stop=0;
        for(int f=0;f<F;++f){
            if(f>=stop){++age;stop=f+std::array<int,8>{180,3,5,1,27,13,4,95}[(age+s%2)%8];}
            const auto a=((age+s)%9==0||f>=F-50)?0:age;
            source[s][o][f]=input(s,o,f,a);
        }
        // Independent age-by-age offline reference with explicit frozen terminal
        // extension. Each interval uses its own reset correction state.
        for(int f=0;f<F;){
            const auto a=source[s][o][f].age;
            if(!a){++f;continue;}
            int z=f+1;while(z<F&&source[s][o][z].age==a)++z;
            ref->retire(0);In prev{};
            for(int t=f;t<z+D;++t){
                auto x=t<z?source[s][o][t]:prev;
                if(t>f)x.ph=prev.ph;
                ref->frame=uint64_t(t+1);Out y;tick(*ref,0,o,x,y);prev=x;
                if(t>=f+D){auto& e=expected[s*O+o][t];assert(!e.age);e=y;}
            }
            f=z;
        }
    }
    auto b=std::make_unique<Transport>(true);auto full=std::make_unique<Transport>();
    std::vector<double> steady,burst;
    size_t n=0,nonzero=0;double maxerr=0;
    for(int f=0;f<F+D;++f){
        auto begin=std::chrono::steady_clock::now();
        auto before=b->terminalTicks;
        for(int s=0;s<N;++s)for(int o=0;o<O;++o){
            const auto x=f<F?source[s][o][f]:In{};
            const auto y=b->render(s,o,f,x),e=expected[s*O+o][f],q=full->render(s,o,f,x);
            assert(y.age==q.age && std::memcmp(&y.m,&q.m,sizeof(float))==0 && std::memcmp(&y.s,&q.s,sizeof(float))==0);
            assert(y.age==e.age);
            assert(std::memcmp(&y.m,&e.m,sizeof(float))==0&&std::memcmp(&y.s,&e.s,sizeof(float))==0);
            maxerr=std::max(maxerr,double(std::max(std::abs(y.m-e.m),std::abs(y.s-e.s))));
            n++;nonzero+=y.age!=0;
        }
        auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count();
        (b->terminalTicks==before?steady:burst).push_back(us);
    }
    auto stat=[](const char* name,std::vector<double>& v){std::sort(v.begin(),v.end());std::printf("%s frames=%zu p50_us=%.3f max_us=%.3f\n",name,v.size(),v[v.size()/2],v.back());};
    std::printf("exact_output_records=%zu active_delayed_records=%zu max_error=%.9g terminal_ticks=%llu pending_records=%llu transport_bytes=%zu bank_bytes=%zu\n",n,nonzero,maxerr,(unsigned long long)b->terminalTicks,(unsigned long long)b->queued,sizeof(Transport),sizeof(AggregateBank));
    stat("steady_48_sources",steady);stat("retirement_48_sources",burst);
    // Local synthetic source-only 128-frame blocks; repeat same per-source
    // input values in both arms, exact source ticks where each age is live.
    using Clock=std::chrono::steady_clock;
    for(int cadence:{0,128,8,1}){
        auto trial=std::make_unique<Transport>(true);
        auto baseline=std::make_unique<Transport>();
        std::array<std::array<In,O>,N> states{};
        std::vector<double> a,btime;
        volatile float guard=0;
        for(int block=0;block<16;++block){
            auto run=[&](bool flush){
                auto start=Clock::now();
                for(int i=0;i<128;++i){
                    int f=block*128+i;
                    const uint64_t age=1+(cadence?f/cadence:0);

                    for(int s=0;s<N;++s)for(int o=0;o<O;++o){
                        In x=input(s,o,f,age);Out y;
                        if(flush)y=trial->render(s,o,f,x);
                        else y=baseline->render(s,o,f,x);
                        guard=guard+y.m+y.s;
                    }
                }
                return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            };
            // Reverse order each block; neither arm shares mutable source state.
            double av,bv;if(block&1){bv=run(true);av=run(false);}else{av=run(false);bv=run(true);}
            if(block>1){a.push_back(av);btime.push_back(bv);}
        }
        std::sort(a.begin(),a.end());std::sort(btime.begin(),btime.end());
        std::printf("cadence=%d old_event_flush_median_ms=%.4f old_event_flush_max_ms=%.4f event_flush_median_ms=%.4f event_flush_max_ms=%.4f terminal_ticks=%llu guard=%g\n",
            cadence,a[a.size()/2],a.back(),btime[btime.size()/2],btime.back(),(unsigned long long)trial->terminalTicks,double(guard));
    }
}

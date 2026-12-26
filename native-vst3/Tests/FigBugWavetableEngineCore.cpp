#include "../Source/FigBugWavetableEngine.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <stdexcept>
#include <vector>
using namespace infinity::rebuild;
static TableBank bank;
static bool audioScope=false;
static size_t rtAlloc=0,rtFree=0;
void* operator new(size_t n){if(audioScope)++rtAlloc; if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{if(p&&audioScope)++rtFree;std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,size_t)noexcept{::operator delete(p);}
static void check(bool b,const char* what){if(!b)throw std::runtime_error(what);}
struct Rt {Rt(){audioScope=true;}~Rt(){audioScope=false;}};
static void correctness(){
    // Native table harmonic caps, wrap, and a real sine phase/pitch check.
    for(auto& shape:bank.tables)for(auto& t:shape)check(t.front()==t.back(),"table wrap");
    for(int level=0;level<kLevels;++level){
        auto* table=bank.get(Wave::Saw,level);
        const int harmonic=(512>>level)+1;
        double re=0,im=0;
        for(int i=0;i<kTableSize;++i){auto x=2*kPi*i*harmonic/kTableSize;re+=table[i]*std::cos(x);im+=table[i]*std::sin(x);}
        check(std::hypot(re,im)/kTableSize<1.e-6,"out-of-band table partial");
    }
    constexpr int N=1024;
    std::array<float,N> l{},r{},l2{},r2{};
    for(int count:{1,2,7,8,16}){
        FigBugParams params;params.voices=count;params.detune=.96f;params.spread=1;params.gain=.25f;
        auto p=figBugPlan(params);
        FigBugWavetableEngine a,b;
        a.noteOn(17,count,true);b.noteOn(17,count,true);
        a.configure(bank,Wave::Saw,p,60,48000,.96f,128);
        b.configure(bank,Wave::Saw,p,60,48000,.96f,128);
        check(a.inspect().voices()==count,"voice count");
        std::array<uint32_t,kTaps> phase{},step{};
        for(int t=0;t<count;++t){phase[t]=a.inspect().phaseForTesting(t);step[t]=a.inspect().stepForTesting(t);if(t)check(step[t]>step[t-1],"independent detune increments");}
        l.fill(0);r.fill(0);l2.fill(0);r2.fill(0);
        {Rt rt;a.processAdding(l.data(),r.data(),N);for(int i=0;i<N;){int n=std::min(N-i,63);b.processAdding(l2.data()+i,r2.data()+i,n);i+=n;}}
        double energy=0,delta=0,err=0;
        for(int i=0;i<N;++i){check(std::isfinite(l[i])&&std::isfinite(r[i]),"nonfinite audio");energy+=l[i]*l[i]+r[i]*r[i];delta+=(l[i]-r[i])*(l[i]-r[i]);err=std::max({err,double(std::abs(l[i]-l2[i])),double(std::abs(r[i]-r2[i]))});}
        check(energy>1.e-4,"silent unison");if(count>1)check(delta>1.e-4,"stereo spread");
        check(err<2.e-5,"render partition variance");
        for(int t=0;t<count;++t)check(a.inspect().phaseForTesting(t)==phase[t]+uint32_t(step[t]*uint32_t(N)),"phase advance");
        params.detune=.16f;params.spread=0;
        p=figBugPlan(params);auto oldPhase=a.inspect().phaseForTesting(0);
        a.configure(bank,Wave::Saw,p,60,48000,.96f,128);
        check(a.inspect().phaseForTesting(0)==oldPhase,"detune reset phase");
        l.fill(0);r.fill(0);
        {Rt rt;a.processAdding(l.data(),r.data(),127);a.processAdding(l.data()+127,r.data()+127,N-127);}
        for(int t=0;t<count;++t){uint32_t target=uint32_t(std::llround((440.*std::exp2(-9./12.))*p.ratio[t]/48000.*4294967296.0));check(a.inspect().stepForTesting(t)==target,"pitch ramp target");}
        for(int i=128;i<N;++i)check(std::abs(l[i]-r[i])<2.e-5f,"mono width");
        std::cout<<"PASS "<<count<<" actual taps, stereo/mono, independent pitch, automation, phase and block partition\n";
    }
    check(!rtAlloc&&!rtFree,"realtime allocation");
}

struct Note {FigBugWavetableEngine a,b;int midi;};
struct Case {int rate,block;};
static int run(Case c,int count,bool motion,bool strict){
    constexpr int notes=24;
    std::array<Note,notes> stack{};
    FigBugParams pa;pa.voices=count;pa.detune=.96f;pa.spread=1.f;pa.gain=.25f;
    FigBugParams pb=pa;pb.detune=.62f;
    const int chord[8]={48,51,55,58,60,63,67,70};
    for(int i=0;i<notes;++i){
        stack[i].midi=chord[i%8]+2*(i/8);
        stack[i].a.noteOn(17374u*uint32_t(i+1),count);
        stack[i].b.noteOn(8911u*uint32_t(i+1),count);
    }
    std::array<float,256> l{},r{},outL{},outR{};
    std::vector<double> times;times.reserve(1200);
    const int iterations=720;
    double energy=0,maxStep=0;float peak=0,prevL=0,prevR=0;
    auto deadline=1000.0*c.block/c.rate;
    for(int block=0;block<iterations+32;++block){
        auto start=std::chrono::steady_clock::now();
        {Rt scope;
        if(motion&&block%4==0){
            pa.detune=.6f+.35f*std::sin(float(block)*.17f);pb.detune=1.f-pa.detune;
        }
        const auto a=figBugPlan(pa),b=figBugPlan(pb);
        outL.fill(0);outR.fill(0);
        for(int i=0;i<notes;++i){
            // Three groups of eight overlapping notes. The first two are
            // long-release tails; no allocation, culling or tap count changes.
            auto& n=stack[i];
            n.a.configure(bank,Wave::Saw,a,n.midi,c.rate,.96f,c.rate/200);
            n.b.configure(bank,Wave::Triangle,b,n.midi+12,c.rate,.96f,c.rate/200);
            l.fill(0);r.fill(0);
            n.a.processAdding(l.data(),r.data(),c.block);
            n.b.processAdding(l.data(),r.data(),c.block);
            const float env=(i<16?.7f:1.f)/24.f; // pad overlap remains fully rendered
            for(int j=0;j<c.block;++j){outL[j]+=env*l[j];outR[j]+=env*r[j];}
        }
        }
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(block>=32)times.push_back(ms);
        for(int j=0;j<c.block;++j){check(std::isfinite(outL[j])&&std::isfinite(outR[j]),"nonfinite stress audio");energy+=outL[j]*outL[j]+outR[j]*outR[j];peak=std::max({peak,std::abs(outL[j]),std::abs(outR[j])});maxStep=std::max({maxStep,double(std::abs(outL[j]-prevL)),double(std::abs(outR[j]-prevR))});prevL=outL[j];prevR=outR[j];}
    }
    int miss=0;for(auto t:times)miss+=t>deadline;
    std::sort(times.begin(),times.end());
    auto q=[&](double percentile){return times[size_t(std::ceil(percentile*times.size()))-1];};
    std::cout<<"BENCH taps="<<count<<" notes="<<notes<<" osc=2 rate="<<c.rate<<" block="<<c.block
        <<" automated="<<motion<<" budget_ms="<<deadline<<" p50_ms="<<q(.5)<<" p99_ms="<<q(.99)
        <<" max_ms="<<times.back()<<" deadline_misses="<<miss<<"/"<<times.size()<<" peak="<<peak
        <<" rms="<<std::sqrt(energy/(2.*c.block*(iterations+32)))<<" maxstep="<<maxStep<<"\n";
    check(energy>0&&peak<2,"invalid stress level");check(!rtAlloc&&!rtFree,"RT allocation stress");
    return strict&&(miss>0||q(.99)>deadline*.6);
}
int main(int argc,char** argv){
    try {
        bool strict=argc>1&&std::strcmp(argv[1],"--strict")==0;
        bank.prepare();correctness();
        int bad=0;
        constexpr Case cases[]={{44100,128},{48000,64},{48000,128},{48000,256},{96000,128},{96000,256}};
        for(auto c:cases)bad+=run(c,8,true,strict);
        for(auto c:cases)run(c,16,true,false); // optional capacity diagnostic only
        std::cout<<"8-voice timing gate failures="<<bad<<" (strict="<<strict<<")\n";
        return bad?2:0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}

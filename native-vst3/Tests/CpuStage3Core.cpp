#include "../Source/SpaceStack/Modules.h"
#include "../Source/UnisonSmoothFast.h"
#include <chrono>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <array>
#ifdef COMPARE_BASELINE
namespace previous {
#include "../baseline/SpaceStack/Modules.h"
}
#endif

namespace {
void require(bool set,const char* reason){if(!set)throw std::runtime_error(reason);}
uint32_t seed=0xEF68A21;
double random01(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return (seed>>8)/16777215.;}
double smoothWaves(){
    double maxError=0;
#if defined(__SSE2__) || defined(_M_X64)
    for(int t=0;t<200000;++t){
        double phase[]{random01(),random01()},old[]{phase[0],phase[1]},rates[]{.6+.8*random01(),.6+.8*random01()},spread[]{2*random01()-1,2*random01()-1};
        double rate=.3*(2*random01()-1),detune=.1*(2*random01()-1),increments[2];
        float waves[2];const int shape=2+t%2;
        require(infinity::advanceSmoothPair(phase,rates,spread,rate,detune,shape,increments,waves),"unexpected phase fallback");
        for(int i=0;i<2;++i){
            const double increment=rate*rates[i]*(1+detune*spread[i]);
            old[i]+=increment;old[i]-=std::floor(old[i]);
            require(std::abs(phase[i]-old[i])<1e-15&&std::abs(increments[i]-increment)<1e-15,"phase changed");
            const float ref=shape==2?std::sin(float(6.283185307179586476925286766559*old[i])):float(4*std::abs(old[i]-.5)-1);
            maxError=std::max(maxError,double(std::abs(ref-waves[i])));
        }
    }
    double phase[]{.2,.3},rate[]{1,1},spread[]{0,0},step[2];float y[2];
    require(!infinity::advanceSmoothPair(phase,rate,spread,3,0,2,step,y)&&phase[0]==.2&&phase[1]==.3,"fallback changed state");
#endif
    require(maxError<=1.e-6,"wave mismatch");return maxError;
}
void ringAndHistory(){
    fx5::Ring ring;ring.init(24,true);
    require(ring.silent(),"new ring not silent");ring.put(1);
    for(size_t i=0;i<ring.b.size();++i){
        require(!ring.silent(),"tail suspended prematurely");ring.put(0);
    }
    require(ring.silent(),"tail failed to suspend");
    ring.put(std::numeric_limits<double>::quiet_NaN());
    require(!ring.silent(),"NaN must wake");
    quality::History history;
    std::array<double,64> ref{};unsigned pos=0;
    for(int i=0;i<100000;++i){
        const double x=2*random01()-1;ref[--pos&63]=x;history.push(x);
        double expected=0;for(unsigned j=0;j<16;++j)expected+=quality::taps[j]*(ref[(pos+j)&63]+ref[(pos+31-j)&63]);
        require(expected==history.odd(),"FIR changed");
        for(unsigned j:{0u,16u,31u,63u,100u})require(history.at(j)==ref[(pos+j)&63],"history changed");
    }
}
template<class E> fx5::V setup(E& e,int kind,double sr){
    e.prepare(kind,sr);fx5::V p{};
    for(size_t i=0;i<e.spec.size();++i)p[i]=e.spec[i].d;
    if(kind==9){p[2]=23;p[3]=31;p[4]=p[5]=0;p[6]=12;p[7]=1;p[11]=55;p[12]=18;p[13]=2;p[15]=-2;p[23]=1;p[24]=45;p[25]=35;}
    if(kind==10){p[3]=5;p[4]=.15;p[5]=40;p[14]=60;p[15]=2;p[17]=-3;p[25]=25;}
    if(kind==14){p[7]=3;p[8]=150;}
    if(kind==3){p[2]=3;p[3]=1;p[4]=930;p[5]=1.4;p[7]=48;p[8]=67;p[9]=1;}
    return p;
}
#ifdef COMPARE_BASELINE
using Reference=previous::fx5::Engine;
#else
using Reference=fx5::Engine;
#endif
void distortionSilence(){
    for(int q:{2,4}){
        quality::Channel a;
#ifdef COMPARE_BASELINE
        previous::quality::Channel b;
#else
        quality::Channel b;
#endif
        for(int i=0;i<4400;++i){
            const double x=(i<100||i==1000||i==2900)?.6*std::sin(.031*i):0.;
            const bool dc=i>=1800&&i<2600;
            auto transfer=[&](double in){return std::tanh(in*2)+(dc?.15:0.);};
            const double l=a.filtered(x,q,transfer,true),r=b.filtered(x,q,transfer,true);
            require(std::abs(l-r)<=1.e-13,"silent oversampling wake, DC transfer or filter history changed");
            if(i==850||i==1600)require(a.silentFrames>=256,"zero-origin fast path did not suspend");
            if(dc)require(a.silentFrames==0,"DC-producing transfer was suspended");
        }
    }
}
struct Result {double error=0;bool quiet=false;};
Result parity(int kind,int factor=0){
    constexpr double sr=48000;
    auto current=std::make_unique<fx5::Engine>();auto baseline=std::make_unique<Reference>();
    auto p=setup(*current,kind,sr),q=setup(*baseline,kind,sr);
    current->factor=baseline->factor=factor;
    current->time.power.match=baseline->time.power.match=true;
    current->driveMix.match=baseline->driveMix.match=true;
    const int n=kind==9?540000:kind==10?245000:kind==3?40000:100000;
    Result result;
    int wake=n-10000;
    for(int i=0;i<n;++i){
        // Long silence, initial impulse and later retrigger. A moving filter
        // and gate automation exercise the cached coefficients during audio.
        float l=0,r=0;
        if(i==2048||i==wake){l=.65f;r=-.31f;}
        if(kind==3||kind==14){
            l=float(.3*std::sin(.025*i));r=float(.2*std::sin(.031*i));
            if(i%707==0){current->note(36+(i/707)%48);baseline->note(36+(i/707)%48);}
        }
        if(i%505==0&&kind==3){p[4]=q[4]=100+1500*random01();p[5]=q[5]=.6+5*random01();}
        if(i%443==0&&kind==14){p[8]=q[8]=20+500*random01();p[7]=q[7]=.3+50*random01();}
        if(kind==9&&i==wake-5000){p[2]=q[2]=47;p[3]=q[3]=59;}
        if(kind==10&&i==wake-5000){p[2]=q[2]=1;p[9]=q[9]=.7;}
        if(i==wake-1){
            double zero[2]{};
            if(kind==9)result.quiet=current->time.echoNetworkQuiet(zero);
            if(kind==10)result.quiet=current->time.reverbNetworkQuiet(zero);
        }
        float a=l,b=r;current->tick(l,r,p);baseline->tick(a,b,q);
        require(std::isfinite(l)&&std::isfinite(r)&&std::isfinite(a)&&std::isfinite(b),"nonfinite rack output");
        result.error=std::max({result.error,double(std::abs(l-a)),double(std::abs(r-b))});
    }
    require(result.error<=1.e-8,"rack output parity exceeded tolerance");
    if(kind==9||kind==10)require(result.quiet,"tail did not reach suspension before retrigger");
    return result;
}
template<class E> double timer(int kind,int factor,bool idle){
    auto engine=std::make_unique<E>();
    auto p=setup(*engine,kind,48000);
    engine->factor=factor;
    double sum=0;
    constexpr int warm=2048,measured=96000;
    auto sample=[&](int i){
        float l=idle?0.f:float(.4*std::sin(.021*i)),r=idle?0.f:float(.3*std::sin(.026*i));
        engine->tick(l,r,p);sum+=std::abs(l)+std::abs(r);
    };
    for(int i=0;i<warm;++i)sample(i);
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<measured;++i)sample(i);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    if(!std::isfinite(sum))throw std::runtime_error("nonfinite benchmark");
    return ms;
}
}
int main(){
    try{
        ringAndHistory();distortionSilence();
        std::cout<<"smooth waveform max error: "<<smoothWaves()<<"\n";
        for(int kind:{9,10,14}){
            auto result=parity(kind);
            std::cout<<"module "<<kind<<" max error "<<result.error<<", tail quiet "<<result.quiet<<"\n";
        }
        for(int q:{0,1,2,4}){
            auto result=parity(3,q);
            std::cout<<"drive factor "<<q<<" max error "<<result.error<<"\n";
        }
#ifdef COMPARE_BASELINE
        for(const auto kind:{9,10,14,3})for(bool idle:{true,false}){
            std::array<double,3> old{},now{};
            for(int rep=0;rep<3;++rep){old[rep]=timer<Reference>(kind,4,idle);now[rep]=timer<fx5::Engine>(kind,4,idle);}
            std::sort(old.begin(),old.end());std::sort(now.begin(),now.end());
            std::cout<<"module "<<kind<<(idle?" idle":" signal")<<": old "<<old[1]<<" ms, new "<<now[1]<<" ms, change "<<100*(now[1]/old[1]-1)<<"%\n";
        }
#endif
        std::cout<<"PASS stage 3 core\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}

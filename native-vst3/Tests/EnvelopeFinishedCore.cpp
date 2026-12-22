#include "EnvelopeFinishedReference.h"
#include "AnalogueCircuit.h"
#include <array>
#include <cassert>
#include <chrono>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>
template<class E> float tick(E& e,bool released,double sr,float a,float d,float s,float r,float h,float c) {
    return e.next(released,sr,a,d,s,r,h,c,-c,c*.5f);
}
template<class E> double run(int mode,int samples){
    std::array<E,24> e;
    const double rate=192000;
    for(auto& v:e){for(int n=0;n<3000;++n)tick(v,false,rate,.005f,.01f,.7f,.02f,0,.11f);
        if(mode==1){for(int n=0;n<9000;++n)tick(v,true,rate,.005f,.01f,.7f,.02f,0,.11f);}}
    volatile float sum=0;
    const auto start=std::chrono::steady_clock::now();
    for(int n=0;n<samples;++n)for(size_t i=0;i<e.size();++i){
        const float r=mode==2?.1f+float(n%997)*.0001f:mode==1?.02f:2.f;
        const bool released=mode!=3;
        sum+=tick(e[i],released,rate,.005f,.01f,.7f,r,0,.11f);
    }
    const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    if(sum<0)std::cerr<<sum;
    return elapsed;
}
int main(int argc,char**){
    std::mt19937 rng(8768);
    uint64_t checks=0,ended=0;
    for(int i=0;i<2000;++i){
        OriginalEnvelope a;AnalogueEnvelope b;
        double sr=double(std::array<int,3>{176400,192000,384000}[i%3]);
        float attack=.0001f+float(rng()%1000)*.000001f,decay=.0001f+float(rng()%1000)*.000001f;
        float release=.0001f+float(rng()%1000)*.000001f,hold=float(rng()%1000)*.0000001f;
        float sustain=float(rng()%1000)/1000.f,curve=float(int(rng()%2000)-1000)/1000.f;
        int noteOff=int(rng()%1300);
        for(int n=0;n<4096;++n){
            if(i%3==0&&n%31==0)release=.0001f+float(rng()%3000)*.000001f;
            if(i%5==0&&n%997==0)curve=float(int(rng()%2000)-1000)/1000.f;
            const auto x=tick(a,n>=noteOff,sr,attack,decay,sustain,release,hold,curve);
            const auto y=tick(b,n>=noteOff,sr,attack,decay,sustain,release,hold,curve);
            
            if(std::memcmp(&x,&y,4)||a.stage!=b.stage||a.phase!=b.phase){
                std::cerr<<"mismatch "<<i<<' '<<n<<' '<<std::setprecision(12)<<x<<' '<<y<<' '<<a.phase<<' '<<b.phase<<'\n';return 1;}
            ++checks;if(a.stage==3&&a.phase>=1)++ended;
        }
    }
    std::cout<<"exact outputs and observable phase/stage: "<<checks<<" samples, "<<ended<<" completed release samples\n";
    if(argc<2)return 0;
    std::cout<<"mode,trial,original_ms,finished_ms\n";
    for(int mode=0;mode<4;++mode)for(int t=0;t<5;++t){
        double a=0,b=0;
        if(t%2==0){a=run<OriginalEnvelope>(mode,100000);b=run<AnalogueEnvelope>(mode,100000);}
        else {b=run<AnalogueEnvelope>(mode,100000);a=run<OriginalEnvelope>(mode,100000);}
        std::cout<<mode<<','<<t<<','<<a<<','<<b<<'\n';
    }
}

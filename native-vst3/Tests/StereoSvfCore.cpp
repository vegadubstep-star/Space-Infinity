#include "StereoCircuitKernels.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
struct Voice {PreparedAnalogueSvf q,cascade;double m[2]{},s[2]{},cm[2]{},cs[2]{};};
std::array<float,2> scalar(Voice& v,float m,float s,int mode) {
    const int response=mode==4?0:mode-1;
    const auto x=v.q.process(m,v.m),y=v.q.process(s,v.s);
    if(mode==4)return {v.cascade.process(x[0],v.cm)[0],v.cascade.process(y[0],v.cs)[0]};
    return {x[size_t(response)],y[size_t(response)]};
}
std::array<float,2> pair(Voice& v,float m,float s,int mode) {
    auto y=infinity::svfStereoPair(v.q,m,s,v.m,v.s,mode==4?0:mode-1);
    if(mode==4)y=infinity::svfStereoPair(v.cascade,y[0],y[1],v.cm,v.cs,0);
    return y;
}
template<bool P> double bench(int mode,bool move){
    std::array<Voice,24> v{};volatile float accum=0;
    for(size_t i=0;i<v.size();++i){v[i].q.prepare(.015+double(i)*.001,.38);v[i].cascade.prepare(.015+double(i)*.001,1.4142);}
    float a=.1f,b=-.16f;const auto begin=std::chrono::steady_clock::now();
    for(int n=0;n<120000;++n){a+=n%256<128?.003f:-.003f;b+=n%153<76?.002f:-.002f;
        for(size_t i=0;i<v.size();++i){
            if(move){const double g=.01+double(i)*.001+double(n%512)*.00001;v[i].q.prepare(g,.38);v[i].cascade.prepare(g,1.4142);}
            auto y=P?pair(v[i],a,b,mode):scalar(v[i],a,b,mode);accum+=y[0]+y[1];
        }
    }
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}
int main(int argc,char**){
    std::mt19937 rng(41275);Voice a,b;
    for(int n=0;n<2000000;++n){
        if(n%1000==0)a=b={};
        const double g=std::tan(3.141592653589793*double(20+rng()%76780)/192000);
        const double d=.075+double(rng()%1000)*.00135;
        a.q.prepare(g,d);b.q.prepare(g,d);a.cascade.prepare(g,1.4142);b.cascade.prepare(g,1.4142);
        const float m=float(int(rng()%20001)-10000)*.00001f,s=float(int(rng()%20001)-10000)*.00001f;const int mode=1+int(rng()%4);
        const auto x=scalar(a,m,s,mode),y=pair(b,m,s,mode);
        if(std::memcmp(x.data(),y.data(),sizeof(x))||std::memcmp(a.m,b.m,sizeof(a.m))||std::memcmp(a.s,b.s,sizeof(a.s))||std::memcmp(a.cm,b.cm,sizeof(a.cm))||std::memcmp(a.cs,b.cs,sizeof(a.cs))){
            std::cerr<<"mismatch "<<n<<' '<<mode<<'\n';return 1;
        }
    }
    std::cout<<"2M exact stereo output and independent double state checks\n";
    if(argc<2)return 0;
    std::cout<<"mode,moving,trial,scalar_ms,pair_ms\n";
    for(int mode=1;mode<=4;++mode)for(bool moving:{false,true})for(int t=0;t<3;++t){
        double a,b;if(t%2){b=bench<true>(mode,moving);a=bench<false>(mode,moving);}else{a=bench<false>(mode,moving);b=bench<true>(mode,moving);}
        std::cout<<mode<<','<<moving<<','<<t<<','<<a<<','<<b<<'\n';
    }
}

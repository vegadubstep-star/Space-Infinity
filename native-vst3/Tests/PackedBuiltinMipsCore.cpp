#include "PackedBuiltinMips.h"
#include <array>
#include <random>
#include <iostream>
#include <chrono>
#include <cmath>
#include <cstring>
namespace {
using namespace infinity;
struct Data {
    std::array<float,2*9*512> tables{};
    std::array<PackedBuiltinFrame,2> packed{};
    std::array<double,16> ratios{},logs{},phase{};
    std::array<float,16> weights{},stereo{};
    Data(){
        std::mt19937 rng(921901);std::uniform_real_distribution<double> u(0,1);
        for(int f=0;f<2;++f)for(int m=0;m<9;++m)for(int i=0;i<512;++i){
            double x=0;for(int h=1;h<=std::max(1,128>>m);++h)x+=std::sin(6.283185307179586*h*i/512.+f*.3)/h;
            tables[(f*9+m)*512+i]=float(x*.4);
        }
        for(int f=0;f<2;++f)packed[f].prepare(tables.data()+f*9*512);
        for(int i=0;i<16;++i){logs[i]=.13*(u(rng)-.5);ratios[i]=std::exp2(logs[i]);phase[i]=u(rng);weights[i]=float(.01+u(rng));stereo[i]=float(2*u(rng)-1);}
    }
};
template<int N> void original(const Data& d,std::array<double,16>& phases,double rate,double baseLod,bool top,float mix,float level,float width,float& mid,float& side){
    BuiltinFrameRead f{d.tables.data(),d.tables.data()+9*512,mix};
    for(int i=0;i<N;++i){
        const auto delta=rate*d.ratios[i];auto& p=phases[i];p+=delta;if(p<0||p>=1)p-=std::floor(p);
        const auto g=level*d.weights[i];if(g==0||std::abs(delta)>=.5)continue;
        const float weighted=(top?f.sampleMip0Wrapped(p):f.sampleWrapped(p,std::clamp(float(baseLod+d.logs[i]),0.f,8.f)))*g;
        mid+=weighted;if(width>0)side+=weighted*width*d.stereo[i];
    }
}
template<int N> void candidate(const Data& d,std::array<double,16>& phases,double rate,double lod,bool top,float mix,float level,float width,float& mid,float& side){
    renderPackedBuiltinPositive<N>(phases.data(),d.ratios.data(),d.logs.data(),d.weights.data(),d.stereo.data(),rate,lod,top,d.packed[0],d.packed[1],mix,level,width,mid,side);
}
template<int N> bool test(const Data& d){
    auto a=d.phase,b=a;std::mt19937 rng(101229);std::uniform_real_distribution<double> u(0,1);
    for(int k=0;k<1000000;++k){
        const bool top=k%5==0;const double rate=top?.00001+.0008*u(rng):.00085+.455*u(rng),lod= k%7==0?8.:8.2*u(rng)-.1;
        const float mix=k%3==0?0.f:k%3==1?1.f:float(u(rng)),level=float(.01+u(rng)),width=float(.01+.99*u(rng));
        if(k%73==0)a[k%N]=b[k%N]=.999999999;
        float m=.012f,s=-.023f,p=m,q=s;
        original<N>(d,a,rate,lod,top,mix,level,width,m,s);candidate<N>(d,b,rate,lod,top,mix,level,width,p,q);
        if(a!=b||std::memcmp(&m,&p,4)||std::memcmp(&s,&q,4)){std::cerr<<"parity failure "<<N<<','<<k<<'\n';return false;}
    }
    return true;
}
volatile float sink;
template<int N> void bench(const Data& d){
 for(double rate:{.0003,.0008,.003,.015,.08})for(float mix:{0.f,.37f}){
    const bool top=rate<.0009;const double lod=std::log2(rate*1024.);
    auto run=[&](bool opt){auto p=d.phase;auto start=std::chrono::steady_clock::now();for(int k=0;k<400000;++k){float m=0,s=0;double move=rate*(1.+.0001*(k%19));if(opt)candidate<N>(d,p,move,lod,top,mix,.4f,.9f,m,s);else original<N>(d,p,move,lod,top,mix,.4f,.9f,m,s);sink=m+s;}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
    std::array<double,5>a,b;for(int i=0;i<5;++i){if(i%2==0){a[i]=run(false);b[i]=run(true);}else{b[i]=run(true);a[i]=run(false);}}
    std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::cout<<N<<','<<rate<<','<<mix<<','<<a[2]<<','<<b[2]<<','<<100*(1-b[2]/a[2])<<'\n';
 }
}
}
int main(int argc,char**){Data d;if(!test<8>(d)||!test<16>(d))return 1;std::cout<<"2M exact positive stack frames (24M actual tap advances); all nine mips, phase wrap and morph\n";if(argc>1){bench<8>(d);bench<16>(d);}}

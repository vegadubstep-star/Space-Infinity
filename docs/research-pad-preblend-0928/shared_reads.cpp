#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include <array>
#include <vector>
#include <iostream>
#include <chrono>
#include <random>
#include <cstring>
#include <cmath>
#include <cassert>
using D16=std::array<double,16>;
using F16=std::array<float,16>;
struct Cache{infinity::CustomTableQuality::FrameRead read;float scan;};
int main(){
 auto bank=infinity::PhysicalWaveBank::build();infinity::Wavetable wt;wt.count=17;
 constexpr double pi=3.141592653589793;
 for(int f=0;f<17;++f)for(int i=0;i<512;++i){double p=2*pi*i/512;wt.frames[f][i]=float(.65*std::sin(p)+.28*std::sin((3+f)*p)+.07*std::sin((39+2*f)*p));}
 auto custom=infinity::CustomTableQuality::build(wt);
 uint64_t comps=0,hits=0,misses=0,prepared=0;double elapsed[2]={};
 std::cout<<"rate,shape,scan_type,mode,ms,hits,misses,prepared\n";
 for(int rate:{44100,48000,96000})for(int shape:{6,7,30})for(int scanType:{0,1,2,3}){
    constexpr int N=4096,notes=24;
    std::array<D16,notes> p0{},refPhase{};
    std::mt19937 rng(44);for(auto& x:p0)for(double& y:x)y=std::generate_canonical<double,53>(rng);
    std::vector<float> ref(N*notes*2);
    D16 ratios,logs;F16 weights,stereo;
    auto read=[&](float scan){return shape==30?custom->frameRead(scan):bank->frameRead(shape,scan);};
    auto scan=[&](int j){return scanType==0?.41f:float(.5+.43*std::sin(j*2*pi*17/(rate*4.)));};
    for(int mode:{0,1,1,0}){
      auto phase=p0;std::vector<float> pcm(ref.size());uint64_t h=0,m=0,b=0;
      auto begin=std::chrono::steady_clock::now();
      for(int n=0;n<N;n+=256){
        std::array<Cache,256> cache;
        if(mode)for(int age=0;age<256;++age){float s=scan(n+age);cache[age]={read(s),s};++b;}
        for(int k=0;k<notes;++k)for(int a=0;a<256;++a){
          int age=n+a;float s=scan(age);
          if(scanType==2&&k%3==0)s=std::clamp(s+.002f,0.f,1.f);
          if(scanType==3)s=std::clamp(s+.001f*float(k+1),0.f,1.f);
          infinity::CustomTableQuality::FrameRead f;
          if(mode&&cache[a].scan==s){f=cache[a].read;++h;}else{f=read(s);++m;}
          for(int i=0;i<16;++i){double d=(i-7.5)/7.5*.02*std::sin(age*2*pi*3/(rate*4.));ratios[i]=std::exp2(d);logs[i]=std::log2(ratios[i]);weights[i]=1.f/16;stereo[i]=(i-7.5f)/7.5f;}
          double base=220.*std::exp2(k/12.)/(rate*4.);float mid=.031f,side=-.119f;
          infinity::renderAdjacentTable16(phase[k].data(),ratios.data(),logs.data(),weights.data(),stereo.data(),base,std::log2(base*1024),false,{f.first,f.second,f.blend},.8f,1.f,mid,side);
          size_t q=(size_t(age)*notes+k)*2;pcm[q]=mid;pcm[q+1]=side;
        }
      }
      double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
      if(mode==0){ref=pcm;refPhase=phase;}
      else {
        assert(std::memcmp(ref.data(),pcm.data(),pcm.size()*sizeof(float))==0);
        assert(std::memcmp(refPhase.data(),phase.data(),sizeof(phase))==0);
        assert(h+m==N*notes);comps+=pcm.size();hits+=h;misses+=m;prepared+=b;
      }
      elapsed[mode]+=ms;
      std::cout<<rate<<','<<shape<<','<<scanType<<','<<mode<<','<<ms<<','<<h<<','<<m<<','<<b<<'\n';
    }
 }
 std::cerr<<"components="<<comps<<" hits="<<hits<<" misses="<<misses<<" prepared="<<prepared<<" time "<<elapsed[0]<<" "<<elapsed[1]<<"\n";
}

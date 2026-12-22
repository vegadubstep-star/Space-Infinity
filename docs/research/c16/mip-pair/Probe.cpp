#include "AdjacentTable16.h"
#include "MipPair16.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <numeric>
using namespace infinity;
struct Data {
 alignas(32) std::array<double,16> p{},ratios{},logs{};
 std::array<float,16>w{},s{};
 std::array<float,18*512> raw{};
 std::array<float,18*paddedStride> padded{};
 std::array<float,18*pairStride> pairs{};
 double lo,hi;
 Data(){
  std::mt19937 rng(612);std::uniform_real_distribution<double> u(0,1);
  for(int i=0;i<16;++i){p[i]=u(rng);logs[i]=.063*(u(rng)-.5);ratios[i]=std::exp2(logs[i]);w[i]=float(.01+u(rng));s[i]=float(2*u(rng)-1);}
  lo=*std::min_element(logs.begin(),logs.end());hi=*std::max_element(logs.begin(),logs.end());
  for(int m=0;m<18;++m)for(int i=0;i<512;++i){double v=0;for(int h=1;h<=std::max(1,64>>(m%9));++h)v+=std::sin(6.28318530718*h*i/512.+m*.07)/h;raw[m*512+i]=float(v*.4);}
  for(int m=0;m<18;++m)for(int i=0;i<paddedStride;++i){
   padded[m*paddedStride+i]=raw[m*512+(i&511)];
   pairs[m*pairStride+2*i]=raw[m*512+(i&511)];
   pairs[m*pairStride+2*i+1]=raw[(m%9==8?m:m+1)*512+(i&511)];
  }
 }
 void render(int opt,double* phases,double rate,double lod,bool top,float mix,float level,float width,float& m,float& side){
  if(opt==1){PairFrameRead fp{padded.data(),padded.data()+9*paddedStride,mix};renderPadded16(phases,ratios.data(),logs.data(),w.data(),s.data(),rate,lod,top,fp,level,width,m,side);}
  else if(opt==2){PairFrameRead fp{pairs.data(),pairs.data()+9*pairStride,mix};renderMipPair16(phases,ratios.data(),logs.data(),w.data(),s.data(),rate,lod,top,fp,level,width,m,side);}
  else {BuiltinFrameRead fp{raw.data(),raw.data()+9*512,mix};renderAdjacentTable16(phases,ratios.data(),logs.data(),w.data(),s.data(),rate,lod,top,fp,level,width,m,side);}
 }
};
static volatile float sink;
struct Result{double mean,p50,p95,p99,p999,max;uint64_t hits,total;};
int main(){
 if(!__builtin_cpu_supports("avx2"))return 0;Data d;
 std::mt19937_64 rng(123456);std::uniform_real_distribution<double> u(0,1);
 uint64_t common=0,edge=0;
 for(int k=0;k<1000000;++k){
  for(int i=0;i<16;++i){d.logs[i]=.2*(u(rng)-.5);d.ratios[i]=std::exp2(d.logs[i]);}
  d.lo=*std::min_element(d.logs.begin(),d.logs.end());d.hi=*std::max_element(d.logs.begin(),d.logs.end());
  bool top=k%4==0;double rate=top?.00001+.00075*u(rng):.0001+.42*u(rng);
  double lod=std::log2(rate*1024.);
  if(k%10==0)lod=double(k%9)-d.lo; // exact boundary incl clamped and zero blend.
  if(k%10==1)lod=double(k%9)-d.hi;
  const bool actualTop=top||float(lod+d.hi)<=0.f;
  if(!actualTop&&int(std::clamp(float(lod+d.lo),0.f,8.f))==int(std::clamp(float(lod+d.hi),0.f,8.f)))++common;
  else ++edge;
  alignas(32) double a[16],b[16],c[16];for(int i=0;i<16;++i)a[i]=b[i]=c[i]=i==k%16?.9999999:u(rng);
  const float mix=k%3?float(u(rng)):0.f,lev=float(.01+u(rng)),width=float(.01+.98*u(rng));
  float m=.1f,s=-.2f,n=m,t=s,o=m,p=s;
  d.render(false,a,rate,lod,actualTop,mix,lev,width,m,s);
  d.render(1,b,rate,lod,actualTop,mix,lev,width,n,t);
  d.render(2,c,rate,lod,actualTop,mix,lev,width,o,p);
  if(memcmp(a,b,sizeof(a))||memcmp(a,c,sizeof(a))||m!=n||s!=t||m!=o||s!=p){printf("FAIL %d lod=%g lo=%g hi=%g\n",k,lod,d.lo,d.hi);return 1;}
 }
 printf("1000000 exact note stacks and 16000000 actual phase taps, common %llu fallback %llu\n",(unsigned long long)common,(unsigned long long)edge);
 d=Data{};
 printf("voices,base_rate,frame_mix,motion,rep,mode,mean,p50,p95,p99,p999,max,common_frames,total_frames\n");
 for(int voices:{8,24})for(double rate:{.0003,.0012,.003,.015,.08})for(float mix:{0.f,.37f})for(bool moving:{false,true}){
  auto run=[&](int mode){
   alignas(32) std::array<std::array<double,16>,24> phases;
   double base[24],staticLod[24];
   for(int n=0;n<voices;++n){phases[n]=d.p;for(int i=0;i<16;++i)phases[n][i]=std::fmod(phases[n][i]+n*.127,1.);
     base[n]=rate*(1+.020*n);staticLod[n]=std::log2(1024*base[n]);}
   std::vector<double> times;times.reserve(120);uint64_t hits=0,total=0;
   for(int b=0;b<120;++b){
    auto start=std::chrono::steady_clock::now();
    for(int k=0;k<512;++k){float m=0,s=0;for(int n=0;n<voices;++n){
      const double r=base[n]*(moving?1.+.0001*((b*512+k)%219):1.);
      const double lod=moving?std::log2(1024*r):staticLod[n];
      d.render(mode,phases[n].data(),r,lod,lod+d.hi<0,mix,.4,.9,m,s);
     }sink=m+s;}
    times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
   }
   // Count selection coverage outside timed sections; no probe distortion.
   for(int k=0;k<120*512;++k)for(int n=0;n<voices;++n){
    const double r=base[n]*(moving?1.+.0001*(k%219):1.);
    const double lod=moving?std::log2(1024*r):staticLod[n];
    if(lod+d.hi>=0&&int(std::clamp(float(lod+d.lo),0.f,8.f))==int(std::clamp(float(lod+d.hi),0.f,8.f)))++hits;++total;
   }
   const double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();std::sort(times.begin(),times.end());
   return Result{mean,times[59],times[113],times[118],times[119],times.back(),hits,total};
  };
  for(int rep=0;rep<2;++rep)for(int mode:{0,1,2,2,1,0}){
   auto t=run(mode);
   printf("%d,%.4f,%.2f,%d,%d,%d,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%llu,%llu\n",voices,rate,mix,moving,rep,mode,t.mean,t.p50,t.p95,t.p99,t.p999,t.max,(unsigned long long)t.hits,(unsigned long long)t.total);fflush(stdout);
  }
 }
}

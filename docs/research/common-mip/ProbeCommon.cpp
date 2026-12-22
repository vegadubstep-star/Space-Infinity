#include "PackedTable16.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <numeric>
namespace infinity{
void renderCommonMip16(double*,const double*,const double*,const float*,const float*,double,double,int,float,float,const PackedFrameRead&,float,float,float&,float&) noexcept;
}
using namespace infinity;
struct Data {
 alignas(32) std::array<double,16> p{},ratios{},logs{};
 std::array<float,16>w{},s{};
 std::array<uint64_t,18*512> packed{};
 double lo,hi;
 Data(){
  std::mt19937 rng(612);std::uniform_real_distribution<double> u(0,1);
  for(int i=0;i<16;++i){p[i]=u(rng);logs[i]=.063*(u(rng)-.5);ratios[i]=std::exp2(logs[i]);w[i]=float(.01+u(rng));s[i]=float(2*u(rng)-1);}
  lo=*std::min_element(logs.begin(),logs.end());hi=*std::max_element(logs.begin(),logs.end());
  std::array<float,18*512> raw{};
  for(int m=0;m<18;++m)for(int i=0;i<512;++i){double v=0;for(int h=1;h<=std::max(1,64>>(m%9));++h)v+=std::sin(6.28318530718*h*i/512.+m*.07)/h;raw[m*512+i]=float(v*.4);}
  for(int m=0;m<18;++m)for(int i=0;i<512;++i){float a=raw[m*512+i],d=raw[m*512+((i+1)&511)]-a;uint32_t first,delta;std::memcpy(&first,&a,4);std::memcpy(&delta,&d,4);packed[m*512+i]=uint64_t(first)|(uint64_t(delta)<<32);}
 }
 void render(bool opt,double* phases,double rate,double lod,bool top,float mix,float level,float width,float& m,float& side){
  PackedFrameRead fp{packed.data(),packed.data()+9*512,mix};
  if(opt&&!top){
   const float low=std::clamp(float(lod+lo),0.f,8.f),high=std::clamp(float(lod+hi),0.f,8.f);
   const int mip=int(low);
   if(mip==int(high)){renderCommonMip16(phases,ratios.data(),logs.data(),w.data(),s.data(),rate,lod,mip,low,high,fp,level,width,m,side);return;}
  }
  renderPackedTable16Scalar(phases,ratios.data(),logs.data(),w.data(),s.data(),rate,lod,top,fp,level,width,m,side);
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
  alignas(32) double a[16],b[16];for(int i=0;i<16;++i)a[i]=b[i]=i==k%16?.9999999:u(rng);
  const float mix=k%3?float(u(rng)):0.f,lev=float(.01+u(rng)),width=float(.01+.98*u(rng));
  float m=.1f,s=-.2f,n=m,t=s;
  d.render(false,a,rate,lod,actualTop,mix,lev,width,m,s);
  d.render(true,b,rate,lod,actualTop,mix,lev,width,n,t);
  if(memcmp(a,b,sizeof(a))||m!=n||s!=t){printf("FAIL %d lod=%g lo=%g hi=%g\n",k,lod,d.lo,d.hi);return 1;}
 }
 printf("1000000 exact note stacks and 16000000 actual phase taps, common %llu fallback %llu\n",(unsigned long long)common,(unsigned long long)edge);
 d=Data{};
 printf("voices,base_rate,frame_mix,motion,rep,mode,mean,p50,p95,p99,p999,max,common_frames,total_frames\n");
 for(int voices:{8,24})for(double rate:{.0003,.0012,.003,.015,.08})for(float mix:{0.f,.37f})for(bool moving:{false,true}){
  auto run=[&](bool mode){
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
  for(int rep=0;rep<2;++rep)for(bool mode:{false,true,true,false}){
   auto t=run(mode);
   printf("%d,%.4f,%.2f,%d,%d,%d,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%llu,%llu\n",voices,rate,mix,moving,rep,mode,t.mean,t.p50,t.p95,t.p99,t.p999,t.max,(unsigned long long)t.hits,(unsigned long long)t.total);fflush(stdout);
  }
 }
}

#include "PackedScalarTableRead18.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <random>
#include <vector>
using namespace infinity;
using namespace infinity::c18;
static volatile float sink;
// Noninline wrapper simulates fixed instantiation from production render;
// local compiler not a substitute for native Clang parity.
template<class Frame> __attribute__((noinline)) void invoke(double* p,const double* rates,const double* logs,const float* w,const float* s,int count,double rate,double lod,bool top,const Frame& f,float level,float width,float& m,float& side) {
 scalarStack(p,rates,logs,w,s,count,rate,lod,top,f,level,width,m,side);
}
struct Fixture {
 alignas(64) std::array<float,9*512> samples[2];
 PackedBuiltinFrame packed[2];
 std::array<double,16> ratios,logs;
 std::array<float,16> weights,stereo;
 Fixture(){
  for(int i=0;i<16;++i){double q=2.*i/15-1;ratios[i]=std::exp2(.08*q);logs[i]=std::log2(ratios[i]);weights[i]=i==7||i==8?.3275f:.345f/14;stereo[i]=float(q);}
  for(int f=0;f<2;++f){
   for(int m=0;m<9;++m)for(int i=0;i<512;++i){double a=0;for(int h=1;h<=std::max(1,64>>m);++h)a+=std::sin(.0174532925199433*h*i*360/512+.14*f)/h;samples[f][m*512+i]=float(.44*a);}
   packed[f].prepare(samples[f].data());
  }
 }
 BuiltinFrameRead plain(float mix)const{return {samples[0].data(),samples[1].data(),mix};}
 PackedFrameRead pack(float mix)const{return {packed,packed+1,mix};}
};
void check(bool ok){if(!ok)std::abort();}
static bool eq(float a,float b){return std::memcmp(&a,&b,sizeof(a))==0;}
void parity(){
 Fixture f;std::mt19937_64 gen(412);uint64_t calls=0,taps=0,errors=0,phaseErrors=0;
 auto uni=[&]{return std::generate_canonical<double,53>(gen);};
 for(int count:{1,4,7,8,12,16})for(float mix:{0.f,.37f,1.f})for(bool top:{false,true})for(int k=0;k<30000;++k){
  std::array<double,16> a,b;for(auto& v:a)v=uni();b=a;
  const double rate=top?.00005+uni()*.00075:.0001+uni()*.53;
  const double lod=std::log2(rate*1024);
  float m0=float(uni()*.15),m1=m0,s0=-m0,s1=s0;
  float level=k%13?float(uni()*.2):0.f,width=k%11?float(uni()):0.f;
  invoke(a.data(),f.ratios.data(),f.logs.data(),f.weights.data(),f.stereo.data(),count,rate,lod,top,f.plain(mix),level,width,m0,s0);
  invoke(b.data(),f.ratios.data(),f.logs.data(),f.weights.data(),f.stereo.data(),count,rate,lod,top,f.pack(mix),level,width,m1,s1);
  if(!eq(m0,m1)||!eq(s0,s1))++errors;
  if(a!=b)++phaseErrors;
  ++calls;taps+=count;
 }
 // Sequential phase updates avoid a false pass from independent random starting phases.
 for(int count:{8,16})for(float mix:{0.f,.37f})for(double base:{.0005,.002,.01,.2}){
  std::array<double,16> a,b;for(auto& v:a)v=uni();b=a;
  for(int k=0;k<8192;++k){double rate=base*(1+.03*std::sin(.0007*k));double lod=std::log2(rate*1024);bool top=lod<-0.1;
   float m0=.013f,m1=m0,s0=-.004f,s1=s0;
   invoke(a.data(),f.ratios.data(),f.logs.data(),f.weights.data(),f.stereo.data(),count,rate,lod,top,f.plain(mix),.17f,.91f,m0,s0);
   invoke(b.data(),f.ratios.data(),f.logs.data(),f.weights.data(),f.stereo.data(),count,rate,lod,top,f.pack(mix),.17f,.91f,m1,s1);
   if(!eq(m0,m1)||!eq(s0,s1))++errors;
   if(a!=b)++phaseErrors;
   ++calls;taps+=count;
  }
 }
 std::printf("parity,calls=%llu,taps=%llu,mix_errors=%llu,phase_errors=%llu\n",(unsigned long long)calls,(unsigned long long)taps,(unsigned long long)errors,(unsigned long long)phaseErrors);
 std::fflush(stdout);check(errors==0&&phaseErrors==0);
}
struct Timing {double mean,p50,p95,p99,p999,max;};
template<class Frame> Timing timeRun(const Fixture& fixture,const Frame& f,int notes,double base,bool motion){
 std::array<std::array<double,16>,24> phases{};
 for(int n=0;n<24;++n)for(int t=0;t<16;++t)phases[n][t]=std::fmod(.17*n+.219*t+.083,1.);
 std::array<double,24> rates{},lods{};for(int n=0;n<notes;++n){rates[n]=base*std::exp2(n/12.);lods[n]=std::log2(rates[n]*1024);}
 std::vector<double> times;times.reserve(128);
 float last=0;
 for(int block=0;block<128;++block){
  auto start=std::chrono::steady_clock::now();
  for(int i=0;i<512;++i){
   for(int n=0;n<notes;++n){
    const double rate=motion?rates[n]*(1.+.00001*(i%127)):rates[n];
    const double lod=motion?std::log2(rate*1024):lods[n];
    const bool top=lod<-0.1;
    float m=.017f,s=-.007f;
    invoke(phases[n].data(),fixture.ratios.data(),fixture.logs.data(),fixture.weights.data(),fixture.stereo.data(),16,rate,lod,top,f,.15f,.91f,m,s);
    last=m+s;
   }
  }
  times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());sink=last;
 }
 const double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();
 std::sort(times.begin(),times.end());return {mean,times[63],times[121],times[126],times[127],times.back()};
}
int main(int argc,char**){
 parity();if(argc>1)return 0;
 Fixture f;
 std::puts("notes,base_rate,frame_mix,motion,rep,mode,mean_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms");
 for(int n:{8,24})for(double base:{.0005,.002,.01})for(float mix:{0.f,.37f})for(bool motion:{false,true})for(int rep=0;rep<2;++rep)
 for(bool packed:{false,true,true,false}){
  auto t=packed?timeRun(f,f.pack(mix),n,base,motion):timeRun(f,f.plain(mix),n,base,motion);
  std::printf("%d,%.6g,%.2f,%d,%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",n,base,mix,motion,rep,packed,t.mean,t.p50,t.p95,t.p99,t.p999,t.max);std::fflush(stdout);
 }
}

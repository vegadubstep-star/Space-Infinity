#include "AggregateBank.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
using warpstudy::AggregateBank;
constexpr int notes=24,oscs=2,frames=2560,block=128;
struct Input { double rate,detune; float amount,gain,width; };
struct Output {float m=0,s=0;};
static Input input[frames][notes][oscs];
static Output out[frames][notes][oscs],ref[frames][notes][oscs];
static double phase[notes][oscs][16],expected[notes][oscs][16],ratios[16],spreads[16];
static float weights[16],stereo[16];
using Clock=std::chrono::steady_clock;
void prepare(AggregateBank&bank,bool count){
 bank.prepare(true,true,count);bank.direct=true;
 for(int o=0;o<oscs;++o)bank.configureGeometry(o,16,weights,stereo);
 for(int n=0;n<notes;++n)for(int o=0;o<oscs;++o)for(int i=0;i<16;++i)
   phase[n][o][i]=std::fmod(.173*i+.021*n+.021*o,1.);
}
void build(int rate,bool moving,bool high){
 for(int f=0;f<frames;++f)for(int n=0;n<notes;++n)for(int o=0;o<oscs;++o){
  const double hz=(high?880.:110.)*std::pow(2.,double(n%12)/12.);
  const double detune=moving?.03+.015*std::sin(f*.007+n):.03;
  const float amount=moving?float(.5+.48*std::sin(f*.011+n*.3+o)):.72f;
  input[f][n][o]={hz/rate,detune,amount,.8f,.9f};
 }
}
std::vector<double> render(AggregateBank&bank,int tile){
 std::vector<double> durations;durations.reserve(frames/block);
 for(int start=0;start<frames;start+=block){
  auto t0=Clock::now();
  if(tile==1){
   for(int f=start;f<start+block;++f){
    bank.frame=f+1;
    for(int n=0;n<notes;++n)for(int o=0;o<oscs;++o){
      auto& x=input[f][n][o];Output y{};
      bank.render(n,o,1,phase[n][o],ratios,spreads,x.rate,x.detune,2+o,x.amount,x.gain,x.width,y.m,y.s);
      out[f][n][o]=y;
    }
   }
  }else{
   for(int begin=start;begin<start+block;begin+=tile)for(int n=0;n<notes;++n)for(int o=0;o<oscs;++o)
    for(int f=begin;f<std::min(begin+tile,start+block);++f){
     bank.frame=f+1;
     auto& x=input[f][n][o];Output y{};
     bank.render(n,o,1,phase[n][o],ratios,spreads,x.rate,x.detune,2+o,x.amount,x.gain,x.width,y.m,y.s);
     out[f][n][o]=y;
    }
  }
  durations.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t0).count());
 }
 return durations;
}
double med(std::vector<double> v){std::sort(v.begin(),v.end());return (v[(v.size()-1)/2]+v[v.size()/2])*.5;}
int main(){
 for(int i=0;i<16;++i){ratios[i]=1+.006*(i-7);spreads[i]=(i-7.)/8.;weights[i]=.03f+.003f*i;stereo[i]=float(spreads[i]*.9);}
 auto bank=std::make_unique<AggregateBank>();
 std::printf("rate,moving,high,tile,records,events,baseline_median_ms,candidate_median_ms,baseline_max_ms,candidate_max_ms,percent_change\n");
 for(int rate:{48000,96000})for(bool moving:{false,true})for(bool high:{false,true}){
  build(rate,moving,high);prepare(*bank,true);render(*bank,1);
  std::memcpy(ref,out,sizeof out);std::memcpy(expected,phase,sizeof phase);
  const auto wraps=bank->wraps,splits=bank->splits,backwards=bank->backwards,checks=bank->phaseChecks,calls=bank->calls,starts=bank->starts,startup=bank->startup;
  for(int tile:{2,4,8,16,32,64,128}){
   prepare(*bank,true);render(*bank,tile);
   assert(std::memcmp(out,ref,sizeof out)==0&&std::memcmp(phase,expected,sizeof phase)==0);
   assert(bank->wraps==wraps&&bank->splits==splits&&bank->backwards==backwards&&bank->phaseChecks==checks&&bank->calls==calls&&bank->starts==starts&&bank->startup==startup);
   std::vector<double>a,b;
   for(int rep=0;rep<6;++rep){
     auto run=[&](int t,std::vector<double>&v){prepare(*bank,false);auto ds=render(*bank,t);v.insert(v.end(),ds.begin()+2,ds.end());assert(std::memcmp(out,ref,sizeof out)==0&&std::memcmp(phase,expected,sizeof phase)==0);};
     if(rep&1){run(tile,b);run(1,a);}else{run(1,a);run(tile,b);}
   }
   std::printf("%d,%d,%d,%d,%d,%llu,%.6f,%.6f,%.6f,%.6f,%.3f\n",rate,moving,high,tile,frames*notes*oscs,(unsigned long long)(wraps[0]+wraps[1]+splits[0]+splits[1]),med(a),med(b),*std::max_element(a.begin(),a.end()),*std::max_element(b.begin(),b.end()),100*(med(b)/med(a)-1));
   std::fflush(stdout);
  }
 }
}

#include "PreviousSampleFidelity.h"
#include "SampleFidelity.h"
#include <chrono>
#include <iostream>
#include <random>
#include <vector>
#include <cstring>
using Baseline=infinity::sampleread_baseline::FidelityReader;
using Candidate=infinity::sampleread::FidelityReader;
using Clock=std::chrono::steady_clock;
volatile float guard=0;
int main(int argc,char**){
 Baseline::prepare();Candidate::prepare();
 std::mt19937_64 rng(89228);
 std::uniform_real_distribution<float> noise(-1.f,1.f);
 std::uniform_real_distribution<double> unit(0.,1.);
 std::vector<float> l(96000),r(96000);
 for(size_t i=0;i<l.size();i++){l[i]=noise(rng);r[i]=noise(rng);}
 for(int i=0;i<1000000;i++){
  int start=int(rng()%960),end=start+int(rng()%95000);
  double p=start+(end-start)*unit(rng),step=i%3==0?.25+unit(rng)*.75:1.+unit(rng)*15.;
  if(i%5==0)p=start+(i%2?unit(rng)*8:-unit(rng)*8);
  if(i%13==0)p=end+(i%2?unit(rng)*8:-unit(rng)*8);
  if(i%17==0)p=std::floor(p);
  if(i%11==0)step=-step;
  bool periodic=i%2,mono=i%3==0;
  const auto a=Baseline::stereo(l.data(),mono?l.data():r.data(),start,end,p,step,periodic);
  const auto b=Candidate::stereo(l.data(),mono?l.data():r.data(),start,end,p,step,periodic);
  if(std::memcmp(a.data(),b.data(),sizeof(a))){std::cerr<<"difference "<<i<<" "<<a[0]<<" "<<b[0]<<" "<<a[1]<<" "<<b[1]<<"\n";return 1;}
 }
 std::cout<<"1M exact mono/stereo, forward/reverse, periodic/clamped interior/edge\n";
 std::cout<<"step,channels,region,rep,base_ns,simd_ns,improvement_pct\n";
 if(argc>1)for(double step:{.25,.87,1.4,2.5,5.0})for(bool mono:{true,false})for(bool edge:{false,true})for(int rep=0;rep<3;rep++){
  auto measure=[&](bool simd){
   constexpr int frames=1600000;
   float acc=0;double p=edge?4.123:50.123;
   const auto before=Clock::now();
   for(int i=0;i<frames;i++){
    p+=step;if(edge){if(p>=8.)p-=6.;}else if(p>95000)p-=94000;
    auto x=simd?Candidate::stereo(l.data(),mono?l.data():r.data(),0,95999,p,step,true):Baseline::stereo(l.data(),mono?l.data():r.data(),0,95999,p,step,true);
    acc+=x[0]+x[1];
   }
   guard=acc;return std::chrono::duration<double,std::nano>(Clock::now()-before).count()/frames;
  };
  double a,b;if(rep%2){b=measure(true);a=measure(false);}else{a=measure(false);b=measure(true);}
  std::cout<<step<<","<<(mono?1:2)<<","<<(edge?"edge":"interior")<<","<<rep<<","<<a<<","<<b<<","<<100*(a-b)/a<<"\n";
 }
}

#include "AggregateBank.h"
#include <cassert>
#include <chrono>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cmath>
using warpstudy::AggregateBank;
constexpr int N=24,O=2,F=2600;
struct Input{double rate,detune;float amount,gain,width;uint64_t age;};
std::vector<Input> ins;
double ratios[16],spreads[16];float weights[16],stereo[16];
void configure(AggregateBank& b,bool direct,bool count){
 b.prepare(true,true,count);b.direct=direct;for(int o=0;o<2;++o)b.configureGeometry(o,16,weights,stereo);
}
void build(int rate,bool moving,bool hostile){
 ins.clear();
 for(int f=0;f<F;++f)for(int s=0;s<N;++s)for(int o=0;o<O;++o){
   const double hz=220+36*s+12*o;
   double r=hz/rate*(hostile?1+15*(.5+.5*std::sin(f*.051)):1);
   float a=moving?float(.5+.49*std::sin(f*(hostile?.41:.011)+s*.3+o)):.72f;
   ins.push_back({r,.03+(moving?.015*std::sin(f*.007+s):0),a,.8f,.9f,uint64_t(1+(f+s*7)/250)});
 }
}
struct Result{float m,s;double ph[16];};
double run(AggregateBank& b, std::vector<Result>* out){
 double phases[N][O][16]{};uint64_t ages[N][O]{};
 volatile float guard=0;size_t i=0;
 const auto start=std::chrono::steady_clock::now();
 for(int f=0;f<F;++f){b.advance();
  for(int s=0;s<N;++s)for(int o=0;o<O;++o){
   const auto x=ins[i];auto* ph=phases[s][o];
   if(ages[s][o]!=x.age){for(int k=0;k<16;++k)ph[k]=std::fmod(.173*k+.021*s+.004*x.age,1.);ages[s][o]=x.age;}
   float m=0,z=0;
   b.render(s,o,x.age,ph,ratios,spreads,x.rate,x.detune,2+o,x.amount,x.gain,x.width,m,z);
   if(out){auto& r=(*out)[i];r.m=m;r.s=z;std::copy_n(ph,16,r.ph);}
   ++i;guard=guard+m+z;
  }
 }
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(){
 for(int i=0;i<16;++i){ratios[i]=1+.006*(i-7);spreads[i]=(i-7.)/8.;weights[i]=.03f+.003f*i;stereo[i]=float(spreads[i]*.9);}
 auto a=std::make_unique<AggregateBank>(),b=std::make_unique<AggregateBank>();
 std::vector<Result> ra(F*N*O),rb(F*N*O);
 for(int rate:{48000,96000})for(bool moving:{false,true})for(bool hostile:{false,true}){
  build(rate,moving,hostile);
  configure(*a,false,true);configure(*b,true,true);run(*a,&ra);run(*b,&rb);
  assert(std::memcmp(ra.data(),rb.data(),ra.size()*sizeof(Result))==0);
  assert(a->wraps==b->wraps&&a->splits==b->splits&&a->backwards==b->backwards&&a->phaseChecks==b->phaseChecks&&a->calls==b->calls);
  const auto events=a->wraps[0]+a->wraps[1]+a->splits[0]+a->splits[1];
  std::vector<double> x,y;
  for(int rep=0;rep<8;++rep){
   configure(*a,false,false);configure(*b,true,false);
   double aa,bb;if(rep&1){bb=run(*b,nullptr);aa=run(*a,nullptr);}else{aa=run(*a,nullptr);bb=run(*b,nullptr);}
   x.push_back(aa);y.push_back(bb);
  }
  std::sort(x.begin(),x.end());std::sort(y.begin(),y.end());
  printf("%d,%d,%d,%zu,%llu,%.6f,%.6f,%.3f\n",rate,moving,hostile,ra.size(),(unsigned long long)events,(x[3]+x[4])/2,(y[3]+y[4])/2,100*(1-(y[3]+y[4])/(x[3]+x[4])));
 }
}

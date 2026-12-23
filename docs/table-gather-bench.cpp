#include "AdjacentTable16.h"
#include <array>
#include <vector>
#include <algorithm>
#include <random>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstring>
namespace infinity{
void renderTwoGather16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;
void renderPaddedTable16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;
}
using infinity::BuiltinFrameRead;
using Fn=decltype(&infinity::renderAdjacentTable16);
struct alignas(32) Stack{
 double phase[16],rates[16],logs[16],pitch,lod; float weights[16],stereo[16],mix;
 int frame;
};
std::mt19937 rng{20261223};
double rand01(){return double(rng())/4294967296.;}
std::vector<float>bank(4*9*512),padded(4*9*513);
void init(){
 for(int frame=0;frame<4;++frame)for(int mip=0;mip<9;++mip){
  for(int x=0;x<512;++x){
   float v=0; for(int h=1;h<=std::min(64,256>>mip);++h)
    v+=float(std::sin(6.283185307179586*h*x/512.0+frame*.1*h)/(frame<2?h*h:h));
   bank[(frame*9+mip)*512+x]=v;
   padded[(frame*9+mip)*513+x]=v;
  }
  padded[(frame*9+mip)*513+512]=padded[(frame*9+mip)*513];
 }
}
BuiltinFrameRead view(const Stack&s,bool pad){
 auto& b=pad?padded:bank; const int stride=9*(pad?513:512);
 return {b.data()+s.frame*stride,b.data()+(s.frame+1)*stride,s.mix};
}
Stack make(double pitch,float morph,int frame){
 Stack s{};s.pitch=pitch;s.lod=std::log2(pitch*1024);s.mix=morph;s.frame=frame;
 for(int k=0;k<16;++k){
  s.phase[k]=rand01(); s.rates[k]=std::exp2((k-7.5)*0.003f);s.logs[k]=std::log2(s.rates[k]);
  s.weights[k]=float(.4+.6*rand01())*.25f;s.stereo[k]=float((k-7.5)/7.5);
 }
 return s;
}
void invoke(Fn fn,Stack&s,bool pad,float&m,float&side){
 bool top=s.pitch*s.rates[15]*1024<1.;
 fn(s.phase,s.rates,s.logs,s.weights,s.stereo,s.pitch,s.lod,top,view(s,pad),.3f,.9f,m,side);
}
int main(){
 init();
 double peak=0,peaks=0;
 for(int i=0;i<200000;++i){
  auto a=make(std::exp2(-11+rand01()*9.7),i%4==0?0:float(rand01()),i%2*2),b=a,c=a;
  float m=0,s=0,n=0,t=0,o=0,u=0;
  invoke(infinity::renderAdjacentTable16,a,false,m,s);
  invoke(infinity::renderTwoGather16,b,false,n,t);
  invoke(infinity::renderPaddedTable16,c,true,o,u);
  if(memcmp(a.phase,b.phase,sizeof(a.phase))||memcmp(a.phase,c.phase,sizeof(a.phase))){std::cerr<<"phase FAIL\n";return 1;}
  peak=std::max({peak,double(std::abs(m-n)),double(std::abs(m-o))});peaks=std::max({peaks,double(std::abs(s-t)),double(std::abs(s-u))});
 }
 std::cerr<<"200k parity maximum abs mid "<<peak<<" side "<<peaks<<"\n";
 const int notes[]={48,51,55,58,60,63,67,70,50,53,57,60,62,65,69,72,52,55,59,62,64,67,71,74};
 std::cout<<"register,morph,pairs,prior_median_ms,two_median_ms,padded_median_ms,two_gain_pct,padded_gain_pct\n";
 for(int trans:{-12,0,12,24})for(float morph:{0.f,.37f}){
  std::vector<Stack> fixture;for(int m=0;m<24;++m)for(int o=0;o<2;++o)fixture.push_back(make(440.*std::exp2((notes[m]+trans-69.)/12.)/44100,morph,o*2));
  constexpr int frames=2400;
  auto run=[&](Fn fn,bool pad){auto state=fixture;float m=0,s=0;const auto start=std::chrono::steady_clock::now();
   for(int t=0;t<frames;++t)for(auto& v:state)invoke(fn,v,pad,m,s);
   const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
   volatile float sink=m+s; (void)sink;return elapsed;};
  std::vector<double>a,b,c;
  run(infinity::renderAdjacentTable16,false);run(infinity::renderTwoGather16,false);run(infinity::renderPaddedTable16,true);
  for(int i=0;i<8;++i){if(i%2==0){a.push_back(run(infinity::renderAdjacentTable16,false));b.push_back(run(infinity::renderTwoGather16,false));c.push_back(run(infinity::renderPaddedTable16,true));}
  else{c.push_back(run(infinity::renderPaddedTable16,true));b.push_back(run(infinity::renderTwoGather16,false));a.push_back(run(infinity::renderAdjacentTable16,false));}}
  auto med=[](std::vector<double>v){std::sort(v.begin(),v.end());return (v[3]+v[4])*.5;};double x=med(a),y=med(b),z=med(c);
  std::cout<<trans<<","<<morph<<",8,"<<x<<","<<y<<","<<z<<","<<(1-y/x)*100<<","<<(1-z/x)*100<<std::endl;
 }
}

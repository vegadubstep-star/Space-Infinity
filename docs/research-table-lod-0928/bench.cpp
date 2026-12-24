#include "Source/VectorWarp16.h"
#include <array>
#include <algorithm>
#include <vector>
#include <random>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstring>
namespace infinity{
void renderVectorWarp16Table(double*,const double*,const double*,const float*,const float*,double,double,int,float,float,bool,float,float,const WarpedFrameRead&,float,float,float&,float&) noexcept;
}
using namespace infinity;
using F=decltype(&renderVectorWarp16);
struct Stack { std::array<double,16> phase,ratio,spread; std::array<float,16> weight,stereo; };
void init(Stack& s,std::mt19937_64& gen) {
 std::uniform_real_distribution<double> u(0.,1.);
 for(int i=0;i<16;++i) {s.phase[i]=u(gen);s.spread[i]=2.*u(gen)-1.;s.ratio[i]=.88+.23*u(gen);s.weight[i]=.02f+.1f*float(u(gen));s.stereo[i]=2.f*float(u(gen))-1.f;}
}
void render(F f,Stack& s,double rate,double det,int mode,float amt,float mod,bool same,float pa,float pm,const WarpedFrameRead& view,float& mid,float& side){
 f(s.phase.data(),s.ratio.data(),s.spread.data(),s.weight.data(),s.stereo.data(),rate,det,mode,amt,mod,same,pa,pm,view,.7f,.9f,mid,side);
}
int main(){
 if(!__builtin_cpu_supports("avx2")) return 77;
 std::mt19937_64 gen(875123);
 std::uniform_real_distribution<double> u(0.,1.);
 std::vector<float> mip(17*9*512),raw(17*512);
 for(auto& f:mip)f=float(u(gen)*2.-1.);
 for(auto& f:raw)f=float(u(gen)*2.-1.);
 unsigned mismatch=0;float worst=0;
 for(int k=0;k<600000;++k){
  Stack a;init(a,gen);auto b=a;
  auto view=WarpedFrameRead::prepare(mip.data(),raw.data(),0,float(u(gen)));
  auto rate=std::exp2(-17.+15.6*u(gen)); double det=.3*(2.*u(gen)-1.);int mode=k%5;
  float amount=float(u(gen)),mod=float(2.*u(gen)-1.),pa=float(u(gen)),pm=float(2.*u(gen)-1.);
  bool same=(k%11!=0);
  float m=.021f,s=.043f,n=m,t=s;
  render(renderVectorWarp16Guarded,a,rate,det,mode,amount,mod,same,pa,pm,view,m,s);
  render(renderVectorWarp16Table,b,rate,det,mode,amount,mod,same,pa,pm,view,n,t);
  if(a.phase!=b.phase||m!=n||s!=t){++mismatch;worst=std::max({worst,std::abs(m-n),std::abs(s-t)});}
 }
 printf("parity_cases,600000,mismatches,%u,max_error,%.9g\n",mismatch,worst);
 if(mismatch) return 1;
 std::array<Stack,48> seed;for(auto& st:seed)init(st,gen);
 volatile float sink=0;
 auto bench=[&](F fn,int mode,double base,float scan){
  auto stacks=seed;
  float m=0,s=0,pa=.5f,pm=0;
  auto start=std::chrono::steady_clock::now();
  for(int frame=0;frame<2400;++frame){
    float a=.5f+.3f*std::sin(frame*.0027f),mod=.8f*std::sin(frame*.0431f);
    const auto v=WarpedFrameRead::prepare(mip.data(),raw.data(),0,scan);
    for(int i=0;i<48;++i)render(fn,stacks[i],base*(1.+.01*i),.12*std::sin(frame*.0017),mode,a,mod,true,pa,pm,v,m,s);
    pa=a;pm=mod;
  }
  sink=m+s;
  return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 };
 printf("mode,rate,scan,pair,order,guarded_ms,table_ms\n");
 for(int mode=0;mode<=4;++mode)for(double rate:{.0005,.0025,.0125})for(float scan:{0.f,.37f}){
  for(int r=0;r<6;++r){double a,b;if(r%2==0){a=bench(renderVectorWarp16Guarded,mode,rate,scan);b=bench(renderVectorWarp16Table,mode,rate,scan);}else{b=bench(renderVectorWarp16Table,mode,rate,scan);a=bench(renderVectorWarp16Guarded,mode,rate,scan);}
   printf("%d,%.5f,%.2f,%d,%s,%.6f,%.6f\n",mode,rate,scan,r,r%2==0?"AB":"BA",a,b);fflush(stdout);
  }
 }
 return sink==9999;
}


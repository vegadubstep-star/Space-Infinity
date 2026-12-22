#include "SharedCutoffTarget.h"
#include <array>
#include <chrono>
#include <iostream>
#include <random>
using namespace infinity;
#if defined(_MSC_VER)
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
struct IndependentControls {float life=0,amount=0,velocity=0,character=0,spread=0,spreadScale=1;};
NOINLINE float original(float fc,float shared,float lifePhase,float velocity,float calibration,float env,bool upgraded,bool modern,double sr,int mode,const IndependentControls& control,ExactExp2Cache& cache) noexcept{
 float voiceBaseFc=fc;
 float cutoffOctaves=(control.life==0?0.f:control.life*.07f*float(std::sin(lifePhase+calibration*3)+calibration))+shared*2+env*control.amount+(velocity-(modern?1.f:.5f))*control.velocity+(upgraded?calibration*control.character*.09f:0)+calibration*control.spread*control.spreadScale;
 if(mode==6){const float ceiling=std::min(18000.f,float(sr*.4));voiceBaseFc=std::min(fc,ceiling);
  if(cutoffOctaves>0){const float room=std::log2(ceiling/voiceBaseFc);cutoffOctaves=room>0?room*std::tanh(cutoffOctaves/room):0;}}
 return std::clamp(voiceBaseFc*cache.get(cutoffOctaves),20.f,float(sr*.4));
}
template<bool Shared>double bench(int n,int moving,int mode){
 const IndependentControls controls{};std::array<ExactExp2Cache,24> prior{};ExactExp2Cache common;volatile float sink=0;
 auto t=std::chrono::steady_clock::now();for(int i=0;i<250000;++i){
  const float m=moving?float(i%1000)*.001f-.5f:0;
  const float fc=12000.f;float result=0;if constexpr(Shared)result=sharedCutoffTarget(fc,m*2,192000,mode,common);
  for(int v=0;v<n;++v)if constexpr(Shared)sink+=result;else sink+=original(fc,m,.3f,.8f,float(v)*.01f-.5f,1,true,true,192000,mode,controls,prior[v]);
 }return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
}
int main(int argc,char**){
 std::mt19937 g(44432);std::uniform_real_distribution<float> u(0,1);ExactExp2Cache a,b;const IndependentControls controls{};
 for(int i=0;i<2000000;++i){
  const double sr=i%3==0?176400:i%3==1?192000:384000;
  const float fc=20.f+float(sr*.4-20)*u(g),m=i%5==0?0.f:4*u(g)-2;
  const int mode=i%12;
  float x=original(fc,m,u(g),u(g),2*u(g)-1,u(g),i%2,i%3,sr,mode,controls,a);
  float y=sharedCutoffTarget(fc,m*2,sr,mode,b);
  if(x!=y){std::cerr<<"mismatch "<<i<<" "<<x<<" "<<y<<"\n";return 1;}
 }
 std::cout<<"2M exact neutral note-independent cutoff targets (incl acid positive compression and dynamic exponent cache)\n";
 if(argc>1)for(int count:{4,8,24})for(int moving:{0,1})for(int mode:{0,6})for(int r=0;r<3;++r){double x,z;if(r%2){z=bench<true>(count,moving,mode);x=bench<false>(count,moving,mode);}else{x=bench<false>(count,moving,mode);z=bench<true>(count,moving,mode);}std::cout<<count<<","<<moving<<","<<mode<<","<<r<<","<<x<<","<<z<<","<<100*(1-z/x)<<"\n";}
}

#include "WarpedBuiltinStack.h"
#include <array>
#include <iostream>
#include <random>
#include <chrono>
#include <vector>
#include <cstring>
using namespace infinity;
#if defined(_MSC_VER)
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
// Independently reproduce production generic frame reader including raw
// zero-bandwidth path, per-tap frame pointers/log2, original interpolation.
NOINLINE float legacyRead(const float* mip,const float* original,int family,float scan,double phase,double qualityRate) noexcept {
 const float fp=std::clamp(scan,0.f,1.f)*16;const int first=std::min(15,int(fp));const float fm=fp-first;
 const double x=((phase>=0&&phase<1)?phase:phase-std::floor(phase))*512;
 const int index=int(x),i=index&511,j=(i+1)&511;const float f=float(x-index);
 const auto read=[&](const float* t){return t[i]+f*(t[j]-t[i]);};
 if(qualityRate!=0){
  if(std::abs(qualityRate)>=.5)return 0;
  const float lod=std::clamp(float(std::log2(std::max(1.,std::abs(qualityRate)*1024))),0.f,8.f);const int low=int(lod);const float mix=lod-low;
  auto value=[&](int frame){const auto* p=mip+((family*17+frame)*9+low)*512;const float a=read(p);return mix==0.f?a:a+(read(p+512)-a)*mix;};
  const float a=value(first);return fm==0.f?a:a+(value(first+1)-a)*fm;
 }
 const float* p=original+(family*17+first)*512;const float a=read(p);
 return fm==0.f?a:a+(read(p+512)-a)*fm;
}
NOINLINE void reference(double* phases,const double* rates,const double* spreads,const float* weights,
 const float* stereo,int n,double rate,double offset,int mode,float amount,float modulator,
 bool same,float prior,float priorMod,const float* mip,const float* orig,int family,float scan,
 float level,float width,float& raw,float& side) noexcept {
 for(int i=0;i<n;++i){
  const double spread=spreads[i],increment=rate*rates[i]*(1.0+offset*spread);
  auto& p=phases[i];p+=increment;if(p<0||p>=1)p-=std::floor(p);
  const float gain=level*weights[i];if(gain==0||std::abs(increment)>=.5)continue;
  const float tapAmount=std::clamp(amount+float(spread)*0.f,0.f,1.f);
  const float tapFrame=std::clamp(scan+float(spread)*0.f,0.f,1.f);
  double q=std::abs(increment),phase=p;
  if((mode==1||mode==4)&&same){const float a=std::clamp(prior+float(spread)*0.f,0.f,1.f);q=std::abs(increment+1.5*(double(tapAmount)*modulator-double(a)*priorMod));}
  else if(mode==2)q*=1.+tapAmount;else if(mode==3)q*=.5/(.5-.45*tapAmount);
  q=std::min(.499,q);
  if(mode==1||mode==4)phase+=modulator*tapAmount*1.5;
  else if(mode==2){const double t=phase-std::floor(phase);phase=t<.5?t*(1+tapAmount):.5*(1+tapAmount)+(t-.5)*(1-tapAmount);}
  else if(mode==3){const double t=phase-std::floor(phase),split=.5+.45*tapAmount;phase=t<split?.5*t/split:.5+.5*(t-split)/(1-split);}
  const float sample=legacyRead(mip,orig,family,tapFrame,phase,q);raw+=sample*gain;if(width>0)side+=sample*gain*width*stereo[i];
 }
}
struct Fixture {
 std::array<double,16> phase{},rate{},spread{};
 std::array<float,16> weight{},stereo{};
 std::vector<float> mip,raw;
 Fixture():mip(2*17*9*512),raw(2*17*512){
  std::mt19937 gen(34566);std::uniform_real_distribution<float> u(-1,1);
  for(auto& x:mip)x=u(gen);
  for(auto& x:raw)x=u(gen);
  for(int i=0;i<16;++i){phase[i]=.5+.45*u(gen);rate[i]=1.+.03*u(gen);spread[i]=u(gen);weight[i]=.4f+.3f*u(gen);stereo[i]=u(gen);}
 }
};
template<bool Fast> double bench(Fixture& f,int mode,int moving,double pitch,float scan){
 auto phase=f.phase;volatile float sink=0;
 auto start=std::chrono::steady_clock::now();
 float prior=.44f,priorMod=.2f;
 for(int i=0;i<120000;++i){
  float mod=moving?.3f*float(std::sin(i*.017)): priorMod;
  float amount=moving?.4f+.1f*float(std::sin(i*.00073)):.44f;
  float mid=0,side=0;
  if constexpr(Fast){const auto read=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),1,scan);renderWarpedBuiltinStack(phase.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),16,pitch,.001,mode,amount,mod,true,prior,priorMod,read,.2f,.9f,mid,side);}
  else reference(phase.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),16,pitch,.001,mode,amount,mod,true,prior,priorMod,f.mip.data(),f.raw.data(),1,scan,.2f,.9f,mid,side);
  sink+=mid+side;prior=amount;priorMod=mod;
 }
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(int argc,char**){
 Fixture f;std::mt19937 rng(822316);std::uniform_real_distribution<float> u(0,1);
 for(int i=0;i<1000000;++i){
  auto a=f.phase,b=a;int mode=1+i%4,n=2+i%15,family=i%2;
  double rate=i%11==0?0.:i%3==0?(.6*u(rng)-.3):(.006*u(rng)-.003),offset=.04*u(rng)-.02;
  float amount=i%17==0?1.f:u(rng),modulator=2*u(rng)-1,priorAmount=u(rng),priorModulator=2*u(rng)-1;
  bool same=i%7!=0;float scan=i%9==0?0:i%9==1?1:u(rng),level=u(rng),width=i%5?u(rng):0.f;
  if(i%7==0){a[1]=1.7;b=a;}if(i%13==0){a[0]=-2.1;b=a;}
  for(int k=0;k<n;++k)f.weight[k]=(i+k)%31==0?0.f:u(rng);
  float am=.2f,as=-.4f,bm=am,bs=as;
  reference(a.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,mode,amount,modulator,same,priorAmount,priorModulator,f.mip.data(),f.raw.data(),family,scan,level,width,am,as);
  const auto view=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),family,scan);
  renderWarpedBuiltinStack(b.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,mode,amount,modulator,same,priorAmount,priorModulator,view,level,width,bm,bs);
  if(a!=b||am!=bm||as!=bs){std::cerr<<"mismatch "<<i<<" "<<mode<<" "<<am<<" "<<bm<<" "<<as<<" "<<bs<<"\n";return 1;}
 }
 std::cout<<"1M exact warped built-in phase, clean frame/mip/raw interpolation and ordered mix cases\n";
 if(argc>1)for(int mode:{1,2,3,4})for(double pitch:{.0006,.003,.02})for(float scan:{0.f,.43f})for(int moving:{0,1})for(int trial=0;trial<3;++trial){
 double a,b;if(trial%2){b=bench<true>(f,mode,moving,pitch,scan);a=bench<false>(f,mode,moving,pitch,scan);}else{a=bench<false>(f,mode,moving,pitch,scan);b=bench<true>(f,mode,moving,pitch,scan);}
 std::cout<<mode<<","<<pitch<<","<<scan<<","<<moving<<","<<trial<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
 }
}

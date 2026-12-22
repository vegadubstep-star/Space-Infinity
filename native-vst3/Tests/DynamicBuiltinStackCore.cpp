#include "DynamicBuiltinStack.h"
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

NOINLINE void reference(double* phase,const double* rates,const double* spreads,const float* weight,const float* stereo,int count,
 double rate,double offset,const float* mip,const float* orig,int family,float scan,float level,float width,float& raw,float& side) noexcept {
 for(int i=0;i<count;++i){
  const double increment=rate*rates[i]*(1.+offset*spreads[i]);
  auto& p=phase[i];p+=increment;if(p<0||p>=1)p-=std::floor(p);
  const float gain=level*weight[i];if(gain==0||std::abs(increment)>=.5)continue;
  const float frame=std::clamp(scan+float(spreads[i])*0.f,0.f,1.f);
  const float sample=legacyRead(mip,orig,family,frame,p,std::abs(increment));
  raw+=sample*gain;if(width>0)side+=sample*gain*width*stereo[i];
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

template<bool Fast> double bench(Fixture& f,double rate,int scanMove,int offsetMove,int n){
 auto phases=f.phase;volatile float sink=0;
 auto start=std::chrono::steady_clock::now();
 for(int j=0;j<150000;++j){
   const float scan=scanMove?.44f+.35f*float(std::sin(j*.0004)):.43f;
   const double offset=offsetMove?.012*std::sin(j*.00015):.010;
   float mid=.03f,side=-.02f;
   if constexpr(Fast){
     const auto frame=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),1,scan);
     renderDynamicBuiltinStack(phases.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,frame,.2f,.9f,mid,side);
   }else reference(phases.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,f.mip.data(),f.raw.data(),1,scan,.2f,.9f,mid,side);
   sink+=mid+side;
 }
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(int argc,char**){
 Fixture f;std::mt19937 rng(242334);std::uniform_real_distribution<float> u(0,1);
 for(int i=0;i<1000000;++i){
  auto a=f.phase,b=a;const int n=2+i%15,family=i%2;
  const double rate=i%11==0?0.:i%3==0?.8*u(rng)-.4:.006*u(rng)-.003,offset=i%7==0?0.:.04*u(rng)-.02;
  const float scan=i%13==0?0.f:i%13==1?1.f:u(rng),level=u(rng),width=i%5?u(rng):0.f;
  if(i%9==0){a[1]=1.7;b=a;}if(i%13==0){a[0]=-2.1;b=a;}
  for(int k=0;k<n;++k){f.weight[k]=(i+k)%31==0?0.f:u(rng);}
  float am=.2f,as=-.4f,bm=am,bs=as;
  reference(a.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,f.mip.data(),f.raw.data(),family,scan,level,width,am,as);
  const auto view=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),family,scan);
  renderDynamicBuiltinStack(b.data(),f.rate.data(),f.spread.data(),f.weight.data(),f.stereo.data(),n,rate,offset,view,level,width,bm,bs);
  if(a!=b||am!=bm||as!=bs){std::cerr<<"mismatch "<<i<<" "<<am<<" "<<bm<<" "<<as<<" "<<bs<<"\n";return 1;}
 }
 std::cout<<"1M exact clean dynamic built-in table phase/LOD/raw interpolation and tap mix cases\n";
 if(argc>1)for(int n:{4,8,16})for(double rate:{.0006,.003,.02})for(int scanMove:{0,1})for(int offsetMove:{0,1})for(int rep=0;rep<3;++rep){
  double a,b;if(rep%2){b=bench<true>(f,rate,scanMove,offsetMove,n);a=bench<false>(f,rate,scanMove,offsetMove,n);}else{a=bench<false>(f,rate,scanMove,offsetMove,n);b=bench<true>(f,rate,scanMove,offsetMove,n);}
  std::cout<<n<<","<<rate<<","<<scanMove<<","<<offsetMove<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
 }
}

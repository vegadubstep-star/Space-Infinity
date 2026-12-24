#include "VectorWarp16.h"
#include "UnisonSawAvx2.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "DynamicBuiltinStack.h"
#include <array>
#include <iostream>
#include <random>
#include <chrono>
#include <cmath>
#include <limits>
#include <vector>
using namespace infinity;
struct Fixture{
 std::array<double,16> phase{},ratio{},spread{};
 std::array<float,16> weight{},stereo{};
 std::vector<float> mip,raw;
 Fixture():mip(2*17*9*512),raw(2*17*512){std::mt19937 gen(34566);std::uniform_real_distribution<float> u(-1,1);for(auto& x:mip)x=u(gen);for(auto& x:raw)x=u(gen);for(int i=0;i<16;i++){phase[i]=.5+.45*u(gen);ratio[i]=1.+.03*u(gen);spread[i]=u(gen);weight[i]=.4f+.3f*u(gen);stereo[i]=u(gen);}}
};
void scalar(double* p,Fixture& f,double r,double offset,int mode,float amt,float mod,bool prior,float pamt,float pmod,const WarpedFrameRead& frame,float level,float width,float& mid,float& side){
 if(mode==0)renderDynamicBuiltinStack(p,f.ratio.data(),f.spread.data(),f.weight.data(),f.stereo.data(),16,r,offset,frame,level,width,mid,side);
 else renderWarpedBuiltinStack(p,f.ratio.data(),f.spread.data(),f.weight.data(),f.stereo.data(),16,r,offset,mode,amt,mod,prior,pamt,pmod,frame,level,width,mid,side);
}
void simd(double* p,Fixture& f,double r,double offset,int mode,float amt,float mod,bool prior,float pamt,float pmod,const WarpedFrameRead& frame,float level,float width,float& mid,float& side){
 renderVectorWarp16(p,f.ratio.data(),f.spread.data(),f.weight.data(),f.stereo.data(),r,offset,mode,amt,mod,prior,pamt,pmod,frame,level,width,mid,side);
}
int main(int argc,char**){
 if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable: runtime fallback retained\n";return 0;}
 Fixture f;std::mt19937 rng(242334);std::uniform_real_distribution<float> u(0,1);
 for(int i=0;i<1000000;++i){
  auto a=f.phase,b=a,c=a;for(int j=0;j<16;j++){a[j]=b[j]=c[j]=u(rng);f.weight[j]=.01f+.99f*u(rng);}
  const int mode=i%5;const double rate=i%3==0?.2*u(rng)+.000001:.006*u(rng)+.000001,off=.4*u(rng)-.2;
  const float scan=i%13==0?0.f:i%13==1?1.f:u(rng),level=.01f+u(rng),width=.1f+u(rng);
  const float amt=u(rng),mod=2*u(rng)-1,pamt=u(rng),pmod=2*u(rng)-1;
  const auto frame=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),i%2,scan);
  float am=.2f,as=-.4f,bm=am,bs=as,cm=am,cs=as;
  scalar(a.data(),f,rate,off,mode,amt,mod,i%2,pamt,pmod,frame,level,width,am,as);
  simd(b.data(),f,rate,off,mode,amt,mod,i%2,pamt,pmod,frame,level,width,bm,bs);
  renderVectorWarp16Guarded(c.data(),f.ratio.data(),f.spread.data(),f.weight.data(),f.stereo.data(),rate,off,mode,amt,mod,i%2,pamt,pmod,frame,level,width,cm,cs);
  if(c!=b||cm!=bm||cs!=bs){std::cerr<<"guarded warp mismatch "<<i<<" mode "<<mode<<"\n";return 1;}
  if(a!=b||am!=bm||as!=bs){std::cerr<<"diff "<<i<<" mode "<<mode<<" "<<std::hexfloat<<am<<" "<<bm<<" side "<<as<<" "<<bs<<"\n";return 1;}
 }
 // Exact cancellation of one/all q values in a representable FM fixture.
 for(int k=0;k<16;++k)f.ratio[k]=1.;
 for(int mode:{1,4})for(bool mixed:{false,true}){
  for(int i=0;i<16;++i)f.ratio[i]=mixed&&i%3?1.03125:1.;
  auto a=f.phase,b=a;float am=0,as=0,bm=0,bs=0;const auto frame=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),1,.43f);
  scalar(a.data(),f,.1875,0,mode,.5f,0,true,.5f,.25f,frame,.2f,.9f,am,as);
  simd(b.data(),f,.1875,0,mode,.5f,0,true,.5f,.25f,frame,.2f,.9f,bm,bs);
  if(a!=b||am!=bm||as!=bs){std::cerr<<"raw zero mismatch\n";return 1;}}
 std::cout<<"1M exact full 16 dynamic and warped phase/LOD/mix cases + raw zero FM cancellation\n";
 // Compare rounding-midpoint neighbours in the same native compiler/libm.
 for(int i=0;i<250000;++i){
  float x=8.f*u(rng),y=std::nextafter(x,std::numeric_limits<float>::infinity());
  double mid=std::exp2((double(x)+double(y))*.5);
  double q[4]={std::nextafter(mid,0.)/1024.,mid/1024.,
               std::nextafter(mid,std::numeric_limits<double>::infinity())/1024.,
               std::exp2(8.*u(rng))/1024.};
  float out[4];guardedLodTest(q,out);
  for(int j=0;j<4;++j){double v=q[j]*1024.;float expected=v<=1.?0.f:v>=256.?8.f:float(std::log2(v));
   if(out[j]!=expected){std::cerr<<"guarded LOD midpoint mismatch "<<i<<" lane "<<j<<"\n";return 1;}}
 }
 std::cout<<"1M guarded full-stack exact matches and 1M midpoint/adjacent LOD samples\n";
 f=Fixture{};
 if(argc>1)for(int mode:{0,1,2,3})for(double rate:{.0006,.003,.02})for(float scan:{0.f,.43f})for(bool fastmove:{false,true})for(int rep=0;rep<3;++rep){
  const auto frame=WarpedFrameRead::prepare(f.mip.data(),f.raw.data(),1,scan);
  auto bench=[&](bool fast){
   auto p=f.phase;volatile float guard=0;float prior=0;auto t=std::chrono::steady_clock::now();
   for(int j=0;j<180000;++j){float mid=.03f,side=-.02f;float m=.8f*float(std::sin(j*(fastmove?.02:.00015)));
     if(fast)simd(p.data(),f,rate,.01,mode,.7f,m,true,.7f,prior,frame,.2f,.9f,mid,side);
     else scalar(p.data(),f,rate,.01,mode,.7f,m,true,.7f,prior,frame,.2f,.9f,mid,side);
     prior=m;guard+=mid+side;
   }
   return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/180000;
  };
  double a,b;if(rep%2){b=bench(true);a=bench(false);}else{a=bench(false);b=bench(true);}
  std::cout<<mode<<","<<rate<<","<<scan<<","<<fastmove<<","<<rep<<","<<a<<","<<b<<","<<100*(a-b)/a<<"\n";
 }
}

#else
#include <iostream>
int main(){std::cout<<"Non-x64 slice; original scalar warp retained\n";return 0;}
#endif


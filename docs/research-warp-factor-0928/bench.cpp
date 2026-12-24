#include "CleanWarpSaw.h"
#include "VectorWarp16.h"
#include <chrono>
#include <vector>
#include <algorithm>
#include <random>
#include <cstdio>
#include <array>
using clockt=std::chrono::steady_clock;
volatile float sink=0;
int main(){
  const auto& t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);
  constexpr int voices=48,frames=2400,N=16;
  std::vector<float> mip(17*9*512),raw(17*512);
  // Synthetic immutable analytic saw bank, not samples from a musical work.
  for(int frame=0;frame<17;frame++)for(int l=0;l<9;l++)for(int p=0;p<512;p++){
    double z=0;
    for(int k=1;k<=std::max(1,256>>l);k++)z-=2*std::sin(2*3.141592653589793*k*p/512)/(3.141592653589793*k);
    mip[(frame*9+l)*512+p]=float(z); if(l==0)raw[frame*512+p]=float(2.*p/512-1);
  }
  const auto reader=infinity::WarpedFrameRead::prepare(mip.data(),raw.data(),0,0.f);
  std::array<double,N> rates{},spreads{};std::array<float,N> w{},st{};
  for(int i=0;i<N;i++){spreads[i]=(i-7.5)/7.5;rates[i]=std::exp2(spreads[i]*.4/12);w[i]=1.f/16;st[i]=float(spreads[i]);}
  std::puts("mode,transpose,repeat,vector_legacy_ms,analytic_scalar_ms");
  for(int mode:{2,3})for(int transpose:{-12,0,12,24}){
    auto go=[&](bool analytic){
      double ph[voices][N];double fr[voices];for(int v=0;v<voices;v++){fr[v]=440*std::exp2((v%12-6+transpose)/12.)/48000;for(int i=0;i<N;i++)ph[v][i]=std::fmod(.073*i+.017*v,1.);}
      float s=0.f,side=0.f;const auto shape=warpstudy::Shape::prepare(mode,.75);
      const auto begin=clockt::now();
      for(int f=0;f<frames;++f)for(int v=0;v<voices;++v){
        if(analytic){
          for(int i=0;i<N;i++){
            const auto inc=fr[v]*rates[i];auto& p=ph[v][i]; p+=inc;if(p>=1)p-=1;
            const float a=shape.at(ramp,t,p,inc);s+=a*w[i];side+=a*w[i]*.8f*st[i];
          }
        }else infinity::renderVectorWarp16Guarded(ph[v],rates.data(),spreads.data(),w.data(),st.data(),fr[v],0.,mode,.75f,0.f,true,.75f,0.f,reader,1.f,.8f,s,side);
      }
      sink=s+side;return std::chrono::duration<double,std::milli>(clockt::now()-begin).count();
    };
    go(false);go(true);
    for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}std::printf("%d,%d,%d,%.6f,%.6f\n",mode,transpose,k,a,b);std::fflush(stdout);}
  }
}

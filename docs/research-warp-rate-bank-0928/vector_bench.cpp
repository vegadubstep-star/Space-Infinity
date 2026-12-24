#include "WarpVector.h"
#include "VectorWarp16.h"
#include <cstdio>
#include <chrono>
#include <random>
using clockt=std::chrono::steady_clock;
volatile float sink=0;
int main(){
 const auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);
 warpvector::Table bank(t,ramp);
 std::mt19937_64 rng(6189);std::uniform_real_distribution<double> u(0,1);
 double delta=0,err=0,power=0;
 for(int i=0;i<250000;++i){
  alignas(32) double p[4],step[4];for(int j=0;j<4;++j){p[j]=u(rng);step[j]=std::exp2(-14+12.99*u(rng));}
  int m=i%2+2;double a=u(rng);auto sh=warpstudy::Shape::prepare(m,a);
  alignas(16)float y[4];_mm_store_ps(y,warpvector::wave4(bank,sh,_mm256_load_pd(p),_mm256_load_pd(step)));
  for(int j=0;j<4;++j){float x=sh.at(ramp,t,p[j],step[j]);delta=std::max(delta,std::abs(double(y[j]-x)));err+=(y[j]-x)*(y[j]-x);power+=x*x;}
 }
 fprintf(stderr,"million random max %.9g relative %.4fdB\n",delta,10*log10(err/power));
 constexpr int V=48,F=2400,N=16;std::vector<float> mip(17*9*512),raw(17*512);
 for(int frame=0;frame<17;frame++)for(int l=0;l<9;l++)for(int p=0;p<512;p++){
    double z=0;for(int k=1;k<=std::max(1,256>>l);k++)z-=2*std::sin(2*3.141592653589793*k*p/512)/(3.141592653589793*k);
    mip[(frame*9+l)*512+p]=float(z);if(l==0)raw[frame*512+p]=float(2.*p/512-1);
 }
 auto reader=infinity::WarpedFrameRead::prepare(mip.data(),raw.data(),0,0.f);
 std::array<double,N> rates{},spr{};std::array<float,N>w{},st{};
 for(int i=0;i<N;++i){spr[i]=(i-7.5)/7.5;rates[i]=std::exp2(spr[i]*.4/12);w[i]=1.f/16;st[i]=spr[i];}
 puts("mode,transpose,moving,repeat,legacy_ms,bank_ms");
 for(int mode:{2,3})for(int transpose:{-12,0,12,24})for(bool moving:{false,true}){
  auto go=[&](bool candidate){
    double ph[V][N],fr[V];
    for(int v=0;v<V;++v){fr[v]=440*std::exp2((v%12-6+transpose)/12.)/48000;for(int j=0;j<N;++j){ph[v][j]=std::fmod(.073*j+.017*v,1.);}}
    float s=0,side=0;auto begin=clockt::now();
    for(int f=0;f<F;++f){
     double motion=moving?1.+.02*std::sin(f*.001):1.;
     float amount=moving?float(.75+.1*std::sin(f*.002)):.75f;
     auto shape=warpstudy::Shape::prepare(mode,amount);
     for(int v=0;v<V;++v){
      double rate=fr[v]*motion;
      if(candidate){
       warpvector::render(bank,shape,ph[v],rates.data(),rate,w.data(),st.data(),s,side);
      }else infinity::renderVectorWarp16Guarded(ph[v],rates.data(),spr.data(),w.data(),st.data(),rate,0.,mode,amount,0.,true,amount,0.,reader,1.f,.8f,s,side);
     }
    }sink=s+side;return std::chrono::duration<double,std::milli>(clockt::now()-begin).count();
  };
  go(false);go(true);for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}printf("%d,%d,%d,%d,%.6f,%.6f\n",mode,transpose,moving,k,a,b);fflush(stdout);}
 }
}

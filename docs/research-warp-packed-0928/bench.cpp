#include "WarpVector.h"
#include "WarpOpt.h"
#include <cstdio>
#include <chrono>
#include <random>
using clockt=std::chrono::steady_clock;
volatile float sink;
int main(){
 const auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);
 warpvector::Table bank(t,ramp);warpopt::Table opt(t,ramp);
 std::mt19937_64 rng(6189);std::uniform_real_distribution<double> u(0,1);
 size_t mismatch=0; double delta=0,err=0,power=0;
 for(int i=0;i<250000;++i){
  alignas(32) double p[4],step[4];for(int j=0;j<4;++j){p[j]=u(rng);step[j]=std::exp2(-14+12.99*u(rng));}
  int m=i%2+2;double a=u(rng);auto sh=warpstudy::Shape::prepare(m,a);
  alignas(16)float y[4],z[4];_mm_store_ps(y,warpvector::wave4(bank,sh,_mm256_load_pd(p),_mm256_load_pd(step)));
  _mm_store_ps(z,warpopt::wave4(opt,sh,_mm256_load_pd(p),_mm256_load_pd(step)));
  for(int j=0;j<4;++j){float x=z[j];mismatch+=std::memcmp(&x,&y[j],4)!=0;delta=std::max(delta,std::abs(double(y[j]-x)));err+=(y[j]-x)*(y[j]-x);power+=x*x;}
 }
 fprintf(stderr,"million random bit mismatches %zu max %.9g relative %.4fdB\n",mismatch,delta,10*log10(err/power));
 if(mismatch)return 1;
 constexpr int V=48,F=2400,N=16;
 std::array<double,N> rates{};std::array<float,N>w{},st{};
 for(int i=0;i<N;++i){double sp=(i-7.5)/7.5;rates[i]=std::exp2(sp*.4/12);w[i]=1.f/16;st[i]=sp;}
 puts("mode,transpose,moving,repeat,packed_ms,opt_ms");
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
      if(candidate)warpopt::render(opt,shape,ph[v],rates.data(),rate,w.data(),st.data(),s,side);
      else warpvector::render(bank,shape,ph[v],rates.data(),rate,w.data(),st.data(),s,side);
     }
    }sink=s+side;return std::chrono::duration<double,std::milli>(clockt::now()-begin).count();
  };
  go(false);go(true);for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}printf("%d,%d,%d,%d,%.6f,%.6f\n",mode,transpose,moving,k,a,b);fflush(stdout);}
 }
}

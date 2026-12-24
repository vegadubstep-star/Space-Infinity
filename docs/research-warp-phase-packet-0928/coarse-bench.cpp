#include "Coarse.h"
#include "WarpOpt.h"
#include <chrono>
#include <cstdio>
#include <random>
using Clock=std::chrono::steady_clock;
volatile float sink;
template<int Res>void test(const warpopt::Table& opt,const infinity::nativeedge::StepTable&t,const warpstudy::Ramp&r){
 warpcoarse::Table<Res> table(t,r);
 std::mt19937_64 rng(6189);std::uniform_real_distribution<double> u(0,1);
 double delta=0,err=0,power=0;
 for(int i=0;i<250000;++i){
  alignas(32)double p[4],step[4];for(int j=0;j<4;++j){p[j]=u(rng);step[j]=std::exp2(-14+12.99*u(rng));}
  auto sh=warpstudy::Shape::prepare(i%2+2,u(rng));
  alignas(16)float y[4],z[4];_mm_store_ps(y,warpcoarse::wave4(table,sh,_mm256_load_pd(p),_mm256_load_pd(step)));_mm_store_ps(z,warpopt::wave4(opt,sh,_mm256_load_pd(p),_mm256_load_pd(step)));
  for(int j=0;j<4;++j){double d=double(y[j])-z[j];delta=std::max(delta,std::abs(d));err+=d*d;power+=double(z[j])*z[j];}
 }
 fprintf(stderr,"res %d size %zu million max %.9g relative %.4fdB\n",Res,sizeof(table),delta,10*log10(err/power));
 constexpr int V=48,F=2400,N=16;
 std::array<double,N> rates{};std::array<float,N>w{},st{};
 for(int i=0;i<N;++i){double sp=(i-7.5)/7.5;rates[i]=std::exp2(sp*.4/12);w[i]=1.f/16;st[i]=sp;}
 for(int rate:{48000,96000})for(int mode:{2,3})for(int transpose:{0,12,24})for(bool moving:{false,true}){
  auto go=[&](bool candidate){
    double ph[V][N],fr[V];constexpr int chord[]{48,51,55,58,60,63,67,70};
    for(int v=0;v<V;++v){fr[v]=440*std::exp2((chord[v%8]-69.+transpose)/12.)/rate;for(int j=0;j<N;++j){ph[v][j]=std::fmod(.073*j+.017*v,1.);}}
    float s=0,side=0;auto begin=Clock::now();
    for(int f=0;f<F;++f){double motion=moving?1.+.02*std::sin(f*.001):1.;float amount=moving?float(.75+.1*std::sin(f*.002)):.75f;auto shape=warpstudy::Shape::prepare(mode,amount);
     for(int v=0;v<V;++v){double rr=fr[v]*motion;if(candidate)warpcoarse::render(table,shape,ph[v],rates.data(),rr,w.data(),st.data(),s,side);else warpopt::render(opt,shape,ph[v],rates.data(),rr,w.data(),st.data(),s,side);}}
    sink=s+side;return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();};
  go(false);go(true);for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}printf("%d,%d,%d,%d,%d,%d,%.6f,%.6f\n",Res,rate,mode,transpose,moving,k,a,b);fflush(stdout);}
 }
}
int main(){auto&t=infinity::nativeedge::table(true);warpstudy::Ramp r(t);warpopt::Table opt(t,r);puts("res,rate,mode,transpose,moving,repeat,packed_ms,coarse_ms");test<8>(opt,t,r);test<16>(opt,t,r);test<32>(opt,t,r);}

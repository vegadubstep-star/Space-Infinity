#include "PositiveSaw8.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "UnisonSawAvx2.h"
#include "UnisonSawSse2.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <random>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <chrono>
struct alignas(32) State{std::array<double,8> p,r,spread;std::array<float,8>w,s;};
float correction(double phase,double step){float t=phase>=1?0.f:float(phase),dt=std::clamp(float(std::abs(step)),.0000001f,.49f);if(t<dt){float x=t/dt;return x+x-x*x-1.f;}if(t>1.f-dt){float x=(t-1.f)/dt;return x*x+x+x+1.f;}return 0;}
void original(State& x,double rate,float edge,float level,float width,float& m,float& s){
 auto mix=[&](int i,double,float y){const float g=level*x.w[i];m+=y*g;s+=y*g*width*x.s[i];};
 auto one=[&](int i){double inc=rate*x.r[i];auto& p=x.p[i];p+=inc;if(p<0||p>=1)p-=std::floor(p);const float y=float(2*p-1);mix(i,inc,edge==0?y:y-edge*correction(p,inc));};
 one(0);int tap=1;for(;tap+1<8;tap+=2){double inc[2];float saw[2];if(advanceSawPair(x.p.data()+tap,x.r.data()+tap,x.spread.data()+tap,rate,0.,edge,inc,saw)){mix(tap,inc[0],saw[0]);mix(tap+1,inc[1],saw[1]);}else{one(tap);one(tap+1);}}for(;tap<8;++tap)one(tap);
}
int main(int argc,char**){
 if(!infinity::sawAvx2Available()){puts("AVX2 unavailable: prior path retained");return 0;}
 std::mt19937 rng(123);std::uniform_real_distribution<double> u(0,1);State init;for(int i=0;i<8;++i){init.p[i]=u(rng);init.r[i]=.95+.1*u(rng);init.spread[i]=2*u(rng)-1;init.w[i]=float(.01+u(rng));init.s[i]=float(2*u(rng)-1);}
 auto a=init,b=init;for(int k=0;k<1000000;++k){double rate=.000001+.45*u(rng);float edge=k%2?1.f:float(u(rng)),lev=float(.01+u(rng)),width=float(.01+.9*u(rng));float m=.012f,s=-.023f,n=m,t=s;original(a,rate,edge,lev,width,m,s);infinity::renderPositiveSaw8(b.p.data(),b.r.data(),b.w.data(),b.s.data(),rate,edge,lev,width,n,t);if(a.p!=b.p||m!=n||s!=t){printf("failed %d\n",k);return 1;}}
 printf("1M exact 8-tap cases\n");static volatile float sink;
 if(argc>1)for(double rate:{.0003,.0008,.003,.015,.08}){auto run=[&](bool opt){auto x=init;auto start=std::chrono::steady_clock::now();for(int i=0;i<1000000;++i){float m=0,s=0;if(opt)infinity::renderPositiveSaw8(x.p.data(),x.r.data(),x.w.data(),x.s.data(),rate,1,.4,.9,m,s);else original(x,rate,1,.4,.9,m,s);sink=m+s;}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};std::array<double,5>a,b;for(int i=0;i<5;++i){if(i%2==0){a[i]=run(false);b[i]=run(true);}else{b[i]=run(true);a[i]=run(false);}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());printf("%.4f,%.4f,%.4f,%.2f\n",rate,a[2],b[2],100*(a[2]-b[2])/a[2]);}
}

#elif defined(__aarch64__) || defined(_M_ARM64)
#include "PositiveNeon16.h"
#include <array>
#include <random>
#include <cstdio>
#include <cstdlib>
#include <chrono>
template<bool Pulse> bool test(int argc) {
 std::mt19937 rng(123);std::uniform_real_distribution<double> u(0,1);
 struct State {std::array<double,8> p,r,spread;std::array<float,8>w,s;} init;
 for(int i=0;i<8;++i){init.p[i]=u(rng);init.r[i]=.95+.1*u(rng);init.spread[i]=2*u(rng)-1;init.w[i]=float(.01+u(rng));init.s[i]=float(2*u(rng)-1);}
 auto orig=[](State& x,double rate,float edge,float level,float width,float& m,float& s){infinity::contiguousneon::prior<Pulse>(x.p.data(),x.r.data(),x.spread.data(),x.w.data(),x.s.data(),8,rate,0.,edge,level,width,true,m,s);};
 auto opt=[](State& x,double rate,float edge,float level,float width,float& m,float& s){infinity::positiveNeon::render16<Pulse,8>(x.p.data(),x.r.data(),x.w.data(),x.s.data(),rate,edge,level,width,m,s);};
 auto a=init,b=init;
 for(int k=0;k<1000000;++k){
  double rate=.000001+.45*u(rng);float edge=k%2?1.f:float(u(rng)),lev=float(.01+u(rng)),width=float(.01+.9*u(rng));float m=.012f,s=-.023f,n=m,t=s;
  orig(a,rate,edge,lev,width,m,s);opt(b,rate,edge,lev,width,n,t);
  if(a.p!=b.p||m!=n||s!=t){printf("NEON 8 parity fail pulse=%d case=%d\n",Pulse,k);return false;}
 }
 printf("NEON 8 exact 1M cases pulse=%d\n",Pulse);
 static volatile float sink;
 if(argc>1)for(double rate:{.0003,.0008,.003,.015,.08}){
  auto run=[&](bool candidate){auto x=init;auto start=std::chrono::steady_clock::now();for(int i=0;i<1000000;++i){float m=0,s=0;if(candidate)opt(x,rate,1,.4,.9,m,s);else orig(x,rate,1,.4,.9,m,s);sink=m+s;}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  std::array<double,5>a,b;for(int i=0;i<5;++i){if(i%2==0){a[i]=run(false);b[i]=run(true);}else{b[i]=run(true);a[i]=run(false);}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());printf("%d,%.4f,%.4f,%.4f,%.2f\n",Pulse,rate,a[2],b[2],100*(a[2]-b[2])/a[2]);
 }
 return true;
}
int main(int argc,char**){return test<false>(argc)&&test<true>(argc)?0:1;}
#else
#include <cstdio>
int main(){puts("Prior path retained");}
#endif

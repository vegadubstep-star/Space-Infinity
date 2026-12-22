#include "UnisonPulseContiguous.h"
#include "UnisonSawAvx2.h"
#include "PositiveSaw.h"
#include <array>
#include <random>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>
namespace infinity {void renderSawAccurateSum(double*,const double*,const double*,const float*,const float*,int,double,double,float,float,float,bool,float&,float&) noexcept;}
struct Stack {alignas(32) std::array<double,128> p{};std::array<double,128> rate{},spread{};std::array<float,128> weight{},stereo{};};
float blep(double p,double inc){
 const float t=float(p),w=std::clamp(float(std::abs(inc)),.0000001f,.49f);
 if(t<w){const float x=t/w;return x+x-x*x-1.f;}if(t>1.f-w){const float x=(t-1.f)/w;return x*x+x+x+1.f;}return 0;
}

int main(int argc,char**){
#if defined(__x86_64__) || defined(_M_X64)
 if(!infinity::sawAvx2Available())return 0;
 Stack a;std::mt19937_64 g(314456);std::uniform_real_distribution<double> u(0,1);
 for(int j=0;j<128;++j){a.p[j]=u(g);a.rate[j]=std::exp2(.15*(u(g)-.5));a.spread[j]=u(g)*2-1;a.weight[j]=float(.000001+u(g));a.stereo[j]=float(2*u(g)-1);}
 auto b=a;const auto init=a;
 for(int k=0;k<1000000;++k){
  if(k%1000==0){for(int i=0;i<16;++i)a.p[i]=b.p[i]=k%2000?u(g):1.;}
  const double pitch=.0000001+.45*u(g);
  const float edge=k%3?1.f:.4f,level=.0001f+float(u(g))*.2f,width=.001f+.999f*float(u(g));
  float rm=.012f,rs=-.015f,nm=rm,ns=rs;
  infinity::renderPulseContiguous(a.p.data(),a.rate.data(),a.spread.data(),a.weight.data(),a.stereo.data(),16,pitch,0.,edge,level,width,true,rm,rs);
  infinity::renderPositivePulse16(b.p.data(),b.rate.data(),b.weight.data(),b.stereo.data(),pitch,edge,level,width,nm,ns);
  if(a.p!=b.p||rm!=nm||rs!=ns){std::cerr<<"mismatch "<<k<<" "<<rm<<" "<<nm<<" "<<rs<<" "<<ns<<"\n";return 1;}
 }
 std::cout<<"1M exact positive-bound pulse cases\n";
 if(argc>1) for(double rate:{.0007,.003,.025,.11})for(int rep=0;rep<7;++rep){
  auto time=[&](bool fast){auto s=init;volatile float sink=0;
   auto begin=std::chrono::steady_clock::now();for(int i=0;i<1000000;++i){float m=.012f,side=-.015f;
    if(fast)infinity::renderPositivePulse16(s.p.data(),s.rate.data(),s.weight.data(),s.stereo.data(),rate,1,.1f,.9f,m,side);
    else infinity::renderPulseContiguous(s.p.data(),s.rate.data(),s.spread.data(),s.weight.data(),s.stereo.data(),16,rate,0.,1,.1f,.9f,true,m,side);
    sink+=m+side;
   }return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-begin).count()/1000000.;
  };
  double x,z;if(rep%2){z=time(true);x=time(false);}else{x=time(false);z=time(true);}
  std::cout<<rate<<","<<rep<<","<<x<<","<<z<<","<<100*(1-z/x)<<"\n";
 }
#else
 std::cout<<"x64 AVX2 test requires a native x64 host\n";
#endif
}

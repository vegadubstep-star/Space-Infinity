#include "PositiveNeon16.h"
#include <random>
#include <iostream>
#include <chrono>
#include <array>
#include <cmath>
struct Stack {std::array<double,16> phase{},rates{},spread{};std::array<float,16> weight{},stereo{};};
int main(int argc,char**){
#if defined(__aarch64__) || defined(_M_ARM64)
 Stack init;
 std::mt19937_64 rng(314456);std::uniform_real_distribution<double> u(0,1);
 for(int i=0;i<16;++i){init.phase[i]=u(rng);init.rates[i]=std::exp2(.15*(u(rng)-.5));init.spread[i]=2*u(rng)-1;init.weight[i]=float(.000001+u(rng));init.stereo[i]=float(2*u(rng)-1);}
 for(bool pulse:{false,true}){
  auto a=init,b=init;
  for(int k=0;k<1000000;++k){
   if(k%1000==0)for(int i=0;i<16;++i)a.phase[i]=b.phase[i]=k%2000?u(rng):1.;
   const double pitch=.0000001+.45*u(rng);const float edge=k%3?1.f:.4f,level=.0001f+float(u(rng))*.2f,width=.001f+.999f*float(u(rng));
   float m=.012f,s=-.015f,l=m,r=s;
   if(pulse){infinity::contiguousneon::prior<true>(a.phase.data(),a.rates.data(),a.spread.data(),a.weight.data(),a.stereo.data(),16,pitch,0.,edge,level,width,true,m,s);infinity::positiveNeon::render16<true>(b.phase.data(),b.rates.data(),b.weight.data(),b.stereo.data(),pitch,edge,level,width,l,r);}
   else{infinity::contiguousneon::prior<false>(a.phase.data(),a.rates.data(),a.spread.data(),a.weight.data(),a.stereo.data(),16,pitch,0.,edge,level,width,true,m,s);infinity::positiveNeon::render16<false>(b.phase.data(),b.rates.data(),b.weight.data(),b.stereo.data(),pitch,edge,level,width,l,r);}
   if(a.phase!=b.phase||m!=l||s!=r){std::cerr<<"mismatch "<<pulse<<" "<<k<<"\n";return 1;}
  }
 }
 std::cout<<"2M exact positive-bound ARM saw/pulse phase and ordered mix checks\n";
 if(argc>1)for(bool pulse:{false,true})for(double rate:{.0007,.003,.025,.11})for(int rep=0;rep<5;++rep){
  auto time=[&](bool fast){auto v=init;volatile float sink=0;auto t=std::chrono::steady_clock::now();
   for(int k=0;k<500000;++k){float m=.012f,s=-.015f;
    if(pulse){if(fast)infinity::positiveNeon::render16<true>(v.phase.data(),v.rates.data(),v.weight.data(),v.stereo.data(),rate,1,.1f,.9f,m,s);else infinity::contiguousneon::prior<true>(v.phase.data(),v.rates.data(),v.spread.data(),v.weight.data(),v.stereo.data(),16,rate,0.,1,.1f,.9f,true,m,s);}
    else{if(fast)infinity::positiveNeon::render16<false>(v.phase.data(),v.rates.data(),v.weight.data(),v.stereo.data(),rate,1,.1f,.9f,m,s);else infinity::contiguousneon::prior<false>(v.phase.data(),v.rates.data(),v.spread.data(),v.weight.data(),v.stereo.data(),16,rate,0.,1,.1f,.9f,true,m,s);}
    sink+=m+s;
   }
   return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/500000.;
  };
  double a,b;if(rep%2){b=time(true);a=time(false);}else{a=time(false);b=time(true);}
  std::cout<<pulse<<","<<rate<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
 }
#else
 std::cout<<"ARM native test required; no ARM result on this host\n";
#endif
}

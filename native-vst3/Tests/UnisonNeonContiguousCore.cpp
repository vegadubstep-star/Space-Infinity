#include "UnisonNeonContiguous.h"
#include <array>
#include <iostream>
#include <random>
#include <chrono>
struct Bank{std::array<double,128> phase{},rate{},spread{};std::array<float,128> weight{},stereo{};};
struct Mix{float mid,side;};
template<bool Fast,bool Pulse> Mix run(Bank& b,int n,double rate,double offset,float edge,float level,float width,bool clean,Mix x){
 if constexpr(Fast)infinity::contiguousneon::render<Pulse>(b.phase.data(),b.rate.data(),b.spread.data(),b.weight.data(),b.stereo.data(),n,rate,offset,edge,level,width,clean,x.mid,x.side);
 else infinity::contiguousneon::prior<Pulse>(b.phase.data(),b.rate.data(),b.spread.data(),b.weight.data(),b.stereo.data(),n,rate,offset,edge,level,width,clean,x.mid,x.side);
 return x;
}
template<bool Pulse> int check(Bank initial,std::mt19937_64& gen){
 std::uniform_real_distribution<double> u(0,1);Bank a=initial,b=a;
 for(int i=0;i<1000000;++i){
  int n=1+int(gen()%128);double pitch=i%99==0?3.8:i%101==0?-.73:.0001+.3*u(gen),offset=i%7==0?0:.01*(u(gen)-.5);
  float edge=i%3==0?0.f:i%3==1?.37f:1.f,level=float(u(gen)),width=i%11?float(u(gen)):0.f;
  const Mix start{float(u(gen)),float(u(gen))};const bool clean=i%7!=0;
  const auto x=run<false,Pulse>(a,n,pitch,offset,edge,level,width,clean,start),y=run<true,Pulse>(b,n,pitch,offset,edge,level,width,clean,start);
  if(a.phase!=b.phase||x.mid!=y.mid||x.side!=y.side){std::cerr<<"Mismatch "<<Pulse<<" "<<i<<" "<<n<<" "<<x.mid<<" "<<y.mid<<"\n";return 1;}
 }
 return 0;
}
template<bool Pulse> void bench(Bank initial){
 for(int n:{8,16,32})for(double pitch:{.0007,.003,.025,.11})for(int moving:{0,1})for(int trial=0;trial<3;++trial){
  auto t=[&](bool fast){auto b=initial;volatile float sink=0;
   auto start=std::chrono::steady_clock::now();
   for(int i=0;i<300000;++i){double offset=moving?.00001*(i%100):0.;Mix x=fast?run<true,Pulse>(b,n,pitch,offset,1,.12f,.9f,true,{.01f,-.02f}):run<false,Pulse>(b,n,pitch,offset,1,.12f,.9f,true,{.01f,-.02f});sink+=x.mid+x.side;}
   return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/300000;};
  double a,b;if(trial%2){b=t(true);a=t(false);}else{a=t(false);b=t(true);}
  std::cout<<Pulse<<","<<n<<","<<pitch<<","<<moving<<","<<trial<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
 }
}
int main(int argc,char**){
 std::mt19937_64 gen(20261222);std::uniform_real_distribution<double> u(0,1);Bank b;
 for(int i=0;i<128;++i){b.phase[i]=u(gen);b.rate[i]=.98+.04*u(gen);b.spread[i]=2*u(gen)-1;b.weight[i]=i%17?float(u(gen)):0.f;b.stereo[i]=float(2*u(gen)-1);}
 if(check<false>(b,gen)||check<true>(b,gen))return 1;
#if defined(__aarch64__) || defined(_M_ARM64)
 std::cout<<"Native NEON 1M exact cases per saw and pulse; ordered mix/phase/large-wrap verified\n";if(argc>1){bench<false>(b);bench<true>(b);}
#else
 std::cout<<"Portable fallback ran 1M cases per saw and pulse; NEON not executed\n";
#endif
}

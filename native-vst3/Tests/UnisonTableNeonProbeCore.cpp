#include "UnisonTableNeonProbe.h"
#include <random>
#include <iostream>
#include <chrono>
#include <vector>
struct Stack {std::array<double,128> phase{},rates{},logs{};std::array<float,128> weight{},stereo{};};
struct Mix {float mid,side;};
template<bool Neon> Mix render(Stack& s,const infinity::BuiltinFrameRead& f,int n,double rate,double lod,bool top,float level,float width,Mix start){
 if constexpr(Neon)infinity::tableprobe::neon(s.phase.data(),s.rates.data(),s.logs.data(),s.weight.data(),s.stereo.data(),n,rate,lod,top,f,level,width,start.mid,start.side);
 else infinity::tableprobe::scalar(s.phase.data(),s.rates.data(),s.logs.data(),s.weight.data(),s.stereo.data(),n,rate,lod,top,f,level,width,start.mid,start.side);
 return start;
}
int main(int argc,char**){
 std::mt19937_64 rng(5262026);std::uniform_real_distribution<double> u(0,1);
 Stack a;for(int i=0;i<128;++i){a.phase[i]=u(rng);a.rates[i]=std::exp2(.5*(u(rng)-.5));a.logs[i]=std::log2(a.rates[i]);a.weight[i]=i%13?float(u(rng)):0.f;a.stereo[i]=float(2*u(rng)-1);}
 const Stack initial=a;Stack b=a;std::vector<float> table(17*9*512);for(auto& v:table)v=float(2*u(rng)-1);
 for(int n=0;n<1000000;++n){
   int taps=n<128?n+1:1+int(rng()%128);
   double pitch=n%1000==0?3.8:n%1001==0?-.9:.0001+.3*u(rng),lod=n%4==0?0.:n%4==1?8.:10*u(rng)-1.;
   bool top=n%3==0;const auto f=infinity::BuiltinFrameRead::prepare(table.data(),0,n%5==0?0.f:n%7==0?1.f:float(u(rng)));
   float level=float(u(rng)),width=n%13?float(u(rng)):0.f;Mix start{float(u(rng)),float(u(rng))};
   auto x=render<false>(a,f,taps,pitch,lod,top,level,width,start),y=render<true>(b,f,taps,pitch,lod,top,level,width,start);
   if(x.mid!=y.mid||x.side!=y.side||a.phase!=b.phase){std::cerr<<"Parity mismatch at "<<n<<" count "<<taps<<"\n";return 1;}
 }
#if defined(__aarch64__) || defined(_M_ARM64)
 std::cout<<"NEON native 1M exact full interpolation and mix cases\n";
 if(argc>1)for(int taps:{8,16,32})for(int mode:{0,1,2,3})for(int rep=0;rep<3;++rep){
   auto f=infinity::BuiltinFrameRead::prepare(table.data(),0,mode%2?.2345f:0.f);bool top=mode<2;
   auto timer=[&](bool useNeon){Stack s=initial;float sum=0;const auto ts=std::chrono::steady_clock::now();
      for(int n=0;n<400000;++n){double pitch=.002+1e-10*(n%9);Mix x=useNeon?render<true>(s,f,taps,pitch,.54,top,.18f,.9f,{.01f,-.02f}):render<false>(s,f,taps,pitch,.54,top,.18f,.9f,{.01f,-.02f});sum+=x.mid+x.side;}
      volatile float sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-ts).count()/400000;};
   double a,b;if(rep%2){b=timer(true);a=timer(false);}else{a=timer(false);b=timer(true);}
   std::cout<<taps<<','<<mode<<','<<rep<<','<<a<<','<<b<<','<<100*(1-b/a)<<'\n';
 }
#else
 std::cout<<"Portable scalar fallback verified (1M); NEON path NOT executed\n";
#endif
}

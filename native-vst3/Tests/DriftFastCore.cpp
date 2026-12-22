#include "DriftFast.h"
#include <chrono>
#include <iostream>
#include <random>
using namespace infinity;
#if defined(_MSC_VER)
#define NOINLINE __declspec(noinline)
#elif defined(__GNUC__)
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE
#endif
NOINLINE std::array<double,2> old(const DriftControls& x,const std::array<float,2>& d,const std::array<float,2>& b,const VoiceCalibration& c,float signature)noexcept{return x.ratios(d,b,c,signature,false);}
NOINLINE std::array<double,2> fast(const DriftControls& x,const std::array<float,2>& d,const std::array<float,2>& b,const VoiceCalibration& c,float signature,bool neutral)noexcept{return x.ratios(d,b,c,signature,neutral);}
template<bool Fast>double bench(int count,bool active){
 DriftControls x{0,0,0,0,0,0,0,7,3,3,true};if(active){x.extensionA=2.7f;x.character=.35f;x.wander=.1f;x.voiceSpread=.1f;}
 const bool neutral=x.signatureOnly();std::array<VoiceCalibration,24> voices{};
 for(int v=0;v<24;++v)voices[v]=VoiceCalibration::forVoice(v);
 volatile double sink=0;auto begin=std::chrono::steady_clock::now();
 for(int n=0;n<220000;++n){const std::array<float,2> d{float(n%1000)*.001f-.5f,float(n%777)*.001f-.4f};const std::array<float,2>b{.13f,-.24f};
  for(int v=0;v<count;++v){auto r=Fast?fast(x,d,b,voices[v],.65f,neutral):old(x,d,b,voices[v],.65f);sink+=r[0]+r[1];}}
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}
int main(int argc,char**){
 std::mt19937 g(353665);std::uniform_real_distribution<float> u(0,1);
 for(int n=0;n<2000000;++n){
  DriftControls x{0,0,0,0,0,0,0,7+17*u(g),3+9*u(g),3+11*u(g),bool(n%3)};
  if(n%3){x.extensionA=10*u(g);x.extensionB=10*u(g);x.soundLife=u(g);x.character=u(g);x.wander=u(g);x.thermal=u(g);x.voiceSpread=u(g);}
  const std::array<float,2>d{2*u(g)-1,2*u(g)-1},b{2*u(g)-1,2*u(g)-1};
  const VoiceCalibration c{2*u(g)-1,2*u(g)-1,2*u(g)-1,2*u(g)-1,2*u(g)-1};
  const float sig=n%5?u(g):0;
  if(old(x,d,b,c,sig)!=fast(x,d,b,c,sig,x.signatureOnly())){std::cerr<<"drift mismatch "<<n<<"\n";return 1;}
 }
 std::cout<<"2M exact signature-only vs full base drift ratio cases; independent calibration/board values and moving drift\n";
 if(argc>1)for(int n:{1,8,24})for(int active:{0,1})for(int rep=0;rep<3;++rep){double a,b;if(rep%2){b=bench<true>(n,active);a=bench<false>(n,active);}else{a=bench<false>(n,active);b=bench<true>(n,active);}std::cout<<n<<","<<active<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";}
}

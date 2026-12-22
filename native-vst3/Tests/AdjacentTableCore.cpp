#include "AdjacentTable16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "UnisonTableContiguous.h"
#include "UnisonSawAvx2.h"
#include <array>
#include <random>
#include <chrono>
#include <iostream>
#include <cmath>
struct State {alignas(32) std::array<double,16> phase{},ratio{},logs{};std::array<float,16> weight{},stereo{};};
int main(int argc,char**){
 if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable: runtime fallback retained\n";return 0;}
 std::mt19937 rng(123);std::uniform_real_distribution<double> u(0,1);
 State init;std::array<float,9*512*2> table{};
 for(int i=0;i<16;i++){init.phase[i]=u(rng);init.logs[i]=.13*(u(rng)-.5);init.ratio[i]=std::exp2(init.logs[i]);init.weight[i]=float(.01+u(rng));init.stereo[i]=float(2*u(rng)-1);}
 for(int f=0;f<2;f++)for(int m=0;m<9;m++)for(int i=0;i<512;i++){double phase=double(i)/512.,x=0;for(int h=1;h<=std::max(1,64>>m);h++)x+=std::sin(6.283185307179586*h*phase+f*.3)/h;table[(f*9+m)*512+i]=float(x*.4);}
 auto x=init,y=init;
 for(int k=0;k<1000000;k++){
  double rate=.0000001+.45*u(rng);bool top=k%4<2;float mix=k%2?0.f:float(u(rng)),level=float(.001+.2*u(rng)),width=float(.001+.999*u(rng));
  double lod=top?0.:8.*u(rng);
  if(top)rate=std::min(rate,.0008);
  infinity::BuiltinFrameRead frame{table.data(),table.data()+9*512,mix};
  float a=.012f,b=-.023f,c=a,d=b;
  infinity::renderTableContiguous(x.phase.data(),x.ratio.data(),x.logs.data(),x.weight.data(),x.stereo.data(),16,rate,lod,top,frame,level,width,a,b);
  infinity::renderAdjacentTable16(y.phase.data(),y.ratio.data(),y.logs.data(),y.weight.data(),y.stereo.data(),rate,lod,top,frame,level,width,c,d);
  if(a!=c||b!=d||x.phase!=y.phase){std::cerr<<"mismatch "<<k<<" "<<a<<" "<<c<<" "<<b<<" "<<d<<"\n";return 1;}
 }
 std::cout<<"1M exact parity\n";
 if(argc>1)for(double rate:{.0003,.0008,.003,.015,.08})for(float mix:{0.f,.37f})for(int rep=0;rep<3;rep++){
  const bool top=rate<.0009;const double lod=std::log2(rate*1024);infinity::BuiltinFrameRead frame{table.data(),table.data()+9*512,mix};
  auto time=[&](bool fast){State t=init;volatile float sink=0;auto start=std::chrono::steady_clock::now();for(int i=0;i<500000;i++){
   float a=0,b=0;
   if(fast)infinity::renderAdjacentTable16(t.phase.data(),t.ratio.data(),t.logs.data(),t.weight.data(),t.stereo.data(),rate,lod,top,frame,.14f,.85f,a,b);
   else infinity::renderTableContiguous(t.phase.data(),t.ratio.data(),t.logs.data(),t.weight.data(),t.stereo.data(),16,rate,lod,top,frame,.14f,.85f,a,b);
   sink+=a+b;
  }return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  double a=0,b=0;if(rep%2){b=time(true);a=time(false);}else{a=time(false);b=time(true);}
  std::cout<<rate<<","<<mix<<","<<rep<<","<<a<<","<<b<<","<<(a-b)*100/a<<"\n";
 }
}

#else
#include <iostream>
int main(){std::cout<<"Non-x64 slice; original scalar table retained\n";return 0;}
#endif

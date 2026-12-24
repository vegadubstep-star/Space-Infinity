#include "../../native-vst3/Source/NativeEdgeQuality.h"
#include <chrono>
#include <iostream>
#include <random>
#include <vector>
using namespace infinity::nativeedge;
float reference(const RawTriangleRamp& t,double phase,double inc) {
 const double step=std::abs(inc);if(!(step<.5))return 0.f;const float raw=float(4*std::abs(phase-.5)-1);if(step==0)return raw;
 const double extent=t.radius*step,scale=StepTable::resolution/step,other=phase<.5?phase+.5:phase-.5;
 return raw+float(8*step)*(t.periodic(other,extent,scale)-t.periodic(phase,extent,scale));
}
float candidate(const RawTriangleRamp& t,double phase,double inc) {
 const double step=std::abs(inc);if(!(step<.5))return 0.f;
 const double d=std::abs(phase-.5),z=(std::min)(phase,1-phase);
 const float raw=float(4*d-1);if(step==0)return raw;
 const double extent=t.radius*step;
 if(extent<=.5){
  if(d>=extent&&z>=extent)return raw;
  const double scale=StepTable::resolution/step;
  return raw+float(8*step)*(t.value(d,extent,scale)-t.value(z,extent,scale));
 }
 const double scale=StepTable::resolution/step,other=phase<.5?phase+.5:phase-.5;
 return raw+float(8*step)*(t.periodic(other,extent,scale)-t.periodic(phase,extent,scale));
}
volatile float sink;
int main(){
 const auto& t=rawTriangleRamp();std::mt19937_64 rng(37);std::uniform_real_distribution<double> dist(0,1);
 double err=0;
 for(int i=0;i<1000000;++i){const double p=dist(rng),inc=dist(rng)*.49999;err=(std::max)(err,std::abs(double(reference(t,p,inc))-candidate(t,p,inc)));}
 std::cout<<"1000000 random phase, increment samples maximum absolute error "<<err<<"\n";
 std::cout<<"transposition,reference_ms,candidate_ms,gain_pct\n";
 for(int tr:{-12,0,12,24}){
  std::vector<double> step(768);
  std::vector<double> phase(768);for(int k=0;k<768;++k){int n=48+(k/16)%24+tr;step[k]=440*std::pow(2.,(n-69.)/12)/48000*std::pow(2.,(k%16-7.5)/1200.*2.);phase[k]=dist(rng);}
  auto run=[&](bool newer){
   auto pos=phase;float sum=0;auto start=std::chrono::steady_clock::now();
   for(int i=0;i<2400;++i)for(int k=0;k<768;++k){pos[k]=wrap(pos[k]+step[k]);sum+=newer?candidate(t,pos[k],step[k]):reference(t,pos[k],step[k]);}
   sink=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  };
  std::vector<double>a,b;for(int i=0;i<6;++i){if(i%2){b.push_back(run(true));a.push_back(run(false));}else{a.push_back(run(false));b.push_back(run(true));}}
  std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());double x=(a[2]+a[3])*.5,y=(b[2]+b[3])*.5;std::cout<<tr<<","<<x<<","<<y<<","<<100*(x-y)/x<<"\n";
 }
}

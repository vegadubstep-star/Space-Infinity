#include "../Source/AnalogueResponse.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <stdexcept>
using infinity::VoiceFilterCoefficients;
constexpr double pi=3.14159265358979323846;
void need(bool b,const char* m){if(!b)throw std::runtime_error(m);}
volatile double sink=0;
int main(){
 double maxG=0,maxAcid=0,maxPole=0; size_t count=0;
 for(double rate:{44100.,48000.,96000.,192000.,384000.}){
  VoiceFilterCoefficients c,legacy;
  for(int mode=0;mode<=6;++mode)for(bool stereo:{false,true}){
   for(int i=0;i<22000;++i){
    const double t=i*.00049;
    float f=float(20+(rate*.4-20)*std::pow(.5+.5*std::sin(t),3));
    if(i%4501==0)f=20;
    c.update(f,rate,mode,stereo,true);
    legacy.update(f,rate,mode,stereo);
    const auto angle=pi*double(f)/rate;
    const double g=mode>=1&&mode<=5?std::tan(angle):0;
    const double acid=mode==6?std::tan(angle/1.15):0;
    const float pole=mode<5&&(!stereo||mode==0)?float(-std::expm1(-2*angle)):0;
    need(std::isfinite(c.g)&&std::isfinite(c.acidG)&&std::isfinite(c.onePole),"finite coefficients");
    maxG=std::max(maxG,std::abs(c.g-g));maxAcid=std::max(maxAcid,std::abs(c.acidG-acid));maxPole=std::max(maxPole,double(std::abs(c.onePole-pole)));
    need(legacy.g==(mode>=1&&mode<=5?std::tan(pi*f/rate):0),"legacy g");
    need(legacy.onePole==(mode<5&&(!stereo||mode==0)?1.f-std::exp(float(-2*pi*f/rate)):0),"legacy pole");
    need(legacy.acidG==(mode==6?std::tan(pi*f/(rate*1.15)):0),"legacy acid");
    need(!c.update(f,rate,mode,stereo,true),"held coefficient cache");
    if(i%4001==0){c.update(f,rate,mode,stereo,false);need(c.g==legacy.g&&c.onePole==legacy.onePole&&c.acidG==legacy.acidG,"signature bypass");c.update(f,rate,mode,stereo,true);}
    ++count;
   }
  }
 }
 need(maxG<1e-11&&maxAcid<1e-11&&maxPole<=6e-8,"continuous motion equivalence");
 std::cout<<count<<" coefficient comparisons; max tan/acid/pole errors "<<maxG<<" / "<<maxAcid<<" / "<<maxPole<<"\n";
 std::vector<float> frequencies;for(int i=0;i<400000;++i)frequencies.push_back(float(2000+315*std::sin(i*.000058)+3*std::sin(i*.001)));
 for(int mode:{0,1,4,6}){
  auto run=[&](bool continuous){static constexpr double rate=48000; VoiceFilterCoefficients c; const auto start=std::chrono::steady_clock::now(); double sum=0;
   for(int j=0;j<5;++j)for(float f:frequencies){c.update(f,rate,mode,true,continuous);sum+=c.g+c.onePole+c.acidG;}
   sink=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  double a=0,b=0; for(int j=0;j<3;++j){a+=run(false);b+=run(true);} std::cout<<"Mode "<<mode<<": legacy "<<a/3<<" ms, continuous "<<b/3<<" ms, ratio "<<b/a<<"\n";
 }
}

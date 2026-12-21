#include "../Source/SampleRead.h"
#include "../Source/ManualUnison.h"
#include <vector>
#include <stdexcept>
#include <iostream>
static void need(bool condition,const char* why){if(!condition)throw std::runtime_error(why);}
int main(){try{
 for(double step:{.125,.5,1.,2.,8.})for(bool reverse:{false,true}){double at=reverse?1000:0;float prev=1;for(int i=0;i<8001&&at>=0&&at<=1000;++i){const float gain=infinity::sampleread::endFade(at,0,1000,reverse?-step:step,72);need(gain>=0&&gain<=prev,"end fade not monotonic");prev=gain;at+=reverse?-step:step;}need(prev<.01f,"end fade is not near zero");}
 infinity::UnisonTargetCache cache;int calls=0;infinity::UnisonTargetCache::Key key{};auto gen=[&](auto& rates){++calls;rates[0]=1.25;};need(cache.get(key,gen)[0]==1.25&&cache.get(key,gen)[0]==1.25&&calls==1,"cache recomputes stable targets");key[4]=1;need(cache.get(key,gen)[0]==1.25&&calls==2,"cache missed detune topology invalidation");
 for(int length=1;length<=16;++length){std::vector<float> data(size_t(length),.25f);for(double x=-10;x<length+10;x+=.125)for(bool periodic:{false,true})need(std::abs(infinity::sampleread::cubic(data.data(),0,length-1,x,periodic)-.25f)<1.e-6,"constant or short sample read is not safe");}
 std::vector<float> signal(48000);for(int n=0;n<48000;++n)signal[size_t(n)]=.12f*std::sin(float(6.283185307179586*100*n/48000));need(infinity::sampleread::smoothSeam(signal.data(),0,47999),"smooth periodic sine seam was not recognised");
 for(double step:{.25,1.,2.,4.,8.})for(bool reverse:{false,true}){double at=reverse?47999:0,re=0,im=0;const double hz=100*step;for(int n=0;n<48000;++n){const auto x=infinity::sampleread::loop(signal.data(),signal.data(),0,47999,at,720,reverse);need(std::isfinite(x[0])&&x[0]==x[1],"loop damages stereo identity");at+=reverse?-step:step;re+=x[0]*std::cos(6.283185307179586*hz*n/48000);im+=x[0]*std::sin(6.283185307179586*hz*n/48000);}const double amplitude=2*std::hypot(re,im)/48000;need(std::abs(amplitude-.12)<.0001,"loop crossfade detunes or weakens periodic bass");}
 std::vector<float> ramp(4096);for(int n=0;n<4096;++n)ramp[size_t(n)]=-1+2.f*n/4095;need(!infinity::sampleread::smoothSeam(ramp.data(),0,4095),"discontinuous ramp classified as seamless");for(bool reverse:{false,true}){double at=reverse?4095:0;float last=0;double jump=0;for(int n=0;n<20000;++n){const auto x=infinity::sampleread::loop(ramp.data(),ramp.data(),0,4095,at,512,reverse);if(n)jump=std::max(jump,double(std::abs(x[0]-last)));last=x[0];at+=reverse?-1:1;}need(jump<.01,"unaligned crossfaded material clicks");}
 std::cout<<"Cubic sample boundaries/constants, forward/reverse periodic pitch at five rates and unaligned loop seams passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

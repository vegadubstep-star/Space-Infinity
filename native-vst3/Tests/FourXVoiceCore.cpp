#include "../Source/ManualUnison.h"
#include "../Source/AnalogueCircuit.h"
#include "../Source/CharacterFilters.h"
#include "../Source/SampleBlend.h"
#include <stdexcept>
#include "fixtures/LegacySamplePolish.h"
#include "fixtures/LegacyCharacterFilters.h"
#include <iostream>
int main(){try{int cases=0;
 for(int mode=0;mode<5;++mode)for(int count=1;count<=16;++count)for(float amount:{0.f,.05f,.2f,.6f,1.f}){
  infinity::UnisonSettings u;u.mode=mode;u.amount=amount;u.range=120;double logSum=0,frequencySum=0;
  for(int voice=0;voice<count;++voice){const auto ratio=u.ratio(voice,count,0);if(!std::isfinite(ratio)||ratio<.85||ratio>1.15)throw std::runtime_error("detune ratio bounds");logSum+=std::log(ratio);frequencySum+=ratio;if((count==1||amount==0)&&ratio!=1)throw std::runtime_error("single/zero detune moved pitch");}
  if(mode==4&&std::abs(logSum)>1e-10)throw std::runtime_error("random detune shifts pitch centre");
  if(mode==0&&std::abs(frequencySum/count-1)>1e-10)throw std::runtime_error("linear distribution not centred in frequency");++cases;
 }
 for(float cutoff:{20.f,80.f,400.f,2000.f,16000.f})for(int step=0;step<20;++step){double state[2]{};const float g=std::tan(3.141592653589793*cutoff/192000),damping=1.4142f-float(step)/19*.95f*1.34f;double early=0,late=0;
  for(int n=0;n<32768;++n){const auto y=analogueSvf(n==0?1.f:0.f,g,damping,state);for(auto x:y)if(!std::isfinite(x)||std::abs(x)>12)throw std::runtime_error("filter instability");if(n>=4096&&n<8192)early+=y[0]*y[0];if(n>=28672)late+=y[0]*y[0];}
  if(late>early+1e-12)throw std::runtime_error("filter tail gains energy");++cases;
 }for(double rate:{176400.,192000.,384000.,768000.}){infinity::CharacterFilter::Settings s;s.mode=12;s.cutoff=20;s.sampleRate=rate;if(std::abs(infinity::CharacterFilter::delay(s)-rate/20)>1e-8)throw std::runtime_error("comb pitch limited by ring size");}
 for(double rate:{176400.,192000.,384000.,768000.}){infinity::SamplePolish polish;int firstL=-1,firstR=-1;for(int n=0;n<int(rate*.02);++n){const auto a=polish.process({n==0?1.f:0.f,n==0?-.7f:0.f},rate,1,0);if(!std::isfinite(a[0])||!std::isfinite(a[1]))throw std::runtime_error("diffusion buffer unstable");if(n>0&&firstL<0&&std::abs(a[0])>1e-6)firstL=n;if(n>0&&firstR<0&&std::abs(a[1])>1e-6)firstR=n;}if(firstL!=int(rate*.0031)||firstR!=int(rate*.0047))throw std::runtime_error("diffusion delay time truncated at high sample rate");}
 for(double rate:{176400.,192000.}){infinity::SamplePolish current;legacyreference::SamplePolish old;unsigned seed=17;for(int n=0;n<100000;++n){seed=1664525u*seed+1013904223u;const float x=float(seed>>8)/16777216.f-.5f;const std::array<float,2> input{x,-x*.7f};const float mix=n<50000?.3f:.8f,dark=n<60000?.2f:.6f;const auto a=current.process(input,rate,mix,dark),b=old.process(input,rate,mix,dark);if(a!=b)throw std::runtime_error("common-rate diffusion output changed during capacity expansion");}}
 {infinity::CharacterFilter filter;infinity::CharacterFilter::Settings s;s.mode=12;s.sampleRate=192000;s.cutoff=80;for(int i=0;i<20000;++i)filter.process(.2f,s);filter.reset();for(int i=0;i<20000;++i)if(filter.process(0,s)!=0)throw std::runtime_error("comb reset leaks an old voice tail");}
 for(double rate:{176400.,192000.})for(int mode:{12,13}){infinity::CharacterFilter current;legacycharacter::CharacterFilter old;infinity::CharacterFilter::Settings s;s.mode=mode;s.sampleRate=rate;s.cutoff=937;s.resonance=.6;legacycharacter::CharacterFilter::Settings t;t.mode=mode;t.sampleRate=rate;t.cutoff=937;t.resonance=.6;for(int i=0;i<100000;++i){const float input=.1f*std::sin(i*.03f);if(std::abs(current.process(input,s)-old.process(input,t))>1e-6f)throw std::runtime_error("in-range comb response changed during capacity expansion");}}
 if(cases!=500)throw std::runtime_error("scenario count");std::cout<<"500 detune/filter operating points passed (400 unison, 100 filter impulse/tail).\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

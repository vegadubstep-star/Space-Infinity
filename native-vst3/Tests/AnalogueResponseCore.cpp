#include "../Source/AnalogueResponse.h"
#include "../Source/SaturationLevelMatch.h"
#include "../Source/AnalogueCircuit.h"
#include "../Source/CharacterFilters.h"
#include <iostream>
#include <stdexcept>
namespace {void need(bool yes,const char* message){if(!yes)throw std::runtime_error(message);}}
int main(){try{
 // Compare the cached envelope shape against the independent analytic formula
 // while automating curves, including the linear zero-denominator crossing.
 for(float start:{-1.f,-.500001f,-.5f,-.499999f,0.f,.8f,1.f}){
  AnalogueEnvelope envelope;
  for(int n=0;n<10000;++n){const float curve=n%137==0?start+float(n%11)*.003f:start;const double t=double(n%1001)/1000;
   const double k=4+8*curve;const float reference=std::abs(k)<.00001?float(t):float(-std::expm1(-k*t)/(-std::expm1(-k)));
   need(envelope.cachedCharge(t,curve)==reference,"cached envelope curve changes the sound or misses automation");
  }
 }
 infinity::MusicalDrive drive;
 for(float value:{-2.f,-.9f,-.1f,0.f,.1f,.9f,2.f})need(drive.process(value)==value,"drive bypass is not exact");
 for(int step=0;step<=1000;++step){drive.configure(step/1000.f);float previous=-2;
  for(int n=-100;n<=100;++n){const float input=n/100.f,output=drive.process(input);need(std::isfinite(output)&&std::abs(output)<=1.000001,"drive clips full-scale input");need(output>=previous,"non-monotonic drive transfer");need(std::abs(output+drive.process(-input))<2.e-7,"drive introduces DC asymmetry");previous=output;}
 }
 drive.configure(.1f);const float low=drive.process(.001f)/.001f;need(low>1&&low<1.3,"low drive travel is too strong");drive.configure(1);need(drive.process(.001f)/.001f>9.9,"full drive lost its useful range");
 drive.configure(.5f,18);const auto lowerRange=drive.process(.1f);drive.configure(.5f,24);need(drive.process(.1f)>lowerRange,"drive range cache is stale");
 // Main saturation adds harmonics while measured settled loudness remains
 // close to its dry reference, across signal levels and sample rates.
 for(double rate:{44100.,48000.,96000.,192000.})for(float amplitude:{.005f,.03f,.12f,.4f,.8f})for(float amount:{0.f,.1f,.35f,.7f,1.f}){
  infinity::MusicalDrive colour;colour.configure(amount);infinity::SaturationLevelMatch match;match.prepare(rate);double dryPower=0,wetPower=0,thirdReal=0,thirdImag=0;
  for(int n=0;n<int(rate*.5);++n){float x=amplitude*std::sin(float(n*2*3.141592653589793*220/rate));const float lower=1/(1-colour.wet+colour.wet*colour.gain*colour.normalisation);auto y=match.process(x,-.7f*x,colour.process(x),colour.process(-.7f*x),lower,amount>0);need(std::isfinite(y[0])&&std::abs(y[0])<=1.00001,"saturation matcher clips");if(amount==0)need(y[0]==x&&y[1]==-.7f*x,"matched saturation bypass differs");if(n>int(rate*.2)){dryPower+=.745*double(x)*x;wetPower+=.5*(double(y[0])*y[0]+double(y[1])*y[1]);thirdReal+=y[0]*std::cos(n*2*3.141592653589793*660/rate);thirdImag+=y[0]*std::sin(n*2*3.141592653589793*660/rate);}}
  double ratio=std::sqrt(wetPower/dryPower);need(ratio>.88&&ratio<1.12,"saturation changes settled loudness by more than 1 dB");if(amount==1&&amplitude==.4f)need(std::hypot(thirdReal,thirdImag)/(rate*.3)>.008,"matching removed saturation harmonics");
 }
 std::cout<<"Saturation level matching: 100 stereo rate/amplitude/drive cases, exact bypass and retained harmonics passed\n";
 // Independently measure the nonlinear circuits at a small-signal input.
 for(double sr:{48000.,192000.})for(int mode:{5,6})for(float resonance:{0.f,.5f,.9f})for(float retention:{.25f,.4f}){
  AnalogueLadder ladder;AcidResonantFilter acid;infinity::CharacterFilter::Settings s{mode,1000,resonance,0,0,sr,retention};
  std::array<double,3> hz{200,1000,3000};std::array<std::complex<double>,3> measured{};
  const double g=std::tan(infinity::CharacterFilter::pi*1000/(sr*(mode==6?1.15:1.0)));
  for(int n=0;n<int(sr*.5);++n){const float x=n==0?1.e-5f:0.f;const float y=mode==5?ladder.process(x,g/(1+g),resonance,1,retention):acid.process(x,g,resonance,0);
   for(size_t k=0;k<hz.size();++k)measured[k]+=double(y)/1.e-5*std::polar(1.,-2*infinity::CharacterFilter::pi*hz[k]*n/sr);
  }
  for(size_t k=0;k<hz.size();++k)need(std::abs(measured[k]-infinity::CharacterFilter::response(hz[k],s))<.002,"small-signal graph differs from nonlinear circuit");
 }
 // More body at high resonance, without changing the resonance-free filter.
 for(float resonance:{0.f,.5f,.95f}){
  infinity::CharacterFilter::Settings s{5,1000,resonance,0,0,192000,.25};const double old=std::abs(infinity::CharacterFilter::response(40,s));s.bassRetention=.4;const double body=std::abs(infinity::CharacterFilter::response(40,s));
  need(body>=old&&body/old<1.30,"ladder compensation loses bass or adds excessive gain");if(resonance>0)need(body>old*1.1,"ladder bass retention is ineffective");
 }
 infinity::VoiceFilterCoefficients cache;
 for(double sr:{176400.,192000.,384000.}){AcidResonantFilter cached,uncached;double g=0;float res=0,amount=0;
  for(int n=0;n<50000;++n){if(n%137==0){g=std::tan(3.14159265358979323846*(20+n%17000)/(sr*1.15));res=(n%95)/100.f;amount=(n%100)/100.f;}const float x=.2f*std::sin(n*.13f);uncached.invalidateCoefficients();need(cached.process(x,g,res,amount)==uncached.process(x,g,res,amount),"acid coefficient reuse changes audio");}
 }
 constexpr double pi=3.14159265358979323846;
 for(double sr:{176400.,192000.,384000.})for(int mode=0;mode<=6;++mode)for(bool stereo:{false,true})for(float hz:{20.f,30.f,100.f,1000.f,10000.f,18000.f}){
  cache.update(hz,sr,mode,stereo);need(!cache.update(hz,sr,mode,stereo),"held coefficient recalculated");
  const double g=mode>=1&&mode<=5?std::tan(pi*hz/sr):0,acid=mode==6?std::tan(pi*hz/(sr*1.15)):0;const float pole=mode<5&&(!stereo||mode==0)?1.f-std::exp(float(-2*pi*hz/sr)):0;
  need(cache.g==g&&cache.acidG==acid&&cache.onePole==pole,"coefficient caching changes the filter");
 }
 std::cout<<"Musical drive: exact bypass, bounded odd transfer, useful low/full range; exact filter coefficient cache across rates/modes passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

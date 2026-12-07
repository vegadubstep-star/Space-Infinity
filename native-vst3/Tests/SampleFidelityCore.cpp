#include "../Source/SampleFidelity.h"
#include <vector>
#include <iostream>
#include <stdexcept>
namespace {constexpr double pi=3.14159265358979323846;void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}}
int main(){try{using namespace infinity::sampleread;FidelityReader::prepare();
 for(int length=1;length<=32;++length){std::vector<float> data(size_t(length),.25f);for(double position=-8;position<length+8;position+=.37)for(double step:{.25,1.,2.,8.})for(bool periodic:{false,true})need(std::abs(FidelityReader::read(data.data(),0,length-1,position,step,periodic)-.25f)<2.e-6,"short-region bounds or unity gain");}
 std::vector<float> signal(65536),right(65536);
 for(double hz:{50.,1000.,8000.,16000.}){for(size_t n=0;n<signal.size();++n){signal[n]=float(.1*std::sin(2*pi*hz*n/48000));right[n]=-.5f*signal[n];}double oldError=0,newError=0;
  for(int n=64;n<32000;++n){const double at=n*.731+64,expected=.1*std::sin(2*pi*hz*at/48000);const auto stereo=FidelityReader::stereo(signal.data(),right.data(),0,65535,at,.731);oldError+=std::pow(cubic(signal.data(),0,65535,at)-expected,2);newError+=std::pow(stereo[0]-expected,2);need(std::abs(stereo[1]+.5f*stereo[0])<1.e-7,"stereo balance or phase changed");}
  if(hz<=1000)need(std::sqrt(newError/32000)<1.e-5,"bass/mid source accuracy");else need(newError<oldError*.01,"high-frequency interpolation improvement is insufficient");
 }
 for(size_t n=0;n<signal.size();++n)signal[n]=float(.1*std::sin(2*pi*18000*n/48000));double oldEnergy=0,newEnergy=0;
 for(int n=64;n<30000;++n){const double at=n*2.+.3;oldEnergy+=std::pow(cubic(signal.data(),0,65535,at),2);newEnergy+=std::pow(FidelityReader::read(signal.data(),0,65535,at,2),2);}need(newEnergy<oldEnergy*.0032,"pitched-up sample alias suppression below 25 dB");
 for(int n=0;n<48000;++n)signal[size_t(n)]=float(.12*std::sin(2*pi*100*n/48000));
 for(double step:{.25,1.,2.,4.,8.})for(bool reverse:{false,true}){FidelityLoop loop;double at=reverse?47999:0,re=0,im=0;for(int n=0;n<48000;++n){const auto value=loop.read(signal.data(),signal.data(),0,47999,at,720,reverse,step);at+=reverse?-step:step;re+=value[0]*std::cos(2*pi*100*step*n/48000);im+=value[0]*std::sin(2*pi*100*step*n/48000);need(value[0]==value[1],"mono periodic loop gains stereo differences");}need(std::abs(2*std::hypot(re,im)/48000-.12)<.0003,"periodic bass loop pitch or amplitude changed");}
 std::vector<float> ramp(4096);for(int n=0;n<4096;++n)ramp[size_t(n)]=-1+2.f*n/4095;
 for(bool reverse:{false,true}){FidelityLoop loop;double at=reverse?4095:0,maxJump=0;float last=0;for(int n=0;n<20000;++n){const auto value=loop.read(ramp.data(),ramp.data(),0,4095,at,512,reverse,.731);if(n)maxJump=std::max(maxJump,double(std::abs(value[0]-last)));last=value[0];at+=reverse?-.731:.731;}need(maxJump<.01,"unaligned crossfade clicks");}
 std::cout<<"Fidelity sample reader: bounds/unity, independent stereo, bass accuracy, HF interpolation, 25dB alias rejection, periodic bass pitch and crossfade continuity passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

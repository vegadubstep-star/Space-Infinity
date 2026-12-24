#include "../../native-vst3/Source/NativeEdgeQuality.h"
#include <fstream>
#include <iostream>
#include <vector>
using namespace infinity::nativeedge;
// Research only: fixed warp parameter, no modulation or plugin integration.
// For the clean monotonic piecewise-linear phase maps, value jump at phase 0
// is -2 and slope jump at map breakpoint is m2-m1. Integral of the existing
// clean band-limited step gives the correction for those two slope jumps.
struct Ramp {
 const StepTable& t;
 std::array<float,StepTable::cleanRadius*StepTable::resolution+2> q{};
 explicit Ramp(const StepTable& step):t(step){double acc=0;for(int i=t.points-1;i>=0;--i){acc-=.5*(double(t.data()[i])+t.data()[i+1])/t.resolution;q[i]=float(acc);}}
 float at(double x) const noexcept {
   if(!(x>=0&&x<t.radius))return 0;
   const double u=x*t.resolution;int i=int(u);float f=float(u-i);
   return q[i]+f*(q[i+1]-q[i]);
 }
 float periodic(double p,double inc)const noexcept{
    const double extent=t.radius*inc; float out=0;
    for(double x=p;x<extent;x+=1.)out+=at(x/inc);
    for(double x=1-p;x<extent;x+=1.)out+=at(x/inc);
    return out;
 }
};
struct Map {double split, pivot, m1, m2;};
Map makeMap(int mode,double amount) {
 const double split=mode==2?.5:.5+.45*amount;
 const double pivot=mode==2?.5*(1+amount):.5;
 return {split,pivot,2*pivot/split,2*(1-pivot)/(1-split)};
}
float naive(double phase,Map m){return float(phase<m.split?m.m1*phase-1:m.m1*m.split+m.m2*(phase-m.split)-1);}
float corrected(double phase,double inc,Map m,const Ramp& r) {
 const double d=m.m2-m.m1;
 // Opposite slope jump at wrap. Preserve every periodic edge.
 return naive(phase,m)-EdgeLookup(r.t,inc).at(phase)+float(d*inc)*(r.periodic(wrap(phase-m.split),inc)-r.periodic(phase,inc));
}
int main(){
 Ramp r(table(true));
 std::ofstream f("static-warp-float.bin",std::ios::binary),meta("static-warp-cases.csv");
 meta<<"rate,freq,mode,amount,split,pivot,m1,m2,frames\n";
 // Coherent frequencies chosen to reduce coincident folded bins.
 for(int rate:{44100,48000,96000})for(int freq:{113,443,881,1759,3523,7039})for(int mode:{2,3})for(double amount:{0.,.125,.37,.5,.75,.94,1.}){
   auto m=makeMap(mode,amount);meta<<rate<<","<<freq<<","<<mode<<","<<amount<<","<<m.split<<","<<m.pivot<<","<<m.m1<<","<<m.m2<<","<<rate<<"\n";
   std::vector<float> a(rate),b(rate);
   const double inc=double(freq)/rate;
   for(int i=0;i<rate;++i){const double p=double((int64_t(i)*freq)%rate)/rate;a[i]=naive(p,m);b[i]=corrected(p,inc,m,r);}
   f.write(reinterpret_cast<const char*>(a.data()),a.size()*sizeof(float));f.write(reinterpret_cast<const char*>(b.data()),b.size()*sizeof(float));
 }
}

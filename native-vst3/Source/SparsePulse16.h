#pragma once
#include "SparseSaw16.h"
namespace infinity::experiments {
// Pulse analogue: between two edges per tap the weighted bipolar pulse sum
// is constant. Every tap has its own independent rising and falling edge
// schedule and full original PolyBLEP. Experimental double reassociation.
struct SparsePulse16 {
 std::array<double,16> rates{},inverse{},rise{},fall{},weight{},sideWeight{};
 double distance=0,soon=0,last=0,base=0,sideBase=0,pad=0;
 unsigned frames=0;
 void prepare(const double* phase,const double* ratios,const float* weights,const float* stereo) noexcept {
  distance=0;frames=0;base=sideBase=0;
  soon=std::numeric_limits<double>::infinity();last=-soon;pad=0;
  for(int i=0;i<16;++i){
   rates[i]=ratios[i];inverse[i]=1./rates[i];rise[i]=(1.-phase[i])*inverse[i];
   fall[i]=((phase[i]<.48?.48:1.48)-phase[i])*inverse[i];
   weight[i]=weights[i];sideWeight[i]=double(weights[i])*stereo[i];
   soon=std::min(soon,std::min(rise[i],fall[i]));last=std::max(last,std::max(rise[i],fall[i])-inverse[i]);
   pad=std::max(pad,1.000001e-7*inverse[i]);
   base+=(phase[i]<.48?1.:-1.)*weight[i];sideBase+=(phase[i]<.48?1.:-1.)*sideWeight[i];
  }
 }
 void flush(double* phase) const noexcept {
  for(int i=0;i<16;++i)phase[i]=std::clamp(1.+(distance-rise[i])*rates[i],0.,std::nextafter(1.,0.));
 }
 void render(double step,float edge,float level,float width,float& raw,float& side) noexcept {
  distance+=step;++frames;
  const double guard=std::max(pad,step)*(1.+2.e-6)+2.e-7;
  double correction=0,sideCorrection=0;
  if(distance+guard>=soon||distance-guard<=last){
   double near=std::numeric_limits<double>::infinity();
   for(int i=0;i<16;++i){
    double r=rise[i],f=fall[i],period=inverse[i];
    if(distance>=r){last=std::max(last,r);r+=period;rise[i]=r;base+=2.*weight[i];sideBase+=2.*sideWeight[i];}
    if(distance>=f){last=std::max(last,f);f+=period;fall[i]=f;base-=2.*weight[i];sideBase-=2.*sideWeight[i];}
    near=std::min(near,std::min(r,f));
    if(edge>0.f&&(distance+guard>=std::min(r,f)||distance-guard<=std::max(r,f)-period)){
     const double phase=std::clamp(1.+(distance-r)*rates[i],0.,std::nextafter(1.,0.));
     double shifted=phase-.48;if(shifted<0.)shifted+=1.;
     const float c=edge*(SparseSaw16::blep(phase,step*rates[i])-SparseSaw16::blep(shifted,step*rates[i]));
     correction+=double(c)*weight[i];sideCorrection+=double(c)*sideWeight[i];
    }
   }
   soon=near;
  }
  raw+=float((base+correction)*level);side+=float((sideBase+sideCorrection)*level*width);
  if(frames==512){
   for(auto& v:rise)v-=distance;
   for(auto& v:fall)v-=distance;
   soon-=distance;last-=distance;distance=0;frames=0;
  }
 }
};
}

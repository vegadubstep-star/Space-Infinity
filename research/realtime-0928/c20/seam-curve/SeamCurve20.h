#pragma once
#include "SampleFidelity.h"
namespace infinity::sampleread::c20 {
// Original overlap and cursor, no extrapolation or added source reads.
// A symmetric rest-to-rest transition integrates a trapezoid acceleration
// with finite ramps at each boundary and the midpoint. This is a research
// alternative, independent of commercial code. Mode is per immutable region,
// never selected from pitch/sample amplitude on the real-time thread.
inline float roundedAcceleration(double t,double a) noexcept {
 t=std::clamp(t,0.,1.);
 if(t==0.||t==1.)return float(t);
 const bool second=t>.5;
 const double x=second?1.-t:t, b=.5-a;
 double y;
 if(x<a)y=x*x*x/(6*a);
 else{
  const double d=std::min(x,b)-a;
  y=a*a/6+(a*.5)*d+.5*d*d;
  if(x>b){const double z=x-b;y+=(a*.5+d)*z+.5*z*z-z*z*z/(6*a);}
 }
 // y(.5)=.125-.25*a; normalize exactly to .5 analytically.
 y*=4/(1-2*a);
 return float(second?1-y:y);
}
inline float curve(double t,int mode) noexcept {
 const double a=.02*(1+(mode%4));
 const float g=roundedAcceleration(t,a);
 if(mode<4)return g;
 const float original=float(.5-.5*std::cos(3.14159265358979323846*t));
 return original+.5f*(g-original);
}
inline bool inputs(const FidelityLoop& loop,const float* l,const float* r,int start,int end,double pos,double fade,bool reverse,double step,
   double& t,std::array<float,2>& a,std::array<float,2>& b) noexcept {
 if(loop.smooth||!(fade>0.)||(!reverse&&pos<=end-fade)||(reverse&&pos>=start+fade))return false;
 t=std::clamp(reverse?(start+fade-pos)/fade:(pos-end+fade)/fade,0.,1.);
 const double head=reverse?end-fade+pos-start:start+pos-end+fade;
 a=FidelityReader::stereo(l,r,start,end,pos,step);
 b=FidelityReader::stereo(l,r,start,end,head,step);
 return true;
}
}

#pragma once
#include "SampleWideSeamResearch.h"
namespace infinity::sampleread::c18 {

// Source-only discriminant: large endpoint mismatch relative to the local
// waveform excursion indicates a seam dominated by a jump, not by native
// chirp/transient curvature. Evaluate once when the immutable source/trim
// binding changes. No calls to this scan in the sample loop.
inline double seamMismatchRatio(const float* left,const float* right,int start,int end,double sourceRate) noexcept {
 const int len=std::clamp(int(sourceRate*.0015),1,std::max(1,(end-start)/4));
 double jump=0.,variation=0.;
 for(const float* data:{left,right}){
  jump=std::max(jump,std::abs(double(data[end])-data[start]));
  // Range in each endpoint neighborhood captures true source activity.
  for(int edge:{start,end-len}){
   float lo=data[edge],hi=lo;
   for(int n=1;n<=len;++n){lo=std::min(lo,data[edge+n]);hi=std::max(hi,data[edge+n]);}
   variation=std::max(variation,double(hi)-lo);
  }
 }
 return jump/std::max(1.e-9,variation);
}

// Research only: compare trajectory continuation policies outside the selected
// trim endpoints. Never read outside trim, never modify the loop cursor.
enum class Extension { legacy17, reflected, slopeBlend, reflectedQuintic, reflectedShort, reflectedLong, reflectedLinear, reflectedAdaptive };
inline bool seam(const FidelityLoop& loop,const float* left,const float* right,
 int start,int end,double position,double sourceRate,double internalRate,double step,
 bool reverse,Extension extension,std::array<float,2>& value) noexcept {
 if(extension==Extension::legacy17)
  return wideSeamResearch(loop,left,right,start,end,position,sourceRate,internalRate,step,reverse,value);
 step=std::abs(step);
 if(loop.smooth||!(sourceRate>0.)||!(internalRate>0.)||!(step>0.)||
    !std::isfinite(step)||!std::isfinite(position)||end-start<sourceRate*.07)return false;
 const double pitch=step*internalRate/sourceRate;
 if(!(pitch>1.+1.e-12))return false;
 const double overlap=std::clamp(sourceRate*.0015,0.,double(end-start)*.45);
 const double span=std::max(1.,double(end-start)-overlap);
 const double desired=sourceRate*.0015*std::min(8.,pitch);
 // Smooth pitch-dependent width rises from legacy near unity, settles
 // back to the usual widened window by 4x. This is a hypothesis, not an
 // adaptive quality reduction; still full 16-tap reads.
 const double u=std::clamp(pitch<=2.?pitch-1.:(4.-pitch)*.5,0.,1.);
 const double bump=u*u*(3.-2.*u);
 const double factor=extension==Extension::reflectedShort?.75:extension==Extension::reflectedLong?1.5:
     extension==Extension::reflectedAdaptive?1.+.5*bump:1.;
 const double width=std::max(overlap,std::min(desired*factor,span*.75));
 const double pre=(width+overlap)*.5,post=(width-overlap)*.5;
 const double finish=reverse?start:end,begin=reverse?end-overlap:start+overlap,dir=reverse?-1.:1.;
 const double before=(position-finish)*dir,after=(position-begin)*dir;
 const bool inBefore=before<=0.&&before>=-pre,inAfter=after>=0.&&after<=post;
 if(!inBefore&&!inAfter)return false;
 const double x=inBefore?before:after,t=std::clamp((x+pre)/width,0.,1.);
 const float g=extension==Extension::reflectedQuintic?float(t*t*t*(10+t*(-15+6*t))):
    extension==Extension::reflectedLinear?float(t):float(.5-.5*std::cos(3.14159265358979323846*t));
 const auto read=[&](double at){
  auto z=FidelityReader::stereo(left,right,start,end,at,step);
  if(at<start||at>end){
   const double edge=at<start?start:end,dirIn=at<start?1.:-1.,d=std::abs(at-edge);
   // Odd reflection is locally tangent-continuous, unlike constant clamp.
   // Source sample accesses remain inside the requested trim region.
   const auto q=FidelityReader::stereo(left,right,start,end,edge+dirIn*d,step);
   if(extension!=Extension::slopeBlend){
    z[0]+=z[0]-q[0];z[1]+=z[1]-q[1];return z;
   }
   const double dx=std::max(.02,step*.125);
   const auto near=FidelityReader::stereo(left,right,start,end,edge+dirIn*dx,step);
   const float t2=float(std::min(1.,d/(sourceRate*.0005)));
   const float blend=t2*t2*(3.f-2.f*t2);
   for(int c=0;c<2;++c){
    const float reflected=z[c]-q[c];
    // Blend toward an extension of the local tangent, with C1 bounded
    // distance. No hard clamp or unilateral channel gain.
    const double qd=std::min(1.,d/(sourceRate*.0005));
    const float tangent=float(sourceRate*.0005*qd*(1-qd+qd*qd/3)/dx)*(z[c]-near[c]);
    const float delta=reflected+blend*(tangent-reflected);
    z[c]+=delta;
   }
  }
  return z;
 };
 const auto a=read(finish+dir*x),b=read(begin+dir*x);
 value={a[0]+g*(b[0]-a[0]),a[1]+g*(b[1]-a[1])};
 return true;
}
}

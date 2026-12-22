#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
namespace infinity::experiments {
// Original low-rate saw ensemble hypothesis: all sixteen phase trajectories
// remain independent. Between PolyBLEP/wrap events, the weighted saw sum is
// exactly affine in cumulative base phase distance in real arithmetic.
// Double-precision reassociation is not bit-exact; this is a probe, not DSP
// selected in the production engine. Must flush before ANY geometry change.
struct SparseSaw16 {
 std::array<double,16> rate{},inverse{},next{},weight{},sideWeight{};
 std::array<float,16> stereoWeight{};
 double distance=0,nextWrap=0,lastWrap=0,base=0,sideBase=0,slope=0,sideSlope=0,pad=0;
 unsigned frames=0;
 void prepare(const double* phase,const double* ratios,const float* weights,const float* stereo) noexcept {
  distance=0;frames=0;base=sideBase=slope=sideSlope=0;
  nextWrap=std::numeric_limits<double>::infinity();lastWrap=-nextWrap;pad=0;
  for(int i=0;i<16;++i){
   rate[i]=ratios[i];inverse[i]=1./rate[i];next[i]=(1.-phase[i])*inverse[i];weight[i]=weights[i];sideWeight[i]=double(weights[i])*stereo[i];stereoWeight[i]=stereo[i];
   nextWrap=std::min(nextWrap,next[i]);lastWrap=std::max(lastWrap,next[i]-inverse[i]);
   pad=std::max(pad,1.000001e-7/rate[i]); 
   base+=(2.*phase[i]-1.)*weight[i];sideBase+=(2.*phase[i]-1.)*sideWeight[i];
   slope+=2.*rate[i]*weight[i];sideSlope+=2.*rate[i]*sideWeight[i];
  }
 }
 // Reconstruct phase from per-tap wrap time; no shared or discarded tap.
 void flush(double* phase) const noexcept {
  for(int i=0;i<16;++i)phase[i]=std::clamp(1.+(distance-next[i])*rate[i],0.,std::nextafter(1.,0.));
 }
 static float blep(double phase,double step) noexcept {
  const float t=float(phase),w=std::clamp(float(step),.0000001f,.49f);
  if(t<w){const float x=t/w;return x+x-x*x-1.f;}
  if(t>1.f-w){const float x=(t-1.f)/w;return x*x+x+x+1.f;}return 0.f;
 }
 void render(double step,float edge,float level,float width,float& raw,float& side) noexcept {
  // Precondition: phase in [0,1), pitch>0, stationary ratios/weights/stereo,
  // each tap advances less than .5. Bound both interpolation edges. Extra
  // margin covers float conversion in the legacy polyBLEP test.
  distance+=step;++frames;
  const auto guard=std::max(pad,step)*(1.+2.e-6)+2.e-7;
  if(distance+guard<nextWrap&&distance-guard>lastWrap){
   raw+=float((base+distance*slope)*level);side+=float((sideBase+distance*sideSlope)*level*width);
  }else{
   double soon=std::numeric_limits<double>::infinity(),correction=0,sideCorrection=0;
   for(int i=0;i<16;++i){
    double wrap=next[i];
    if(distance>=wrap){
     lastWrap=std::max(lastWrap,wrap);wrap+=inverse[i];next[i]=wrap;
     base-=2.*weight[i];sideBase-=2.*sideWeight[i];
    }
    soon=std::min(soon,wrap);
    // Only calculate the original float BLEP for a tap close enough to
    // either side of its edge. Do not discard any waveform or partial.
    if(edge!=0.f&&(distance+guard>=wrap||distance-guard<=wrap-inverse[i])){
     const double phase=std::clamp(1.+(distance-wrap)*rate[i],0.,std::nextafter(1.,0.));
     const float c=edge*blep(phase,step*rate[i]);
     correction+=double(c)*weight[i];sideCorrection+=double(c)*sideWeight[i];
    }
   }
   nextWrap=soon;
   raw+=float((base+distance*slope-correction)*level);
   side+=float((sideBase+distance*sideSlope-sideCorrection)*level*width);
  }
  // Keep distance bounded and avoid drift from accumulating large absolute time.
  if(frames==512){
   for(auto& v:next)v-=distance;
   nextWrap-=distance;lastWrap-=distance;
   base+=distance*slope;sideBase+=distance*sideSlope;
   distance=0;frames=0;
  }
 }
};
}

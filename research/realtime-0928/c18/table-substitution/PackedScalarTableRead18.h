#pragma once
#include "PackedBuiltinMips.h"
#include <cmath>
namespace infinity::c18 {
// Experimental substitution of immutable table read only. In contrast to
// packedBuiltinPositive, use the existing fallback's phase and accumulation
// expressions without imposing a different contraction policy. This is not
// a production dispatch. For existing full positive top-mip16 keep the old
// PackedMip0 renderer unchanged.
struct PackedFrameRead {
 const PackedBuiltinFrame* first;
 const PackedBuiltinFrame* second;
 float frameMix;
 float sampleMip0Wrapped(double phase) const noexcept {
  const double x=phase*512;
  const int index=int(x),i=index&511;
  const float phaseMix=float(x-index);
  const auto sampleTable=[&](const PackedBuiltinFrame* p){return p->mip[0].sample(i,phaseMix);};
  const float a=sampleTable(first);
  return frameMix==0.f?a:a+(sampleTable(second)-a)*frameMix;
 }
 float sampleWrapped(double phase,float lod) const noexcept {
  const double x=phase*512;
  const int index=int(x),i=index&511;
  const float phaseMix=float(x-index);
  const int low=int(lod);const float lodMix=lod-low;
  const auto sampleTable=[&](const PackedMip0Frame& table){return table.sample(i,phaseMix);};
  const auto frameValue=[&](const PackedBuiltinFrame* ptr){
   const auto* table=ptr->mip.data()+low;
   const float a=sampleTable(*table);
   if(lodMix==0.f)return a;
   return a+(sampleTable(table[1])-a)*lodMix;
  };
  const float a=frameValue(first);
  if(frameMix==0.f)return a;
  return a+(frameValue(second)-a)*frameMix;
 }
};
// Reproduce the actual scalar fallback (including phase update, skip and
// expression order) for independent tests. No per-tap algebra simplification.
template<class Frame> inline void scalarStack(double* phases,const double* rates,const double* logs,
 const float* weights,const float* stereo,int count,double rate,double baseLod,bool allTopMip,
 const Frame& frame,float stackLevel,float width,float& raw,float& rawSide) noexcept {
 const auto renderTap=[&](size_t tap,double& position){
  const double increment=rate*rates[tap];
  position+=increment;
  if(position<0||position>=1)position-=std::floor(position);
  const float level=stackLevel*weights[tap];
  if(level==0||std::abs(increment)>=.5)return;
  const float sample=allTopMip?frame.sampleMip0Wrapped(position):
      frame.sampleWrapped(position,std::clamp(float(baseLod+logs[tap]),0.f,8.f));
  raw+=sample*level;
  if(width>0)rawSide+=sample*level*width*stereo[tap];
 };
 renderTap(0,phases[0]);
 for(size_t tap=1;tap<size_t(count);++tap)renderTap(tap,phases[tap]);
}
}

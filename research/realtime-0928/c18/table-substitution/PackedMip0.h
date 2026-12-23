#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include "BuiltinFrameRead.h"
namespace infinity {
// Exact rounded linear interpolation coefficients for the existing level
// zero bank only. Create once beside the immutable bank, off the callback.
struct alignas(32) PackedMip0Frame {
 std::array<uint64_t,512> points{};
 void prepare(const float* input) noexcept {
  for(int i=0;i<512;++i){
   const float a=input[i],d=input[(i+1)&511]-a;
   uint32_t lo,hi;std::memcpy(&lo,&a,4);std::memcpy(&hi,&d,4);
   points[i]=uint64_t(lo)|(uint64_t(hi)<<32);
  }
 }
 float sample(int i,float frac) const noexcept {
  const uint64_t p=points[size_t(i)];
  const uint32_t lo=uint32_t(p),hi=uint32_t(p>>32);
  float a,d;std::memcpy(&a,&lo,4);std::memcpy(&d,&hi,4);
  return a+frac*d;
 }
};
static_assert(sizeof(PackedMip0Frame)==512*sizeof(uint64_t),"unexpected frame padding");
template<bool Mix>
inline void packedMip0Positive16(double* phases,const double* ratios,const float* weights,const float* stereo,
  double rate,const PackedMip0Frame& first,const PackedMip0Frame& second,float mix,float level,float width,
  float& raw,float& side) noexcept {
 float mid[16],s[16];
 for(int i=0;i<16;++i){
  double p=phases[i]+rate*ratios[i];p-=p>=1.?1.:0.;phases[i]=p;
  const double x=p*512.;const int index=int(x),bin=index&511;
  const float fraction=float(x-index),a=first.sample(bin,fraction);
  const float value=Mix?a+(second.sample(bin,fraction)-a)*mix:a;
  mid[i]=value*(level*weights[i]);s[i]=mid[i]*width*stereo[i];
 }
 // Same original float summation order for both channels.
 for(float v:mid)raw+=v;
 for(float v:s)side+=v;
}
inline void renderPackedMip0Positive16(double* phases,const double* ratios,const float* weights,const float* stereo,
 double rate,const PackedMip0Frame& first,const PackedMip0Frame& second,float frameMix,float level,float width,
 float& raw,float& side) noexcept {
 if(frameMix==0.f)packedMip0Positive16<false>(phases,ratios,weights,stereo,rate,first,second,frameMix,level,width,raw,side);
 else packedMip0Positive16<true>(phases,ratios,weights,stereo,rate,first,second,frameMix,level,width,raw,side);
}
}

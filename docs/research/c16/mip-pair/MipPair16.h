#pragma once
#include <cstddef>
namespace infinity {
// Research only. 9 mip pairs, each padded to 520 phase positions,
// yielding 16-byte samples for adjacent phase positions.
// Pair 8 duplicates its high mip as a safe, never audible guard.
constexpr int pairStride=1040,paddedStride=520;
struct PairFrameRead {const float* first;const float* second;float frameMix;};
void renderMipPair16(double*,const double*,const double*,const float*,const float*,double,double,bool,const PairFrameRead&,float,float,float&,float&) noexcept;
void renderPadded16(double*,const double*,const double*,const float*,const float*,double,double,bool,const PairFrameRead&,float,float,float&,float&) noexcept;
}

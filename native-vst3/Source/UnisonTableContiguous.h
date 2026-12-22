#pragma once
#include "UnisonTableAvx2.h"
// Caller provides 32-byte aligned contiguous double phases: central tap first.
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderTableContiguous(double* phases,const double* rates,const double* logs,
                     const float* weights,const float* stereo,int total,double pitch,double baseLod,bool allTopMip,
                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept;
#endif
}

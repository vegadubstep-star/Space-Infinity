#pragma once
#include "BuiltinFrameRead.h"
#if defined(__x86_64__) || defined(_M_X64)
namespace infinity {
void renderTableAvx2(double& phase,double* extras,const double* rates,const double* logs,
                     const float* weights,const float* stereo,int total,double pitch,double baseLod,bool allTopMip,
                     const BuiltinFrameRead& frame,float level,float width,float& raw,float& rawSide) noexcept;
}
#endif

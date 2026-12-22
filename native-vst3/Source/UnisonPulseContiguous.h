#pragma once
#include "UnisonPulseAvx2.h"
// Caller provides 32-byte aligned contiguous double phases: central tap first.
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderPulseContiguous(double* phases,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double rate,double detuneOffset,
                   float edgeAmount,float stackLevel,float width,bool clean,float& raw,float& rawSide) noexcept;
#endif
}

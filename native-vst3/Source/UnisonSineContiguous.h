#pragma once
#include "UnisonSineAvx2.h"
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderSineContiguous(double* phases,const double* rates,const double* spread,
                   const float* weights,const float* stereo,int total,double rate,double detuneOffset,
                   float stackLevel,float width,bool clean,float& raw,float& rawSide) noexcept;
#endif
}

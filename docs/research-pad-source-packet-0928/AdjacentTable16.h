#pragma once
#include "BuiltinFrameRead.h"
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderAdjacentTable16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;
void preparePadAdjacent16(double*,const double*,const double*,double,double,bool,const BuiltinFrameRead&,float*) noexcept;
void advancePadAdjacent16(double*,const double*,double) noexcept;
void mixPadAdjacent16(const float*,const float*,const float*,float,float,float&,float&) noexcept;
void reconstructPadAdjacent16(float*,const float* const*,const float* const*) noexcept;
#endif
}

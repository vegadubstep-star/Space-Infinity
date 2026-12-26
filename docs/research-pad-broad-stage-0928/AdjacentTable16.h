#pragma once
#include "BuiltinFrameRead.h"
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderAdjacentTable16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;
#endif
}

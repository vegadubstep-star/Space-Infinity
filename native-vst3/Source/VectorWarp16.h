#pragma once
#include "WarpedBuiltinStack.h"
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderVectorWarp16(double*,const double*,const double*,const float*,const float*,
 double,double,int,float,float,bool,float,float,const WarpedFrameRead&,float,float,float&,float&) noexcept;
void guardedLodTest(const double*,float*) noexcept;
void renderVectorWarp16Guarded(double*,const double*,const double*,const float*,const float*,
 double,double,int,float,float,bool,float,float,const WarpedFrameRead&,float,float,float&,float&) noexcept;
#endif
}


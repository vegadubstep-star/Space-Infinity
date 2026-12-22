#pragma once
namespace infinity {
#if defined(__x86_64__) || defined(_M_X64)
void renderPositiveSaw8(double*,const double*,const float*,const float*,double,float,float,float,float&,float&) noexcept;
#endif
}

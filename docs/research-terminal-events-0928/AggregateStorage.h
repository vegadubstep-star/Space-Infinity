#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace warpstudy {struct Shape;}
namespace aggregate {
constexpr int N=128,R=24,Q=256,W=56,K=-24,FIR=56,FK=-25,delay=32;
struct Tables;
struct alignas(32) Stack{
 alignas(32) double phase[16]{};
 // duplicated raw history for contiguous FIR; only one correction ring
 // per summed output, independent of number of active taps.
 alignas(32) float raw[2][2*N]{},cor[2][N]{};
 size_t wraps=0,splits=0,backwards=0;
 static int wrap(int64_t x){return int(uint64_t(x)&(N-1));}
 template<bool FOH,bool Count,bool HasJump> void event(const Tables&,int64_t,double,float,float,float,float);
 void terminalEventFrame(const Tables&,int64_t,const double*,const float*,const float*,int,float);
 static double rawSample(const warpstudy::Shape&,double);
 template<bool FOH,bool Count=false> std::array<float,2> tick(const Tables&,int64_t,const double*,const float*,const float*,int,float,float);
};
}

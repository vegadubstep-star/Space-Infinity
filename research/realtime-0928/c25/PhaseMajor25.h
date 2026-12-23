#pragma once
#include "BuiltinFrameRead.h"
#include <array>
#include <cstddef>
#include <cmath>
#include <algorithm>
namespace infinity::phase25 {
// Original immutable floats, adjacent-phase rounded differences. Each
// (phase, mip) holds [value,delta]. Mip 9 duplicates the terminal mip
// solely to make a four-float load in bounds. 20 floats per phase.
// Two adjacent mip coefficients come from ONE 16-byte load.
struct Frame {
    static constexpr int stride=20;
    std::array<float,512*stride> data{};
    void prepare(const float* src) noexcept {
        for(int phase=0;phase<512;++phase)for(int mip=0;mip<10;++mip){
            const float* p=src+512*std::min(8,mip);
            data[phase*stride+2*mip]=p[phase];
            data[phase*stride+2*mip+1]=p[(phase+1)&511]-p[phase];
        }
    }
};
// Middle-ground packed view (35.5 MB for all 867 original frames) and
// optional four-corner layout (127.8 MB, only independent research).
struct Pair {
    alignas(32) std::array<float,512*9*8> data{};
    void prepare(const float* a,const float* b) noexcept {
        for(int p=0;p<512;++p)for(int m=0;m<9;++m){
            const int j=std::min(m+1,8),q=(p+1)&511;
            float* d=data.data()+8*(p*9+m);
            d[0]=a[m*512+p];d[1]=a[m*512+q]-d[0];
            d[2]=a[j*512+p];d[3]=a[j*512+q]-d[2];
            d[4]=b[m*512+p];d[5]=b[m*512+q]-d[4];
            d[6]=b[j*512+p];d[7]=b[j*512+q]-d[6];
        }
    }
};
// Two adjacent morph frames, with adjacent mip entries contiguous at
// each phase. 16 frame-pairs * 51 shapes = 66,846,720 bytes shared.
// No duplicated low/high mip pairs, one terminal sentinel per phase.
struct CompactPair {
    alignas(32) std::array<float,512*10*4> data{};
    void prepare(const float* a,const float* b) noexcept {
        for(int p=0;p<512;++p)for(int m=0;m<10;++m){
            const int j=std::min(8,m),q=(p+1)&511;
            float* d=data.data()+4*(p*10+m);
            d[0]=a[j*512+p];d[1]=a[j*512+q]-d[0];
            d[2]=b[j*512+p];d[3]=b[j*512+q]-d[2];
        }
    }
};
#if defined(__x86_64__) || defined(_M_X64)
template<int Mode>
#if !defined(_MSC_VER)
__attribute__((target("avx2")))
#endif
void table8(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const Frame*,const Frame*,const Pair*,const CompactPair*,const float*,const float*,float*,float*) noexcept;
#endif
}

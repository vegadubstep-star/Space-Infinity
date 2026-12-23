#pragma once
#include "NoteContinuation22.h"
#include "BuiltinFrameRead.h"
#include <array>
#include <cstddef>
#include <cassert>
namespace infinity::tile23 {
struct PreparedPositivePair {
    size_t slot;
    tile22::NoteContinuation post;
    double freq;
    std::array<double,2> rate,lod;
    std::array<float,2> stackLevel,width,amount;
    std::array<bool,2> top;
};
struct PositiveStackView {
    const double* ratios;
    const double* logs;
    const float* weights;
    const float* stereo;
    BuiltinFrameRead frame;
    bool saw;
};
// Every frame and both stacks must already have passed the C17 positive
// 16-tap guard. The two stacks retain different histories. No change to
// interpolation, phase advancement or ordered floating point summation.
// 'post' must use ONLY that oscillator's note-local histories and immutable
// frame controls; A's returned accumulator becomes B's input.
#if defined(__x86_64__) || defined(_M_X64)
// Compiled in the AVX2 translation unit, never from the default/ARM
// translation unit. Caller must have performed runtime CPU dispatch.
void renderPreparedStack(double* phases,int count,size_t osc,const PositiveStackView& bank,
    PreparedPositivePair* frames,float* before,float* beforeSide) noexcept;
template<class Voice,class Post>
void renderPreparedPair(Voice& v,int count,const std::array<PositiveStackView,2>& bank,
    PreparedPositivePair* frames,Post&& post) noexcept {
    assert(count>0&&count<=8);
    for(size_t osc=0;osc<2;++osc){
        float before[8],beforeSide[8];
        renderPreparedStack(osc==0?v.phaseA.data():v.phaseB.data(),count,osc,bank[osc],frames,before,beforeSide);
        for(int t=0;t<count;++t)post(osc,t,frames[t],before[t],beforeSide[t]);
    }
}
#endif
}

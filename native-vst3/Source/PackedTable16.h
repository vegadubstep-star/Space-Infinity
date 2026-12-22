#pragma once
#include <cstdint>
namespace infinity {
struct PackedFrameRead {const uint64_t* first;const uint64_t* second;float frameMix;};
#if defined(__x86_64__) || defined(_M_X64)
void renderPackedTable16(double*,const double*,const double*,const float*,const float*,double,double,bool,const PackedFrameRead&,float,float,float&,float&) noexcept;
void renderPackedTable16Scalar(double*,const double*,const double*,const float*,const float*,double,double,bool,const PackedFrameRead&,float,float,float&,float&) noexcept;
void renderPositiveSawNotePacket8(double* const phases[8],const double* ratios,
    const float* weights,const float* stereo,const double* pitch,const float* level,
    const float* width,float* raw,float* rawSide) noexcept;
void renderPackedNotePacket8(double* const phases[8],const double* rates,const double* logs,
    const float* weights,const float* stereo,const double* pitch,const double* baseLod,
    bool allTopMip,const PackedFrameRead& frame,const float* level,const float* width,
    float* raw,float* rawSide) noexcept;
#endif
}

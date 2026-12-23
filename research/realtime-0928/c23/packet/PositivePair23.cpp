#include "PositivePair23.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "AdjacentTable16.h"
#include "TableTime21.h"
#include "TransposeTime20.h"
#include "PositiveSaw.h"
namespace infinity::tile23 {
void renderPreparedStack(double* phases,int count,size_t osc,const PositiveStackView& b,
    PreparedPositivePair* frames,float* before,float* beforeSide) noexcept {
    if(count==8){
        float raw[8],side[8],level[8],width[8];
        double rate[8],lod[8];bool top[8];
        for(int t=0;t<count;++t){
            const auto& f=frames[t];before[t]=raw[t]=f.post.raw;beforeSide[t]=side[t]=f.post.rawSide;
            rate[t]=f.rate[osc];lod[t]=f.lod[osc];top[t]=f.top[osc];
            level[t]=f.stackLevel[osc];width[t]=f.width[osc];
        }
        if(b.saw)temporal::transposeGroupSaw8<8>(phases,b.ratios,b.weights,b.stereo,rate,1.f,level,width,raw,side);
        else tableTime8<false>(phases,b.ratios,b.logs,b.weights,b.stereo,rate,lod,top,b.frame,level,width,raw,side);
        for(int t=0;t<count;++t){
            auto& f=frames[t];f.post.raw=raw[t];f.post.rawSide=side[t];
        }
    }else for(int t=0;t<count;++t){
        auto& f=frames[t];auto& raw=f.post.raw;auto& side=f.post.rawSide;
        before[t]=raw;beforeSide[t]=side;
        if(b.saw)renderPositiveSaw16(phases,b.ratios,b.weights,b.stereo,f.rate[osc],1.f,f.stackLevel[osc],f.width[osc],raw,side);
        else renderAdjacentTable16(phases,b.ratios,b.logs,b.weights,b.stereo,f.rate[osc],f.lod[osc],f.top[osc],b.frame,f.stackLevel[osc],f.width[osc],raw,side);
    }
}
}
#endif

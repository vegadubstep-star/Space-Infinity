#pragma once
#include "GinWavetableCore.h"
#include "GroupMajorFrame.h"
// Independent source source-to-note tile. The original downstream stage
// consumes the exact chronological per-age source. Every tap is included.
namespace gingraft {
struct alignas(32) SourceTile {
    float mid[2][par::maxFrames][8]{},side[2][par::maxFrames][8]{};
    uint64_t evaluated=0,vectorEvaluated=0;
    template<bool simd>
    void prepare(const TableBank& bank,groupmajorcore::Input& in,
                 const Detune* detune,const int* midi,int voices) noexcept {
        for(int j=0;j<8;++j){
            int n=0;
            while(n<in.count&&(in.packed[n].group.active&(1<<j)))++n;
            for(int k=n;k<in.count;++k)assert(!(in.packed[k].group.active&(1<<j)));
            if(n==0)continue;
            const double upperNote=midi[j]+2.01;
            const double upperRate=440.*std::exp2((upperNote-69.)/12.)/bank.rate;
            for(int o=0;o<2;++o){
                // Saw A, Gin square B. No third-party wavetable assets.
                // Wave family is an explicit new dry-engine mode. The
                // original waveform path and legacy presets are untouched.
                const auto& table=bank.select(o,upperNote);
                alignas(32) float l[par::maxFrames]{},r[par::maxFrames]{};
                for(int t=0;t<voices;++t){
                    auto& phase=in.states[j].phase.p[o][t];
                    int k=0;
                    if constexpr(simd){
                        for(;k+8<=n;k+=8){
                            alignas(32) float p[8],lg[8],rg[8];
                            for(int x=0;x<8;++x){
                                const auto& f=in.packed[k+x].group;
                                const auto& u=detune[k+x];
                                const double delta=f.pitch.rate[j]*u.ratio[t];
                                assert(delta>=0&&delta<=upperRate&&delta<1);
                                p[x]=float(phase);phase=advance(phase,delta);
                                lg[x]=f.gain[o].v[j]*(1.f-u.pan[t])/u.gain;
                                rg[x]=f.gain[o].v[j]*(1.f+u.pan[t])/u.gain;
                            }
                            const auto sample=read8(table,p);
                            _mm256_store_ps(l+k,_mm256_add_ps(_mm256_load_ps(l+k),_mm256_mul_ps(sample,_mm256_load_ps(lg))));
                            _mm256_store_ps(r+k,_mm256_add_ps(_mm256_load_ps(r+k),_mm256_mul_ps(sample,_mm256_load_ps(rg))));
                            vectorEvaluated+=8;
                        }
                    }
                    for(;k<n;++k){
                        const auto& f=in.packed[k].group;const auto& u=detune[k];
                        const double delta=f.pitch.rate[j]*u.ratio[t];
                        assert(delta>=0&&delta<=upperRate&&delta<1);
                        const auto sample=read(table,phase);phase=advance(phase,delta);
                        l[k]+=sample*(f.gain[o].v[j]*(1.f-u.pan[t])/u.gain);
                        r[k]+=sample*(f.gain[o].v[j]*(1.f+u.pan[t])/u.gain);
                    }
                    evaluated+=n;
                }
                for(int k=0;k<n;++k){
                    mid[o][k][j]=.5f*(l[k]+r[k]);side[o][k][j]=.5f*(l[k]-r[k]);
                }
            }
        }
    }
};
}

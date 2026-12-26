#pragma once
#include "GinWavetableCore.h"
#include "GroupMajorFrame.h"
// Independent source source-to-note tile. The original downstream stage
// consumes the exact chronological per-age source. Every tap is included.
namespace gingraft {
struct alignas(32) SourceTile {
    float mid[2][par::maxFrames][8]{},side[2][par::maxFrames][8]{};
    uint64_t evaluated=0,vectorEvaluated=0;
    // Each tap has an independent double phase. Vectorise across all eight
    // taps rather than time, preserve the original rounded ascending tap
    // accumulation and store canonical phases only once per note per tile.
    void prepareTapLanes(const TableBank& bank,groupmajorcore::Input& in,
                         const Detune* detune,const int* midi,const float (*leftWeight)[8]=nullptr,const float (*rightWeight)[8]=nullptr) noexcept {
        const auto one=_mm256_set1_pd(1.);
        const auto fone=_mm256_set1_ps(1.f);
        for(int j=0;j<8;++j){
            int n=0;
            while(n<in.count&&(in.packed[n].group.active&(1<<j)))++n;
            for(int k=n;k<in.count;++k)assert(!(in.packed[k].group.active&(1<<j)));
            if(!n)continue;
            const double upperNote=midi[j]+2.01;
            const double upperRate=440.*std::exp2((upperNote-69.)/12.)/bank.rate;
            for(int o=0;o<2;++o){
                const auto& table=bank.select(o,upperNote);
                auto& ph=in.states[j].phase.p[o];
                auto a=_mm256_loadu_pd(ph.data()),b=_mm256_loadu_pd(ph.data()+4);
                for(int k=0;k<n;++k){
                    const auto& f=in.packed[k].group;
                    const auto& u=detune[k];
                    const auto rate=_mm256_set1_pd(f.pitch.rate[j]);
                    const auto d0=_mm256_mul_pd(rate,_mm256_loadu_pd(u.ratio.data()));
                    const auto d1=_mm256_mul_pd(rate,_mm256_loadu_pd(u.ratio.data()+4));
                    assert(_mm256_movemask_pd(_mm256_cmp_pd(d0,_mm256_set1_pd(upperRate),_CMP_GT_OQ))==0);
                    assert(_mm256_movemask_pd(_mm256_cmp_pd(d1,_mm256_set1_pd(upperRate),_CMP_GT_OQ))==0);
                    alignas(32) float p[8],left[8],right[8];
                    _mm_store_ps(p,_mm256_cvtpd_ps(a));
                    _mm_store_ps(p+4,_mm256_cvtpd_ps(b));
                    a=_mm256_add_pd(a,d0);b=_mm256_add_pd(b,d1);
                    a=_mm256_sub_pd(a,_mm256_and_pd(one,_mm256_cmp_pd(a,one,_CMP_GE_OQ)));
                    b=_mm256_sub_pd(b,_mm256_and_pd(one,_mm256_cmp_pd(b,one,_CMP_GE_OQ)));
                    const auto sample=read8(table,p);
                    const auto pan=_mm256_loadu_ps(u.pan.data()),gain=_mm256_set1_ps(f.gain[o].v[j]),den=_mm256_set1_ps(u.gain);
                    if(leftWeight){
                        _mm256_store_ps(left,_mm256_mul_ps(sample,_mm256_mul_ps(gain,_mm256_loadu_ps(leftWeight[k]))));
                        _mm256_store_ps(right,_mm256_mul_ps(sample,_mm256_mul_ps(gain,_mm256_loadu_ps(rightWeight[k]))));
                    }else{
                        _mm256_store_ps(left,_mm256_mul_ps(sample,_mm256_div_ps(_mm256_mul_ps(gain,_mm256_sub_ps(fone,pan)),den)));
                        _mm256_store_ps(right,_mm256_mul_ps(sample,_mm256_div_ps(_mm256_mul_ps(gain,_mm256_add_ps(fone,pan)),den)));
                    }
                    float l=0,r=0;
                    for(int t=0;t<8;++t){l+=left[t];r+=right[t];}
                    mid[o][k][j]=.5f*(l+r);side[o][k][j]=.5f*(l-r);
                }
                _mm256_storeu_pd(ph.data(),a);_mm256_storeu_pd(ph.data()+4,b);
                evaluated+=uint64_t(n)*8;vectorEvaluated+=uint64_t(n)*8;
            }
        }
    }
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

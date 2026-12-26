#pragma once
#include "GinSourceTile.h"
namespace gingraft {
// Full-cohort source, all eight independent notes in one vector. The mixing
// order per note is still ascending individual taps, not a horizontal sum.
// Phase is double and chronological, each note can select a different band.
// No callback allocation, shared scratch, worker or extrapolated future age.
struct StereoVector {__m256 mid,side;};
struct alignas(32) CohortSource {
    const TableBank& bank;
    const int taps;
    alignas(32) double phase[2][tapsMax][8]{};
    alignas(32) int offset[2][8]{};
    alignas(32) double upperRate[8]{};
    CohortSource(const TableBank& b,const groupmajorcore::Input& in,const int* midi,int voices) noexcept:bank(b),taps(voices){
        for(int j=0;j<8;++j){
            const double upperNote=midi[j]+2.01;
            upperRate[j]=440.*std::exp2((upperNote-69.)/12.)/bank.rate;
            for(int o=0;o<2;++o){
                offset[o][j]=bank.selectIndex(o,upperNote)*(tableSize+1);
                for(int t=0;t<taps;++t)phase[o][t][j]=in.states[j].phase.p[o][t];
            }
        }
    }
    void commit(std::array<par::Voice,8>& v) const noexcept {
        for(int o=0;o<2;++o)for(int t=0;t<taps;++t)for(int j=0;j<8;++j)v[j].phase.p[o][t]=phase[o][t][j];
    }
    StereoVector step(int osc,const groupmajorcore::Group& fr,const Detune& u,
                             const float* lw,const float* rw) noexcept {
        const auto oneD=_mm256_set1_pd(1.);const auto one=_mm256_set1_ps(1.f);
        const auto rateA=_mm256_load_pd(fr.pitch.rate),rateB=_mm256_load_pd(fr.pitch.rate+4);
        const auto maxA=_mm256_load_pd(upperRate),maxB=_mm256_load_pd(upperRate+4);
        const auto gain=_mm256_load_ps(fr.gain[osc].v),den=_mm256_set1_ps(u.gain);
        const auto base=_mm256_load_si256(reinterpret_cast<const __m256i*>(offset[osc]));
        auto l=_mm256_setzero_ps(),r=_mm256_setzero_ps();
        constexpr float almostOne=1.f-std::numeric_limits<float>::epsilon();
        for(int t=0;t<taps;++t){
            auto a=_mm256_load_pd(phase[osc][t]),b=_mm256_load_pd(phase[osc][t]+4);
            const auto ratio=_mm256_set1_pd(u.ratio[t]);
            const auto da=_mm256_mul_pd(rateA,ratio),db=_mm256_mul_pd(rateB,ratio);
            assert(_mm256_movemask_pd(_mm256_cmp_pd(da,maxA,_CMP_GT_OQ))==0);
            assert(_mm256_movemask_pd(_mm256_cmp_pd(db,maxB,_CMP_GT_OQ))==0);
            auto p=_mm256_castps128_ps256(_mm256_cvtpd_ps(a));
            p=_mm256_insertf128_ps(p,_mm256_cvtpd_ps(b),1);
            p=_mm256_mul_ps(_mm256_min_ps(p,_mm256_set1_ps(almostOne)),_mm256_set1_ps(tableSize));
            const auto i=_mm256_cvttps_epi32(p);
            const auto frac=_mm256_sub_ps(p,_mm256_cvtepi32_ps(i));
            const auto idx=_mm256_add_epi32(base,i);
            const auto x=_mm256_i32gather_ps(bank.contiguous.data(),idx,4);
            const auto y=_mm256_i32gather_ps(bank.contiguous.data(),_mm256_add_epi32(idx,_mm256_set1_epi32(1)),4);
            const auto sample=_mm256_add_ps(_mm256_mul_ps(x,_mm256_sub_ps(one,frac)),_mm256_mul_ps(y,frac));
            a=_mm256_add_pd(a,da);b=_mm256_add_pd(b,db);
            a=_mm256_sub_pd(a,_mm256_and_pd(oneD,_mm256_cmp_pd(a,oneD,_CMP_GE_OQ)));
            b=_mm256_sub_pd(b,_mm256_and_pd(oneD,_mm256_cmp_pd(b,oneD,_CMP_GE_OQ)));
            _mm256_store_pd(phase[osc][t],a);_mm256_store_pd(phase[osc][t]+4,b);
            __m256 lg,rg;
            if(lw){lg=_mm256_mul_ps(gain,_mm256_set1_ps(lw[t]));rg=_mm256_mul_ps(gain,_mm256_set1_ps(rw[t]));}
            else{
                const auto pan=_mm256_set1_ps(u.pan[t]);
                lg=_mm256_div_ps(_mm256_mul_ps(gain,_mm256_sub_ps(one,pan)),den);
                rg=_mm256_div_ps(_mm256_mul_ps(gain,_mm256_add_ps(one,pan)),den);
            }
            l=_mm256_add_ps(l,_mm256_mul_ps(sample,lg));
            r=_mm256_add_ps(r,_mm256_mul_ps(sample,rg));
        }
        return {_mm256_mul_ps(_mm256_set1_ps(.5f),_mm256_add_ps(l,r)),
                _mm256_mul_ps(_mm256_set1_ps(.5f),_mm256_sub_ps(l,r))};
    }
};
}

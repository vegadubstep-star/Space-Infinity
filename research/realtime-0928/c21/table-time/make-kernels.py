from pathlib import Path
p=Path('AdjacentTable16.cpp').read_text()
# Generate a research-only identical copy except for read strategy; original preserved.
scalar=r'''
inline __m256 directTableInterpolation(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    alignas(32) int xi[8],yi[8];
    _mm256_store_si256(reinterpret_cast<__m256i*>(xi),x);
    _mm256_store_si256(reinterpret_cast<__m256i*>(yi),y);
    const auto a=_mm256_setr_ps(ptr[xi[0]],ptr[xi[1]],ptr[xi[2]],ptr[xi[3]],ptr[xi[4]],ptr[xi[5]],ptr[xi[6]],ptr[xi[7]]);
    const auto b=_mm256_setr_ps(ptr[yi[0]],ptr[yi[1]],ptr[yi[2]],ptr[yi[3]],ptr[yi[4]],ptr[yi[5]],ptr[yi[6]],ptr[yi[7]]);
    return _mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a)));
}
'''
# Raw original math exact, two reads safely use wrapped y at every lane.
prefix=p[:p.index('#if defined(_MSC_VER)\n__declspec(noinline)')]
# C20 transpose header supplies same time-ordered reductions.
prefix=prefix.replace('#include "AdjacentTable16.h"','#include "TableTime21.h"\n#include "TransposeTime20.h"')
prefix += '#if !defined(_MSC_VER)\n__attribute__((target("avx2"),always_inline))\n#endif\n'+scalar
prefix += '''
template<bool Scalar>
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 interp21(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    if constexpr(Scalar)return directTableInterpolation(ptr,x,y,frac);
    else return adjTableInterpolation(ptr,x,y,frac);
}
'''
# direct existing sample-major kernel drop-in; only address gathering differs
body=p[p.index('#if defined(_MSC_VER)\n__declspec(noinline)'):p.rindex('}\n#endif')]
direct=body.replace('renderAdjacentTable16','renderDirectTable16').replace('adjTableInterpolation(', 'interp21<true>(')
# grouped kernel retains phase, weights/rates/logs per group over eight time slots.
inner=body[body.index('        const auto pa='):body.index('        const auto gains=')]
inner=inner.replace('allTopMip','allTopMip[t]').replace('adjTableInterpolation(', 'interp21<Scalar>(').replace('_mm256_loadu_pd(logs+i)','logA').replace('_mm256_loadu_pd(logs+i+4)','logB')
trans=r'''
template<bool Scalar>
#if !defined(_MSC_VER)
__attribute__((target("avx2"),noinline))
#endif
void tableTime8(double* phases,const double* rates,const double* logs,const float* weights,const float* stereo,
    const double* pitch,const double* lods,const bool* allTopMip,const BuiltinFrameRead& frame,
    const float* level,const float* width,float* raw,float* rawSide) noexcept {
    const auto one=_mm256_set1_pd(1.);const auto fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<16;i+=8){
        auto a=_mm256_load_pd(phases+i),b=_mm256_load_pd(phases+i+4);
        const auto rA=_mm256_loadu_pd(rates+i),rB=_mm256_loadu_pd(rates+i+4);
        const auto logA=_mm256_loadu_pd(logs+i),logB=_mm256_loadu_pd(logs+i+4);
        const auto wgt=_mm256_loadu_ps(weights+i),st=_mm256_loadu_ps(stereo+i);
        __m256 m[8],s[8];
        for(int t=0;t<8;++t){
            const auto pitch4=_mm256_set1_pd(pitch[t]),base4=_mm256_set1_pd(lods[t]);
            const auto stepA=_mm256_mul_pd(pitch4,rA),stepB=_mm256_mul_pd(pitch4,rB);
            a=_mm256_add_pd(a,stepA);b=_mm256_add_pd(b,stepB);
            a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
            b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
''' + inner + r'''
            m[t]=_mm256_mul_ps(value,_mm256_mul_ps(_mm256_set1_ps(level[t]),wgt));
            s[t]=_mm256_mul_ps(_mm256_mul_ps(m[t],_mm256_set1_ps(width[t])),st);
        }
        _mm256_storeu_ps(raw,temporal::sumTranspose8(m,_mm256_loadu_ps(raw)));
        _mm256_storeu_ps(rawSide,temporal::sumTranspose8(s,_mm256_loadu_ps(rawSide)));
        _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
    }
}
template void tableTime8<false>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const float*,const float*,float*,float*) noexcept;
template void tableTime8<true>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const float*,const float*,float*,float*) noexcept;
'''
Path('TableTime21.cpp').write_text(prefix+direct+trans+'}\n#endif\n')

#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace infinity::compactmip {
// Diagnostic clean triangle and authored harmonic families only.
// Original normalized table spectrum, same phase and gain; no new harmonics.
// Half-octave bandwidths, exact 512-grid decimation, five periodic guards.
inline constexpr std::array<int,16> caps{256,181,128,90,64,45,32,22,16,11,8,5,4,3,2,1};
constexpr int size(int cap) noexcept {
    int n=64;while(n<512&&n<cap*16)n*=2;return n;
}
struct Layout {
    std::array<int,16> lengths{}, offsets{};
    std::array<double,16> starts{}, ends{}, invRanges{};
    int stride=0;
    constexpr Layout() {
        for(int i=0;i<16;++i) {
            lengths[i]=size(caps[i]);offsets[i]=stride;stride+=lengths[i]+5;
            starts[i]=.48/(i?caps[i-1]:322);
            ends[i]=.48/caps[i];invRanges[i]=1./(ends[i]-starts[i]);
        }
    }
};
inline constexpr Layout layout{};
inline constexpr int families=16;
inline int family(int wave) noexcept {return wave==3?0:wave>=37&&wave<=51?wave-36:-1;}
struct Band {int lower;float mix;};
inline Band band(double step) noexcept {
    // Select by a fixed bounded binary search (no per-tap libm).
    // Blend linearly in increment, not pitch; each old band is fully faded
    // out before any harmonic exceeds .48 cycles/sample.
    int lo=0,hi=15;
    while(lo<hi){const int m=(lo+hi)/2;if(step<layout.ends[m])hi=m;else lo=m+1;}
    if(lo==15||step<=layout.starts[lo])return {lo,0.f};
    return {lo,float((step-layout.starts[lo])*layout.invRanges[lo])};
}
// The cached hint cannot select a different tier: prove the entire
// positive range satisfies the exact binary-search interval first.
inline int commonTier(double lower,double upper,int& hint) noexcept {
    if(hint>=0&&(hint==0||lower>=layout.ends[hint-1])&&(hint==15||upper<layout.ends[hint]))return hint;
    const auto lo=band(lower),hi=band(upper);
    hint=lo.lower;
    return lo.lower==hi.lower?lo.lower:-1;
}
inline void fill(float* dst,const float* original,int n) noexcept {
    const int stride=512/n;
    for(int i=-2;i<n+3;++i)dst[i+2]=original[(i&(n-1))*stride];
}
inline float six(const float* guarded,int n,double phase) noexcept {
    // Six-point Lagrange factored by symmetric pairs around f=.5.
    const double x=phase*n;const int i=int(x);
    const float t=float(x-i)-.5f,z=t*t;
    const auto* s=guarded+i;
    const float a=s[0],b=s[1],c=s[2],d=s[3],e=s[4],f=s[5];
    const float k0=(z-2.25f)*(z-6.25f)*(1.f/12.f);
    const float k1=-(z-.25f)*(z-6.25f)*(1.f/8.f);
    const float k2=(z-.25f)*(z-2.25f)*(1.f/24.f);
    return .5f*((c+d)*k0+(b+e)*k1+(a+f)*k2+
        t*((d-c)*2.f*k0+(e-b)*(2.f/3.f)*k1+(f-a)*.4f*k2));
}
inline float sampleBand(const float* bank,double phase,Band b) noexcept {
    const int j=b.lower;
    const float first=six(bank+layout.offsets[j],layout.lengths[j],phase);
    if(b.mix==0.f)return first;
    const float second=six(bank+layout.offsets[j+1],layout.lengths[j+1],phase);
    return first+b.mix*(second-first);
}
inline float sample(const float* bank,double phase,double increment) noexcept {
    const double step=std::abs(increment);if(step>=.5)return 0.f;
    if(phase<0.||phase>=1.)phase-=std::floor(phase);
    return sampleBand(bank,phase,band(step));
}
inline float frameSample(const float* bank,double phase,double increment,float scan) noexcept {
    const double step=std::abs(increment);if(step>=.5)return 0.f;
    if(phase<0.||phase>=1.)phase-=std::floor(phase);
    const auto b=band(step);
    const float fp=scan*16.f;const int frame=int(fp)<15?int(fp):15;
    const float mix=fp-frame;
    const float first=sampleBand(bank+frame*layout.stride,phase,b);
    if(mix==0.f)return first;
    const float second=sampleBand(bank+(frame+1)*layout.stride,phase,b);
    return first+mix*(second-first);
}
#if defined(__x86_64__) || defined(_M_X64)
void renderPositiveStack16Avx2(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed=false) noexcept;
void renderWide(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed=false) noexcept;
void renderDirect(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed=false) noexcept;
#endif
}

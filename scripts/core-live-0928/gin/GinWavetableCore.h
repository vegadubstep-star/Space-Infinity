#pragma once
/*
 * Adapted from GIN by Roland Rabien (c) 2018-2026, BSD-3-Clause.
 * Pinned b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53:
 * gin_dsp/dsp/gin_oscillators.h: VoicedStereoOscillator::processAdding
 * gin_dsp/dsp/gin_wtoscillators.h: WTOscillator::processAddingSimple
 * gin_dsp/dsp/gin_bandlimitedlookuptable.h/.cpp: wrapped linear read,
 * note-indexed tables and additive saw/pulse formulas.
 * See LICENSE-GIN.txt. No upstream presets, samples, UI or other assets.
 *
 * Infinity adaptation: fixed-size scratch, original sample-accurate age tape,
 * double phase recurrence, vector adjacent lookup, conservative table pitch
 * bound, independent L/R sums; no locks, shared random, runtime allocation,
 * or control jumps at callback boundaries. No claim of bit-identical Gin
 * because phase precision, table harmonic cap and continuous automation differ.
 */
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <immintrin.h>
#include <limits>
namespace gingraft {
constexpr int tableSize=2048,bands=22,notesPerTable=6,tapsMax=8;
constexpr float pi=3.14159265358979323846f;
using Table=std::array<float,tableSize+1>;
struct TableBank {
    // Immutable after preparation, fixed storage. SawUp and square
    // use Gin's original phase convention, intentionally not legacy BLEP.
    std::array<std::array<Table,bands>,2> data{};
    // Flat immutable mirror for safe gather across independently selected bands.
    std::array<float,2*bands*(tableSize+1)> contiguous{};
    double rate;
    explicit TableBank(double r):rate(r) {
        // Shared basis for all note bands. Truncate at table Nyquist
        // as well as actual internal Nyquist (Gin function adapted).
        std::array<double,bands> top{};
        for(int j=0;j<bands;++j)top[j]=440.*std::exp2((double((j+1)*notesPerTable)+.5-69.)/12.);
        for(int i=0;i<tableSize;++i){
            std::array<float,bands> saw{},square{};
            const float phase=float(i)/tableSize;
            const float angle=phase*2*pi;
            float sumSaw=0,sumSquare=0;
            int b=bands-1;
            for(int k=1;k<=tableSize/2;++k){
                while(b>=0&&(k>=tableSize/2||!(top[b]*k<rate/2))){
                    saw[b]=-2.f/pi*sumSaw;square[b]=4.f/pi*sumSquare;--b;
                }
                if(b<0)break;
                const float f=float(k);
                const float s=std::sin(f*angle)/f;
                sumSaw+=(k%2==0?1.f:-1.f)*s;
                if(k%2)sumSquare+=s;
            }
            for(int j=0;j<bands;++j){data[0][j][i]=saw[j];data[1][j][i]=square[j];}
        }
        for(auto& wave:data)for(auto& table:wave)table[tableSize]=table[0];
        for(int w=0;w<2;++w)for(int b=0;b<bands;++b)
            std::copy(data[w][b].begin(),data[w][b].end(),contiguous.begin()+size_t(w*bands+b)*(tableSize+1));
    }
    int selectIndex(int wave,double upperNote)const noexcept {
        return wave*bands+std::clamp(int((upperNote-.5)/notesPerTable),0,bands-1);
    }
    const Table& select(int wave,double upperNote)const noexcept {
        // Conservative mip chosen once per note, covering maximum supported
        // modulation and total detune. No spectral transition within a note.
        const int index=std::clamp(int((upperNote-.5)/notesPerTable),0,bands-1);
        return data[size_t(wave)][size_t(index)];
    }
};
struct Detune {
    std::array<double,tapsMax> ratio{};
    std::array<float,tapsMax> pan{};
    float gain=1;
    // Literal evenly-spaced note/pan distribution and sqrt normalization
    // from GIN VoicedStereoOscillator. Separate per-age ratio and pan lets
    // all independent notes share one prepared global detune packet.
    static Detune make(int voices,float semitones,float spread) noexcept {
        assert(voices>=1&&voices<=tapsMax);
        Detune out;
        if(voices==1){out.ratio[0]=1;return out;}
        const float baseNote=-semitones/2;
        const float noteDelta=semitones/(voices-1);
        const float basePan=-spread;
        const float panDelta=spread*2/(voices-1);
        out.gain=float(std::sqrt(voices));
        for(int i=0;i<voices;++i){
            out.ratio[i]=std::exp2(double(baseNote+noteDelta*i)/12.);
            out.pan[i]=std::clamp(basePan+panDelta*i,-1.f,1.f);
        }
        return out;
    }
};
inline float read(const Table& table,double phase) noexcept {
    constexpr float almostOne=1.f-std::numeric_limits<float>::epsilon();
    const float p=std::min(almostOne,float(phase))*tableSize;
    const int pos=std::min(int(p),tableSize-1);
    const float frac=p-pos;
    return table[size_t(pos)]*(1.f-frac)+table[size_t(pos+1)]*frac;
}
inline __m256 read8(const Table& table,const float* phase) noexcept {
    constexpr float almostOne=1.f-std::numeric_limits<float>::epsilon();
    const auto p=_mm256_mul_ps(_mm256_min_ps(_mm256_set1_ps(almostOne),_mm256_loadu_ps(phase)),_mm256_set1_ps(tableSize));
    const auto pos=_mm256_cvttps_epi32(p);
    const auto frac=_mm256_sub_ps(p,_mm256_cvtepi32_ps(pos));
    const auto a=_mm256_i32gather_ps(table.data(),pos,4);
    const auto b=_mm256_i32gather_ps(table.data(),_mm256_add_epi32(pos,_mm256_set1_epi32(1)),4);
    return _mm256_add_ps(_mm256_mul_ps(a,_mm256_sub_ps(_mm256_set1_ps(1),frac)),_mm256_mul_ps(b,frac));
}
inline double advance(double phase,double delta) noexcept {
    phase+=delta;
    if(phase>=1)phase-=1;
    return phase;
}
}

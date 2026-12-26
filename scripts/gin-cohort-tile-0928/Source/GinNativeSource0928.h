#pragma once
/*
 * Scoped source adapter for the actual Space Infinity voice engine.
 * Adapted from GIN by Roland Rabien (c) 2018-2026, BSD-3-Clause,
 * b9a3fd448201f1ba87a4bd159eeedd8a1c92ac53. See LICENSE-GIN.txt.
 * No upstream samples, presets, branding or shared runtime scratch.
 * New explicit source only, never replace legacy project state silently.
 */
#include "GinActualMath0928.h"
#include <array>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
namespace infinity::gin0928 {
constexpr int tableSize=2048,bands=23,notesPerTable=6,maxTaps=8,shapes=4;
constexpr float pi=3.14159265358979323846f;
using Table=std::array<float,tableSize+1>;
struct Bank {
    // Single immutable storage, prepared at actual internal rate OFF audio.
    std::array<std::array<Table,bands>,shapes> tables{};
    // A single standard-array gather base. Built off callback from the very
    // same scalar tables; no out-of-subobject pointer arithmetic.
    std::array<float,shapes*bands*(tableSize+1)> flat{};
    std::array<double,bands> threshold{};
    const float* gatherBase() const noexcept {return flat.data();}
    static constexpr int offset(int shape,int band) noexcept {
        return (shape*bands+band)*(tableSize+1);
    }
    math::TanhTable tanhTable;
    double rate;
    explicit Bank(double r):rate(r){
        for(int j=0;j<bands-1;++j)threshold[j]=440.*std::exp2((double((j+1)*notesPerTable)+.5-69.)/12.)/rate;
        threshold[bands-1]=std::nextafter(.5,0.);
        for(int i=0;i<tableSize;++i){
            const float angle=float(i)/tableSize*2*pi;
            float saw=0,square=0,triangle=0,sine=0;int b=bands-1;
            for(int k=1;k<=tableSize/2;++k){
                while(b>=0&&(k>=tableSize/2||!(threshold[b]*k<.5))){
                    tables[0][b][i]=-2.f/pi*saw;tables[1][b][i]=4.f/pi*square;
                    // New explicit source shapes: sinusoidal and odd-harmonic
                    // triangle. Same conservative bands, normalization and
                    // wrap as saw/pulse. Leave saw/square arithmetic unchanged.
                    tables[2][b][i]=sine;
                    tables[3][b][i]=8.f/(pi*pi)*triangle;--b;
                }
                if(b<0)break;
                const float x=std::sin(float(k)*angle)/float(k);
                saw+=(k%2==0?1.f:-1.f)*x;if(k%2)square+=x;
                if(k==1)sine=x;
                if(k%2)triangle+=(k%4==1?1.f:-1.f)*x/float(k);
            }
        }
        for(auto& wave:tables)for(auto& table:wave)table[tableSize]=table[0];
        for(int w=0;w<shapes;++w)for(int b=0;b<bands;++b)
            std::copy(tables[w][b].begin(),tables[w][b].end(),flat.begin()+offset(w,b));
    }
    struct Read {const Table* a;const Table* b;float fraction;};
    // Both participating tables are conservative for current fastest tap.
    // At each threshold the next band starts with the *same* table as the
    // prior band's end, avoiding hard spectral switches during automation.
    Read read(int shape,double fastest,int& hint)const noexcept{
        int i=std::clamp(hint,0,bands-1);
        while(i>0&&fastest<=threshold[i-1])--i;
        while(i+1<bands&&fastest>threshold[i])++i;
        hint=i;
        const int next=std::min(i+1,bands-1);
        float fraction=0;
        if(i!=next&&i>0)fraction=float(std::clamp((fastest-threshold[i-1])/(threshold[i]-threshold[i-1]),0.,1.));
        // First band fade starts at zero rate; continuity at first threshold.
        if(i==0&&next!=i)fraction=float(std::clamp(fastest/threshold[0],0.,1.));
        return {&tables[shape][i],&tables[shape][next],fraction};
    }
};
struct Geometry {
    std::array<double,maxTaps> ratio{};
    std::array<float,maxTaps> pan{};
    float norm=1;
    // Original Gin evenly spaced semitone offset and pan distribution.
    static Geometry make(int taps,float semitones,float spread)noexcept{
        assert(taps>=1&&taps<=maxTaps);
        Geometry out;if(taps==1){out.ratio[0]=1;return out;}
        const float base=-semitones/2,step=semitones/(taps-1),panStep=spread*2/(taps-1);
        out.norm=float(std::sqrt(taps));
        for(int t=0;t<taps;++t){
            out.ratio[t]=std::exp2(double(base+step*t)/12.);
            out.pan[t]=std::clamp(-spread+panStep*t,-1.f,1.f);
        }
        return out;
    }
};
inline float tableRead(const Table& table,double phase)noexcept{
    constexpr float almostOne=1.f-std::numeric_limits<float>::epsilon();
    const float p=std::min(almostOne,float(phase))*tableSize;
    const int i=std::min(int(p),tableSize-1);const float f=p-i;
    return table[size_t(i)]*(1.f-f)+table[size_t(i+1)]*f;
}
inline double advance(double p,double d)noexcept{
    p+=d;
    if(p>=1||p<0)p-=std::floor(p);
    return p;
}
struct Input {
    double baseRate=0,localSpread=0;
    float width=0,gain=0;
    int count=1,shape=0;
};
struct Prepared {
    std::array<double,maxTaps> delta{};
    std::array<float,maxTaps> left{},right{};
    Bank::Read frame{};
};
inline Prepared prepare(const Bank& bank,const double* ratios,const Input& in,int& hint)noexcept{
    assert(in.shape>=0&&in.shape<shapes&&in.count>=1&&in.count<=8);
    Prepared p;double fastest=0;
    const float norm=float(std::sqrt(in.count));
    const float panStep=in.count>1?in.width*2/(in.count-1):0.f;
    // Actual existing time-smoothed ratios supplied by the processor. The
    // new geometry is ascending; local note modulation retains its existing
    // continuous multiplicative spread law and every tap's independent age.
    for(int t=0;t<in.count;++t){
        const double x=in.count==1?0.:2.*t/(in.count-1)-1.;
        p.delta[t]=in.baseRate*ratios[t]*(1.+in.localSpread*x);
        fastest=std::max(fastest,std::abs(p.delta[t]));
        const float pan=in.count==1?0.f:std::clamp(-in.width+panStep*t,-1.f,1.f);
        p.left[t]=in.gain*(1.f-pan)/norm;
        p.right[t]=in.gain*(1.f+pan)/norm;
    }
    p.frame=bank.read(in.shape,fastest,hint);return p;
}
void scalar(const Prepared&,double*,int,float&,float&)noexcept;
// Separate AVX2 translation unit. Non-AVX2 CPUs/one-to-seven taps stay scalar.
void eight(const Prepared&,double*,float&,float&)noexcept;
}

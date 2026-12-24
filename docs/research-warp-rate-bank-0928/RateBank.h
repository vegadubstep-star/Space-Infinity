#pragma once
#include "CleanWarpSaw.h"
#include <vector>
#include <cstdint>
#include <cstring>
namespace ratebank {
// Research-only static-rate shape tables. Exact source samples from actual
// clean StepTable, not hard harmonic cutoff. Two primitive values per phase.
// One uniform mantissa grid per octave; two guard rows for cubic.
struct Pair {float saw, q;};
struct Octave{int size=0;std::vector<Pair> data;};
struct Bank{
    static constexpr int low=-9,high=-1,density=64;
    std::array<Octave,high-low> octaves;
    Bank(const infinity::nativeedge::StepTable& t,const warpstudy::Ramp& ramp){
        for(int e=low;e<high;++e){
            auto& b=octaves[e-low];const double base=std::ldexp(1.,e);
            int size=64;while(size<32*.60/base)size*=2;
            b.size=size;b.data.resize((density+3)*(size+3));
            for(int i=-1;i<=density+1;++i){
                auto* row=b.data.data()+(i+1)*(size+3);
                const double step=base*(1.+double(i)/density), ext=step*ramp.radius, inv=ramp.res/step;
                for(int j=0;j<size;++j){
                    const double p=double(j)/size;
                    row[j+1]={float(2*p-1)-infinity::nativeedge::edgePositive(t,p,ext,1/step),
                        float(-.5*(p*p-p+1./6)+step*ramp.periodic(p,ext,inv))};
                }
                row[0]=row[size];row[size+1]=row[1];row[size+2]=row[2];
            }
        }
    }
    struct Ratio{const Octave* oct=nullptr;int index=0;float w[4]{};};
    static void weights(float u,float* w){
        w[0]=-u*(u-1.f)*(u-2.f)*(1.f/6.f);
        w[1]=(u+1.f)*(u-1.f)*(u-2.f)*.5f;
        w[2]=-(u+1.f)*u*(u-2.f)*.5f;
        w[3]=(u+1.f)*u*(u-1.f)*(1.f/6.f);
    }
    Ratio prepare(double step) const {
        if(!(step>=std::ldexp(1.,low)&&step<.5))return {};
        uint64_t bits;std::memcpy(&bits,&step,8);
        const int e=int((bits>>52)&0x7ff)-1023;
        uint64_t mant=(bits&0x000fffffffffffffull)|0x3ff0000000000000ull;
        double m;std::memcpy(&m,&mant,8);
        const double x=(m-1.)*density;const int j=int(x);
        Ratio s{&octaves[e-low],j,{}};weights(float(x-j),s.w);return s;
    }
    Pair read(const Ratio& r,double p) const {
        const auto& b=*r.oct;const double x=p*b.size;
        const int j=int(x);float w[4];weights(float(x-j),w);
        Pair out{};
        const auto* row=b.data.data()+r.index*(b.size+3)+j;
        for(int k=0;k<4;++k){
            Pair z{};
            for(int h=0;h<4;++h){
                z.saw+=row[h].saw*w[h]; z.q+=row[h].q*w[h];
            }
            out.saw+=z.saw*r.w[k];out.q+=z.q*r.w[k];
            row+=b.size+3;
        }
        return out;
    }
    float readQ(const Ratio& r,double p) const {
        const auto& b=*r.oct;const double x=p*b.size;const int j=int(x);
        float w[4];weights(float(x-j),w);
        float out=0;const auto* row=b.data.data()+r.index*(b.size+3)+j;
        for(int k=0;k<4;++k){
            float z=0;for(int h=0;h<4;++h)z+=row[h].q*w[h];
            out+=z*r.w[k];row+=b.size+3;
        }
        return out;
    }
    float sample(const Ratio& r,const warpstudy::Shape& sh,int mode,double a,double p) const {
        double q=p-sh.split;if(q<0)q+=1;
        const auto b=read(r,p);const float shifted=readQ(r,q);
        return b.saw+float(sh.A-sh.B)*(b.q-shifted)+float(mode==2?a/2:.5-sh.split);
    }
};
}

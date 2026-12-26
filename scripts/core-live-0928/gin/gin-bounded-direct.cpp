#include "GinBoundedMath.h"
#include <bit>
#include <cfenv>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <limits>
#include <cassert>
int main(){
    assert(std::fegetround()==FE_TONEAREST);
    uint32_t seed=0x7e271729;
    auto random=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return double(seed)/4294967295.;};
    double sinErr=0,subErr=0,tanhErr=0,expRel=0,pitchRel=0;
    uint64_t sinDiff=0,subDiff=0,tanhDiff=0,expDiff=0,pitchDiff=0;
    uint64_t checks=0;
    auto equal=[](float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);};
    for(int q=0;q<250000;++q){
        alignas(32) float x[8],z[8],t[8],es[8],ss[8],sub[8],lv[8];
        alignas(32) double angle[8],freq[8],base[8],rates[8];
        for(int j=0;j<8;++j){angle[j]=random()*6.2831853071795864769;x[j]=float(16*random()-8);z[j]=float(24*random()-12);lv[j]=float(2*random()-1);freq[j]=20+10000*random();base[j]=freq[j]/384000.;}
        if(q==0){angle[0]=0;angle[1]=6.2831853071795864769;z[0]=-0.f;z[1]=4;z[2]=-4;x[0]=0;x[1]=8;x[2]=-8;x[3]=-9;x[4]=9;angle[2]=-1;angle[3]=7;lv[0]=0;lv[1]=1;lv[2]=-1;}
        ginmath::sine8(angle,ss);ginmath::sine8(angle,sub,.012);
        ginmath::exp2eight(x,es);
        _mm256_store_ps(t,ginmath::tanh8(_mm256_load_ps(z)));
        ginmath::pitchRates(lv,1.f,freq,base,384000.,rates);
        for(int j=0;j<8;++j){
            const auto a=float(std::sin(angle[j])),b=float(.012*std::sin(angle[j])),c=std::tanh(z[j]),e=std::exp2(x[j]);
            const auto pr=lv[j]==0?base[j]:freq[j]*std::exp2(double(lv[j])/12.)/384000.;
            const auto ps=lv[j]==0?base[j]:freq[j]*ginmath::pitchExp(double(lv[j])/12.)/384000.;
            assert(equal(float(ginmath::sinPoly(angle[j])),ss[j]));
            assert(equal(float(.012*ginmath::sinPoly(angle[j])),sub[j]));
            assert(equal(ginmath::tanhApprox(z[j]),t[j]));
            assert(equal(ginmath::exp2f(x[j]),es[j]));
            assert(std::bit_cast<uint64_t>(ps)==std::bit_cast<uint64_t>(rates[j]));
            sinErr=std::max(sinErr,std::abs(double(ss[j])-a));subErr=std::max(subErr,std::abs(double(sub[j])-b));
            tanhErr=std::max(tanhErr,std::abs(double(t[j])-c));expRel=std::max(expRel,std::abs(double(es[j])/e-1));
            pitchRel=std::max(pitchRel,std::abs(rates[j]/pr-1));
            sinDiff+=!equal(ss[j],a);subDiff+=!equal(sub[j],b);tanhDiff+=!equal(t[j],c);expDiff+=!equal(es[j],e);pitchDiff+=ps!=pr;++checks;
        }
    }
    std::cout<<std::setprecision(14)<<"samples/function "<<checks<<" scalar/vector exact across five bounded functions; sin/sub/tanh/exp2/pitch differing vs original "<<sinDiff<<' '<<subDiff<<' '<<tanhDiff<<' '<<expDiff<<' '<<pitchDiff<<"\nmax absolute sin/sub/tanh "<<sinErr<<' '<<subErr<<' '<<tanhErr<<"; max relative exp2/pitch "<<expRel<<' '<<pitchRel<<'\n';
    assert(sinErr<1.3e-7&&subErr<2e-9&&tanhErr<2e-7&&expRel<2e-7&&pitchRel<1e-13);
}

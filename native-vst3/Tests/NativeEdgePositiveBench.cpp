// Current shared reciprocal reference against bounded full positive stack;
// actual processor benchmarks remain separate. Alternating ABBA.
#include "../Source/NativeEdgeQuality.h"
#include "../Source/UnisonSawAvx2.h"
#include <string>
#include <array>
#include <chrono>
#include <iostream>
#include <random>
using namespace infinity::nativeedge;
struct Stack{
    std::array<double,16> phase,rate,inv;
    std::array<float,16> gain,pan;
    double pitch,maxRatio;
};
// Same 24-note/two-oscillator workload size as the native overlap test,
// but a standalone pulse kernel benchmark, with individually varied phases.
// note -1 represents the transposed high-register test chord.
int benchmarkDisjoint(){
    prepare();
    std::mt19937_64 rng(928);
    std::uniform_real_distribution<double> u(0,1);
    std::cout<<"profile,note,vector,repeat,new,ms,mid,side\n";
    for(int clean:{0,1})for(int note:{48,54,60,66,72,78,84,90,96,-1})
    for(int vector=0;vector<=int(infinity::sawAvx2Available());++vector){
        const auto& t=table(clean);
        std::array<Stack,48> original{};
        for(size_t j=0;j<original.size();++j){
            auto& a=original[j];
            const int chord[]{60,63,67,70,72,75,79,82};
            const double midi=note==-1?chord[j%8]+int((j/8)%3)*2:note+((j%8)*.54);
            a.pitch=440*std::pow(2.,(midi-69)/12.)/48000;
            for(int k=0;k<16;++k){
                a.phase[k]=u(rng);a.rate[k]=std::pow(2.,(((k/15.)-.5)*.6)/12.);
                a.inv[k]=1./a.rate[k];a.maxRatio=(std::max)(a.maxRatio,a.rate[k]);
                a.gain[k]=.5f+.03f*k;a.pan[k]=.15f*(k-7);
            }
        }
        for(int rep=0;rep<6;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;
            const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double motion=1.+double(n%240)*1.e-7;
                for(auto& a:stacks){
                    const double pitch=a.pitch*motion,extent=pitch*a.maxRatio*t.radius;
#if defined(__x86_64__) || defined(_M_X64)
                    if(vector){
                        if(mode&&extent<.24)
                            renderDisjointPulse16Avx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                        else
                            renderStackAvx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,true,mid,side);
                        continue;
                    }
#endif
                    if(mode&&extent<.24&&pitch*t.radius>=.06)
                        renderDisjointPulse16(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                    else if(extent<.48)
                        renderPositive16<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                    else
                        renderSharedStack<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),16,pitch,.48,.12f,.9f,mid,side);
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<clean<<','<<note<<','<<vector<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
    return 0;
}
int benchmarkPrepared(){
    if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable\n";return 0;}
    prepare();
    std::mt19937_64 rng(928);
    std::uniform_real_distribution<double> u(0,1);
    std::cout<<"profile,note,pulse,repeat,new,ms,mid,side\n";
    for(int clean:{0,1})for(int note:{48,54,60,66,72,78,84,90,96,-1})
    for(int pulse:{0,1}){
        const auto& t=table(clean);
        std::array<Stack,48> original{};
        for(size_t j=0;j<original.size();++j){
            auto& a=original[j];
            const int chord[]{60,63,67,70,72,75,79,82};
            const double midi=note==-1?chord[j%8]+int((j/8)%3)*2:note+((j%8)*.54);
            a.pitch=440*std::pow(2.,(midi-69)/12.)/48000;
            for(int k=0;k<16;++k){
                a.phase[k]=u(rng);a.rate[k]=std::pow(2.,(((k/15.)-.5)*.6)/12.);
                a.inv[k]=1./a.rate[k];a.maxRatio=(std::max)(a.maxRatio,a.rate[k]);
                a.gain[k]=.5f+.03f*k;a.pan[k]=.15f*(k-7);
            }
        }
        for(int rep=0;rep<6;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;
            const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double motion=1.+double(n%240)*1.e-7;
                for(auto& a:stacks){
                    const double pitch=a.pitch*motion,extent=pitch*a.maxRatio*t.radius;
#if defined(__x86_64__) || defined(_M_X64)
                    { // Capability checked once before the benchmark; CPUID inside the hot loop invalidates timing.
                        int prepared=pulse?(extent<.24?2:extent<.48?1:-1):(extent<.5?0:extent<1.?3:-1);
                        if(mode&&prepared>=0)
                            renderPreparedStack16Avx2(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,prepared,mid,side);
                        else if(pulse&&extent<.24)
                            renderDisjointPulse16Avx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                        else
                            renderStackAvx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,pulse,mid,side);
                    }
#endif
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<clean<<','<<note<<','<<pulse<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
    return 0;
}

int benchmarkAdjacent(){
    if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable\n";return 0;}
    prepare();
    std::mt19937_64 rng(928);
    std::uniform_real_distribution<double> u(0,1);
    std::cout<<"profile,note,pulse,repeat,new,ms,mid,side\n";
    for(int clean:{0,1})for(int note:{48,54,60,66,72,78,84,90,96,-1})
    for(int pulse:{0,1}){
        const auto& t=table(clean);
        std::array<Stack,48> original{};
        for(size_t j=0;j<original.size();++j){
            auto& a=original[j];
            const int chord[]{60,63,67,70,72,75,79,82};
            const double midi=note==-1?chord[j%8]+int((j/8)%3)*2:note+((j%8)*.54);
            a.pitch=440*std::pow(2.,(midi-69)/12.)/48000;
            for(int k=0;k<16;++k){
                a.phase[k]=u(rng);a.rate[k]=std::pow(2.,(((k/15.)-.5)*.6)/12.);
                a.inv[k]=1./a.rate[k];a.maxRatio=(std::max)(a.maxRatio,a.rate[k]);
                a.gain[k]=.5f+.03f*k;a.pan[k]=.15f*(k-7);
            }
        }
        for(int rep=0;rep<6;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;
            const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double motion=1.+double(n%240)*1.e-7;
                for(auto& a:stacks){
                    const double pitch=a.pitch*motion,extent=pitch*a.maxRatio*t.radius;
#if defined(__x86_64__) || defined(_M_X64)
                    { // Capability checked once before the benchmark; CPUID inside the hot loop invalidates timing.
                        int prepared=pulse?(extent<.24?2:extent<.48?1:-1):(extent<.5?0:extent<1.?3:-1);
                        if(mode&&prepared>=0&&pitch*t.radius>=.08)
                            renderAdjacentPreparedStack16Avx2(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,prepared,mid,side);
                        else if(prepared>=0)
                            renderPreparedStack16Avx2(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,prepared,mid,side);
                        else if(pulse&&extent<.24)
                            renderDisjointPulse16Avx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                        else
                            renderStackAvx2(t,a.phase.data(),a.rate.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,pulse,mid,side);
                    }
#endif
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<clean<<','<<note<<','<<pulse<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
    return 0;
}

int benchmarkTriangle(){
#if defined(__x86_64__) || defined(_M_X64)
    if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable\n";return 0;}
    prepare();const auto& t=rawTriangleRamp();
    std::mt19937_64 rng(532);std::uniform_real_distribution<double> u(0,1);
    struct TriangleStack{std::array<double,16> phase,rate,spread;std::array<float,16> gain,pan;double pitch,off;};
    const int notes[]{48,51,55,58,60,63,67,70,50,53,57,60,62,65,69,72,52,55,59,62,64,67,71,74};
    std::cout<<"transpose,moving,repeat,vector,ms,mid,side\n";
    for(int transpose:{-12,0,12,24})for(bool moving:{false,true}){
        std::array<TriangleStack,48> original{};
        for(int j=0;j<48;++j){
            auto& a=original[size_t(j)];a.pitch=440*std::exp2((notes[j/2]+transpose-69.)/12)/48000;
            for(int k=0;k<16;++k){a.phase[k]=u(rng);a.rate[k]=std::exp2((k-7.5)*.0075);a.spread[k]=(k-7.5)/7.5;a.gain[k]=.5f+.03f*k;a.pan[k]=float(a.spread[k]);}
        }
        for(int rep=0;rep<6;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double off=moving?double(n%240)*.0003-.036:0.;
                for(auto& a:stacks){
                    if(mode)renderTriangle16Avx2(t,a.phase.data(),a.rate.data(),a.spread.data(),a.gain.data(),a.pan.data(),a.pitch,off,.12f,.9f,mid,side);
                    else for(int i=0;i<16;++i){
                        const double step=a.pitch*a.rate[i]*(off==0.?1.:1.+off*a.spread[i]);a.phase[i]=wrap(a.phase[i]+step);
                        const float v=t.sample(a.phase[i],step)*(.12f*a.gain[i]);mid+=v;side+=v*.9f*a.pan[i];
                    }
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<transpose<<','<<moving<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
#else
    std::cout<<"AVX2 unavailable on this architecture\n";
#endif
    return 0;
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--triangle")return benchmarkTriangle();
    if(argc==2&&std::string(argv[1])=="--adjacent")return benchmarkAdjacent();
    if(argc==2&&std::string(argv[1])=="--prepared")return benchmarkPrepared();
    if(argc==2&&std::string(argv[1])=="--disjoint")return benchmarkDisjoint();
    prepare();std::mt19937_64 rng(928);std::uniform_real_distribution<double> u(0,1);
    std::cout<<"profile,note,pulse,repeat,positive_dispatch,ms,mid,side\n";
    for(bool clean:{false,true})for(int note:{48,60,72,84,96})for(bool pulse:{false,true}){
        const auto& t=table(clean);
        std::array<Stack,48> original{};
        const double base=440*std::pow(2.,(note-69)/12.)/48000;
        for(size_t j=0;j<original.size();++j){
            auto& a=original[j];a.pitch=base*std::pow(2.,((j%8)*.54)/12.);
            for(int k=0;k<16;++k){
                a.phase[k]=u(rng);a.rate[k]=std::pow(2.,(((k/15.)-.5)*.6)/12.);
                a.inv[k]=1./a.rate[k];a.maxRatio=std::max(a.maxRatio,a.rate[k]);a.gain[k]=.5f+.03f*k;a.pan[k]=.15f*(k-7);
            }
        }
        for(int rep=0;rep<4;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;
            const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double motion=1.+double(n%240)*1.e-7;
                for(auto& a:stacks){
                    const double pitch=a.pitch*motion;
                    if(mode&&(!pulse||pitch*a.maxRatio*t.radius<.48)){
                        if(pulse)renderPositive16<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                        else renderPositive16<false>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                    }else if(pulse)renderSharedStack<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),16,pitch,.48,.12f,.9f,mid,side);
                    else renderSharedStack<false>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),16,pitch,.48,.12f,.9f,mid,side);
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<clean<<','<<note<<','<<pulse<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
}


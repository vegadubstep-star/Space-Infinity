#include "PostVoiceSoA.h"
#include "CircuitVoicingPair.h"
#include "UnisonSawAvx2.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
using namespace infinity;
using namespace infinity::postsoa;
namespace {
struct State {
    CircuitVoicing circuit;
    SignatureVoice signature;
    float lastL=0,lastR=0,tailL=0,tailR=0,balance=0;
    int declick=0,pressure=0;
};
bool same(float a,float b){return std::memcmp(&a,&b,sizeof(float))==0;}
bool same(double a,double b){return std::memcmp(&a,&b,sizeof(double))==0;}
bool compare(const State& a,const State& b,const Bank& bank,int i){
    for(int k=0;k<2;++k){
        const int j=2*i+k;
        if(!same(a.circuit.bass[k],bank.bass[j])||!same(a.circuit.mud[k],bank.mud[j])
            ||!same(a.circuit.air[k],bank.air[j])||!same(a.circuit.dcIn[k],bank.dcIn[j])
            ||!same(a.circuit.dcOut[k],bank.dcOut[j])||!same(a.signature.post.dc[k],bank.postDc[j]))return false;
    }
    return same(a.lastL,b.lastL)&&same(a.lastR,b.lastR)&&a.declick==b.declick&&a.pressure==b.pressure;
}
void reference(State& v,float& l,float& r,float centre,bool circuit,float amount,float density,double rate,const SignatureCoefficients& c){
    if(circuit){
        v.circuit.prepare(rate);
        const auto pair=circuitVoicingPair(v.circuit,l,r,amount,density);l=pair[0];r=pair[1];
        const float lowSide=float((v.circuit.bass[0]-v.circuit.bass[1])*(.175*centre));l-=lowSide;r+=lowSide;
    }
    if(amount>0)v.signature.postVca(l,r,amount,c);
}
void finish(State& v,float l,float r){
    l*=1-v.balance;r*=1+v.balance;
    if(v.declick>0){const float t=1-float(v.declick)/20.f;l=l*t+v.tailL*(1-t);r=r*t+v.tailR*(1-t);--v.declick;}
    if(v.pressure>0){const float t=float(v.pressure-1)/19.f,fade=t*t*(3.f-2.f*t);l*=fade;r*=fade;--v.pressure;}
    v.lastL=l;v.lastR=r;
}
void sum(float l,float r,float& mid,float& side){mid+=(l+r)*.5f;side+=(l-r)*.5f;}
struct Input { float l,r,centre; int kind; }; // 0 idle, 1 synth, 2 sample, 3 retirement
template<bool BankMode> std::array<float,2> frame(std::array<State,24>& state,Bank& bank,const std::array<Input,24>& input,
        int begin,int end,bool dense,bool voiced,float sig,float density,double rate,const SignatureCoefficients& co){
    const Controls a(sig,density);
    if constexpr(BankMode)bank.prepare(rate);
    const bool batch=BankMode&&dense&&voiced&&sig>0&&end-begin>=4;
    Frame scratch;std::uint32_t outMask=0;
    float out=0,side=0;
    for(int j=begin;j<end;++j){
        const auto x=input[j];if(x.kind==0)continue;
        auto& v=state[j];float l=x.l,r=x.r;
        if(x.kind==1){
            if constexpr(BankMode){
                if(batch){
                    scratch.audio[2*j]=l;scratch.audio[2*j+1]=r;scratch.centreWeight[j]=x.centre;scratch.mask|=1u<<j;continue;
                }
                scalarOne(bank,j,l,r,x.centre,voiced,a,co);
            } else reference(v,l,r,x.centre,voiced,sig,density,rate,co);
        }
        if(x.kind==3){v.lastL=l;v.lastR=r;}else finish(v,l,r);
        if(batch){scratch.audio[2*j]=v.lastL;scratch.audio[2*j+1]=v.lastR;outMask|=1u<<j;}
        else sum(v.lastL,v.lastR,out,side);
    }
    if constexpr(BankMode){
        if(batch){
#if defined(__x86_64__) || defined(_M_X64)
            if(scratch.mask)vectorBank(bank,scratch,a,co);
#endif
            for(int j=begin;j<end;++j){
                if(scratch.mask&(1u<<j)){finish(state[j],scratch.audio[2*j],scratch.audio[2*j+1]);sum(state[j].lastL,state[j].lastR,out,side);}
                else if(outMask&(1u<<j))sum(scratch.audio[2*j],scratch.audio[2*j+1],out,side);
            }
        }
    }
    return {out,side};
}
template<bool SoA> double bench(int n,bool dense,bool voiced,bool sig,bool moving,int count){
    std::array<State,24> state{};Bank bank;SignatureCoefficients co;co.prepare(192000);
    std::array<Input,24> in{};volatile float sink=0;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<count;++i){
        const int begin=0,end=n;
        for(int j=begin;j<end;++j){
            const auto l=.13f*float((i+35*j)%1000)*.001f-.064f,r=.13f*float((i+57*j)%997)*.001f-.064f;
            in[j]={l,r,float(j%13)*.05f,dense||j%4!=1?1:0};
        }
        const auto y=frame<SoA>(state,bank,in,begin,end,dense,voiced,sig?(moving?.05f+.9f*float(i%1000)*.001f:.65f):0.f,moving?float(i%777)*.001f:.4f,192000,co);
        sink+=y[0]+y[1];
    }
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
}
int main(int argc,char**){
#if defined(__x86_64__) || defined(_M_X64)
    if(!sawAvx2Available()){std::cout<<"SKIP: AVX2/OS context unavailable\n";return 0;}
    std::array<State,24> a{},b{};Bank bank;
    std::mt19937 rng(194628);std::uniform_real_distribution<float> u(-1,1);
    for(int i=0;i<350000;++i){
        const auto rate=i%17==0?384000:i%31==0?176400:192000;
        SignatureCoefficients co;co.prepare(rate);
        const float sig=i%5==0?0.f:(u(rng)+1)*.5f,density=(u(rng)+1)*.5f;
        const bool voiced=i%7!=0,dense=i%3==0;
        const int begin=i%13==0?int(rng()%12):0,end=begin+1+int(rng()%(24-begin));
        std::array<Input,24> in{};
        for(int j=0;j<24;++j){
            if((i+j)%53==0){a[j]={};b[j]={};bank.resetNote(j);a[j].balance=b[j].balance=u(rng)*.35f;a[j].declick=b[j].declick=20;a[j].tailL=b[j].tailL=u(rng);a[j].tailR=b[j].tailR=u(rng);}
            if((i+j)%97==0)a[j].pressure=b[j].pressure=20;
            in[j]={u(rng),u(rng),(u(rng)+1)*.5f,dense?1:int(rng()%4)};
            if(i%19==0&&j%3==0)in[j].kind=2;
            if(i%23==0&&j%5==0)in[j].kind=3;
            if(i%109==0){in[j].l=-0.f;in[j].r=0.f;}
        }
        auto y=frame<false>(a,bank,in,begin,end,dense,voiced,sig,density,rate,co);
        auto z=frame<true>(b,bank,in,begin,end,dense,voiced,sig,density,rate,co);
        if(!same(y[0],z[0])||!same(y[1],z[1])){
            std::cerr<<"ordered output mismatch "<<i<<" "<<y[0]<<" "<<z[0]<<" "<<y[1]<<" "<<z[1]<<"\n";return 1;
        }
        for(int j=0;j<24;++j)if(!compare(a[j],b[j],bank,j)){std::cerr<<"state mismatch "<<i<<" "<<j<<"\n";return 1;}
    }
    std::cout<<"350k ordered frames, 8.4M exact bitwise comparisons of output and note state; dense/sparse, mixed samples and retirement, bypass, rate changes, reset and signed zeros\n";
    if(argc>1)for(int n:{1,2,4,8,16,24})for(bool dense:{true,false})for(bool sig:{false,true})for(bool moving:{false,true})for(int rep=0;rep<5;++rep){
        double a,b;
        if(rep%2){b=bench<true>(n,dense,true,sig,moving,80000);a=bench<false>(n,dense,true,sig,moving,80000);}
        else{a=bench<false>(n,dense,true,sig,moving,80000);b=bench<true>(n,dense,true,sig,moving,80000);}
        std::cout<<n<<','<<dense<<','<<sig<<','<<moving<<','<<rep<<','<<a<<','<<b<<','<<(1-b/a)*100<<'\n';
    }
#else
    (void)argc;std::cout<<"SKIP: x86-64 AVX2 candidate not used on this architecture\n";
#endif
}

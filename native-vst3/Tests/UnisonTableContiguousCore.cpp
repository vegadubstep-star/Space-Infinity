#include "UnisonTableContiguous.h"
#include "UnisonSawAvx2.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include <chrono>
#include <iostream>
#if defined(__x86_64__) || defined(_M_X64)
struct Stack {
    double phase{};std::array<double,127> extras{};std::array<double,128> rates{},logs{};
    std::array<float,128> weights{},stereo{};
};
struct Contiguous {alignas(32) std::array<double,128> phases{};std::array<double,128> rates{},logs{};std::array<float,128> weights{},stereo{};};
Contiguous makeContiguous(const Stack& s){Contiguous c;c.phases[0]=s.phase;std::copy(s.extras.begin(),s.extras.end(),c.phases.begin()+1);c.rates=s.rates;c.logs=s.logs;c.weights=s.weights;c.stereo=s.stereo;return c;}
struct Output {float raw,side;};
Output scalar(Stack& s,const infinity::BuiltinFrameRead& frame,int total,double pitch,double lod,bool top,float level,float width,Output out) {
    const auto tap=[&](int i,double& phase){
        const double increment=pitch*s.rates[i];
        phase+=increment;if(phase<0||phase>=1)phase-=std::floor(phase);
        const float gain=level*s.weights[i];
        if(gain==0||std::abs(increment)>=.5)return;
        const float value=top?frame.sampleMip0Wrapped(phase):frame.sampleWrapped(phase,std::clamp(float(lod+s.logs[i]),0.f,8.f));
        out.raw+=value*gain;if(width>0)out.side+=value*gain*width*s.stereo[i];
    };
    tap(0,s.phase);for(int i=1;i<total;++i)tap(i,s.extras[i-1]);return out;
}
Output vector(Stack& s,const infinity::BuiltinFrameRead& frame,int total,double pitch,double lod,bool top,float level,float width,Output out) {
    infinity::renderTableAvx2(s.phase,s.extras.data(),s.rates.data(),s.logs.data(),s.weights.data(),s.stereo.data(),
                              total,pitch,lod,top,frame,level,width,out.raw,out.side);
    return out;
}
Output contiguous(Contiguous& s,const infinity::BuiltinFrameRead& frame,int total,double pitch,double lod,bool top,float level,float width,Output out) {
    infinity::renderTableContiguous(s.phases.data(),s.rates.data(),s.logs.data(),s.weights.data(),s.stereo.data(),total,pitch,lod,top,frame,level,width,out.raw,out.side);
    return out;
}
int main(int argc,char**){
    if(!infinity::sawAvx2Available()){std::cout<<"No AVX2; skipped\n";return 0;}
    std::mt19937_64 random(20261222);std::uniform_real_distribution<double> u(0,1);
    std::vector<float> bank(17*9*512);
    for(auto& x:bank)x=float(2*u(random)-1);
    Stack a;
    a.phase=u(random);for(auto& p:a.extras)p=u(random);
    for(int i=0;i<128;++i){a.rates[i]=std::exp2(.5*(u(random)-.5));a.logs[i]=std::log2(a.rates[i]);a.weights[i]=i%13?float(u(random)):0;a.stereo[i]=float(2*u(random)-1);}
    const Stack initial=a;auto c=makeContiguous(a);
    for(int n=0;n<1000000;++n){
        int taps=8*(1+int(random()%16));
        double pitch=n%1000==0?3.8:n%1001==0?-.9:.0001+.3*u(random);
        if(n%101==0)pitch=.5/u(random);
        double lod=n%4==0?0.:n%4==1?8.:10*u(random)-1.;
        bool top=n%3==0;
        const auto frame=infinity::BuiltinFrameRead::prepare(bank.data(),0,n%5==0?0.f:n%7==0?1.f:float(u(random)));
        float level=float(u(random)),width=n%13?float(u(random)):0.f;
        Output start{float(u(random)),float(u(random))};
        const auto x=scalar(a,frame,taps,pitch,lod,top,level,width,start),z=contiguous(c,frame,taps,pitch,lod,top,level,width,start);
        if(z.raw!=x.raw||z.side!=x.side||c.phases[0]!=a.phase||!std::equal(a.extras.begin(),a.extras.end(),c.phases.begin()+1)){std::cerr<<"contiguous mismatch "<<n<<"\n";return 1;}

    }
    std::cout<<"1M exact table phase, mip, frame, mix and ordered sums, multiples of eight, 8–128 taps\n";
    if(argc>1)for(int taps:{8,16,32,128})for(int mode:{0,1,2,3})for(int rep=0;rep<3;++rep){
        const auto frame=infinity::BuiltinFrameRead::prepare(bank.data(),0,mode==1||mode==3?.2345f:0.f);
        bool top=mode<2;const double lod=.54,rate=.002;
        auto time=[&](auto fn){Stack s=initial;for(int j=0;j<taps;++j)s.weights[j]=.5f+.003f*j;float sum=0;auto t=std::chrono::steady_clock::now();
            constexpr int loops=400000;
            for(int n=0;n<loops;++n){auto x=fn(s,frame,taps,rate+1e-10*(n%9),lod,top,.18f,.9f,{.01f,-.02f});sum+=x.raw+x.side;}
            volatile float sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
        auto timeCont=[&]{auto s=makeContiguous(initial);for(int j=0;j<taps;++j)s.weights[j]=.5f+.003f*j;float sum=0;auto t=std::chrono::steady_clock::now();
            constexpr int loops=400000;
            for(int n=0;n<loops;++n){auto x=contiguous(s,frame,taps,rate+1e-10*(n%9),lod,top,.18f,.9f,{.01f,-.02f});sum+=x.raw+x.side;}
            volatile float sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
        double t1,t2,t4;if(rep%2){t4=timeCont();t2=time(vector);t1=time(scalar);}else{t1=time(scalar);t2=time(vector);t4=timeCont();}
        std::cout<<taps<<","<<mode<<","<<rep<<","<<t1<<","<<t2<<","<<t4<<","<<100*(1-t4/t1)<<"\n";
    }
}
#else
int main(){std::cout<<"Non-x64 fallback\n";return 0;}
#endif

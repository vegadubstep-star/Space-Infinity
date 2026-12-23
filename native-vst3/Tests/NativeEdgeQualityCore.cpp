#include "../Source/NativeEdgeQuality.h"
#include "../Source/UnisonSawAvx2.h"
#include <random>
#include <limits>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
float blep(double t,double d){
    t=infinity::nativeedge::wrap(t);
    if(t<d){const double x=t/d;return float(x+x-x*x-1);}
    if(t>1-d){const double x=(t-1)/d;return float(x*x+x+x+1);}
    return 0;
}
void require(bool pass,const char* what){if(!pass)throw std::runtime_error(what);}
}
int main(int argc,char** argv){
    try{
        infinity::nativeedge::prepare();
        if(argc>=5&&argc<=7){
#ifdef _WIN32
            _setmode(_fileno(stdout),_O_BINARY);
#endif
            const int sr=std::atoi(argv[1]),f=std::atoi(argv[2]),shape=std::atoi(argv[3]);
            const double offset=std::atof(argv[4]);
            require(sr>2*f&&f>0&&(shape==0||shape==1),"fixture range");
            double phase=offset;const double d=double(f)/sr;
            std::array<double,16> phases{},rates{},spreads{};
            phases.fill(offset);rates.fill(1.);
            std::array<float,16> weights{},pan{};weights[0]=1.f;
            const bool stack=argc>=6&&std::string(argv[5])=="stack";
            const bool clean=argc==7;
            const auto& t=infinity::nativeedge::table(clean);
            const bool vectorAvailable=infinity::sawAvx2Available();
            for(int i=0;i<sr;++i){
                phase=infinity::nativeedge::wrap(phase+d);
                const float raw=shape==0?float(2*phase-1):(phase<.48?1.f:-1.f);
                const float p=shape==0?raw-blep(phase,d):raw+blep(phase,d)-blep(phase-.48,d);
                float a=0,side=0;
                if(!stack)a=shape==0?infinity::nativeedge::sawWith(t,phase,d):infinity::nativeedge::pulseWith(t,phase,d);
                else{
#if defined(__x86_64__) || defined(_M_X64)
                    if(vectorAvailable)infinity::nativeedge::renderStackAvx2(t,phases.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,shape==1,a,side);
                    else
#endif
                    if(shape==0)infinity::nativeedge::renderStack<false>(t,phases.data(),rates.data(),spreads.data(),weights.data(),pan.data(),16,d,0,.48,1,0,a,side);
                    else infinity::nativeedge::renderStack<true>(t,phases.data(),rates.data(),spreads.data(),weights.data(),pan.data(),16,d,0,.48,1,0,a,side);
                }
                const float x[]={raw,p,a};require(std::fwrite(x,sizeof(float),3,stdout)==3,"fixture write");
            }
            return 0;
        }
        require(argc==1,"usage");
        // Compare full 16-tap stacks against the scalar sinc reference,
        // including overlapping periodic edges, partial weights, stereo and
        // non-unit pulse width. AVX2 dispatch remains capability-gated.
        std::mt19937_64 random(928);
        std::uniform_real_distribution<double> uniform(0,1);
        float maxMid=0,maxSide=0;
        for(bool clean:{false,true})for(int trial=0;trial<30000;++trial){
            const auto& t=infinity::nativeedge::table(clean);
            std::array<double,16> phase{},rates{},spread{};
            std::array<float,16> weights{},pan{};
            const auto pitch=.000001+.399*uniform(random);
            const auto duty=.1+.8*uniform(random);
            for(int i=0;i<16;++i){phase[i]=uniform(random);rates[i]=.7+.6*uniform(random);spread[i]=2*uniform(random)-1;
                weights[i]=i%5==0?0.f:float(uniform(random));pan[i]=float(spread[i]);}
            for(bool pulse:{false,true}){
                auto x=phase,y=phase;float mid=0,side=0,refMid=0,refSide=0;
                for(int i=0;i<16;++i){
                    const double step=pitch*rates[i];y[i]=infinity::nativeedge::wrap(y[i]+step);
                    const float v=std::abs(step)>=.5?0.f:pulse?(y[i]<duty?1.f:-1.f)+infinity::nativeedge::correction(y[i],step,t)-infinity::nativeedge::correction(infinity::nativeedge::wrap(y[i]-duty),step,t)
                       :float(2*y[i]-1)-infinity::nativeedge::correction(y[i],step,t);
                    const float gain=.12f*weights[i];refMid+=v*gain;refSide+=v*gain*.9f*pan[i];
                }
                if(pulse)infinity::nativeedge::renderStack<true>(t,x.data(),rates.data(),spread.data(),weights.data(),pan.data(),16,pitch,0,duty,.12f,.9f,mid,side);
                else infinity::nativeedge::renderStack<false>(t,x.data(),rates.data(),spread.data(),weights.data(),pan.data(),16,pitch,0,duty,.12f,.9f,mid,side);
                require(x==y&&std::abs(mid-refMid)<1.e-6f&&std::abs(side-refSide)<1.e-6f,"portable stack parity");
#if defined(__x86_64__) || defined(_M_X64)
                if(infinity::sawAvx2Available()){
                    x=phase;mid=side=0;
                    infinity::nativeedge::renderStackAvx2(t,x.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,pulse,mid,side);
                    require(x==y,"AVX2 phase parity");
                    maxMid=std::max(maxMid,std::abs(mid-refMid));maxSide=std::max(maxSide,std::abs(side-refSide));
                    require(maxMid<1.e-6f&&maxSide<1.e-6f,"AVX2 sinc edge stack parity");
                }
#endif
            }
        }
        std::cout<<"Native edge stack maximum SIMD mix error "<<maxMid<<" / "<<maxSide<<'\n';

        for(bool clean:{false,true})for(double increment:{.0001,.001,.01,.05,.125,.25,.499}){
            const auto& t=infinity::nativeedge::table(clean);
            for(int i=0;i<10000;++i){
                const double phase=double(i)/10000;
                const auto a=infinity::nativeedge::sawWith(t,phase,increment),b=infinity::nativeedge::pulseWith(t,phase,increment);
                require(std::isfinite(a)&&std::isfinite(b)&&std::abs(a)<3&&std::abs(b)<3,"finite bounded");
            }
            constexpr double eps=1.e-10;
            require(std::abs(infinity::nativeedge::sawWith(t,0,increment)-infinity::nativeedge::sawWith(t,1-eps,increment))<1.e-4,"saw wrap");
            require(std::abs(infinity::nativeedge::pulseWith(t,0,increment)-infinity::nativeedge::pulseWith(t,1-eps,increment))<1.e-4,"pulse wrap");
            require(std::abs(infinity::nativeedge::pulseWith(t,.48,increment)-infinity::nativeedge::pulseWith(t,.48-eps,increment))<1.e-4,"pulse duty");
        }
        for(bool clean:{false,true})require(infinity::nativeedge::sawWith(infinity::nativeedge::table(clean),.15,.5)==0&&infinity::nativeedge::pulseWith(infinity::nativeedge::table(clean),.15,.5)==0,"Nyquist rejection");
        std::cout<<"NativeEdgeQualityCore passed\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

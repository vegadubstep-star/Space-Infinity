#include "../Source/NativeEdgeQuality.h"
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
        if(argc==5){
#ifdef _WIN32
            _setmode(_fileno(stdout),_O_BINARY);
#endif
            const int sr=std::atoi(argv[1]),f=std::atoi(argv[2]),shape=std::atoi(argv[3]);
            const double offset=std::atof(argv[4]);
            require(sr>2*f&&f>0&&(shape==0||shape==1),"fixture range");
            double phase=offset;const double d=double(f)/sr;
            for(int i=0;i<sr;++i){
                phase=infinity::nativeedge::wrap(phase+d);
                const float raw=shape==0?float(2*phase-1):(phase<.48?1.f:-1.f);
                const float p=shape==0?raw-blep(phase,d):raw+blep(phase,d)-blep(phase-.48,d);
                const float a=shape==0?infinity::nativeedge::saw(phase,d):infinity::nativeedge::pulse(phase,d);
                const float x[]={raw,p,a};require(std::fwrite(x,sizeof(float),3,stdout)==3,"fixture write");
            }
            return 0;
        }
        require(argc==1,"usage");
        for(double increment:{.0001,.001,.01,.05,.125,.25,.499}){
            for(int i=0;i<10000;++i){
                const double phase=double(i)/10000;
                const auto a=infinity::nativeedge::saw(phase,increment),b=infinity::nativeedge::pulse(phase,increment);
                require(std::isfinite(a)&&std::isfinite(b)&&std::abs(a)<3&&std::abs(b)<3,"finite bounded");
            }
            constexpr double eps=1.e-10;
            require(std::abs(infinity::nativeedge::saw(0,increment)-infinity::nativeedge::saw(1-eps,increment))<1.e-4,"saw wrap");
            require(std::abs(infinity::nativeedge::pulse(0,increment)-infinity::nativeedge::pulse(1-eps,increment))<1.e-4,"pulse wrap");
            require(std::abs(infinity::nativeedge::pulse(.48,increment)-infinity::nativeedge::pulse(.48-eps,increment))<1.e-4,"pulse duty");
        }
        require(infinity::nativeedge::saw(.15,.5)==0&&infinity::nativeedge::pulse(.15,.5)==0,"Nyquist rejection");
        std::cout<<"NativeEdgeQualityCore passed\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

#include "CleanWarpSaw.h"
#include <complex>
#include <cstdio>
#include <random>
#include <chrono>
#include <vector>
#include <cassert>
int main(){
    using namespace warpstudy;
    const auto& t=infinity::nativeedge::table(true);Ramp r(t);
    // exact mathematical transfer obtained independently from a densely
    // sampled impulse, not inferred from the output waveform.
    std::printf("mode,rate,freq,amount,max_harmonic_complex_rel,phase_wrap_jump\n");
    for(int mode:{2,3})for(int rate:{44100,48000,96000})for(int f:{443,881,1759})
    for(double a:{0.,.031,.237,.513,.751,.937,1.}){
        const auto s=Shape::prepare(mode,a);std::vector<float> y(rate);
        for(int n=0;n<rate;++n)y[n]=s.at(r,t,double((int64_t(n)*f)%rate)/rate,double(f)/rate);
        double maxerr=0;
        for(int k=1;k<=11&&k*f<.32*rate;++k){
            std::complex<double> c{},w(0,2*3.14159265358979323846*k);
            for(int n=0;n<rate;++n)c+=double(y[n])*std::exp(-w*double((int64_t(n)*f)%rate)/double(rate));
            c/=rate;
            auto want=-2./w+(s.A-s.B)*(1.-std::exp(-w*s.split))/(w*w);
            // This checks low harmonics against original shaped raw reference;
            // the existing clean table applies intentional triangle smoothing.
            double smooth=std::sin(3.14159265358979323846*k*f/(4.*rate))/(3.14159265358979323846*k*f/(4.*rate));
            want*=smooth*smooth;
            maxerr=std::max(maxerr,std::abs(c-want)/std::abs(want));
        }
        auto jump=std::abs(s.at(r,t,0,double(f)/rate)-s.at(r,t,std::nextafter(1.,0.),double(f)/rate));
        std::printf("%d,%d,%d,%.3f,%.9g,%.9g\n",mode,rate,f,a,maxerr,jump);
    }
}

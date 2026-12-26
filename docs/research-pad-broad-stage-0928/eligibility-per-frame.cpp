// Stationary source qualification of guarded 1x reconstruction. Actual
// physical bank frames, original clean mip rules; synthetic custom omitted.
// This is not proof for moving scan/warp or a full processor.
#include "NativeTableIsland.h"
#include <iostream>
#include <iomanip>
#include <array>
#include <complex>
namespace {
constexpr int len=nativeisland::length;
constexpr double pi=nativeisland::p;
using C=std::complex<double>;
using Spec=std::vector<C>;
Spec fftFrame(const float* t){
    Spec bins(len);for(int i=0;i<len;++i){int a=i/4,b=(a+1)&511;bins[i]=double(t[a])+.25*(i&3)*(double(t[b])-t[a]);}
    juce::dsp::FFT fft(11);fft.transform(bins,false);for(auto& x:bins)x/=len;return bins;
}
double rate(int midi,double semis){return 440*std::exp2((midi+semis-69)/12.);}
}
int main(){
    auto phys=infinity::PhysicalWaveBank::build();
    // Same coefficients used by the native source fixture.
constexpr float poly[4][17]={{0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,1.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f},{-7.149138607658700e-05f,7.141920962698365e-04f,-3.045218972441753e-03f,9.140677071631138e-03f,-2.239432023443359e-02f,4.885552555232631e-02f,-1.047434837657767e-01f,2.890996118120723e-01f,8.965922426770334e-01f,-1.622503565256817e-01f,7.105816479007124e-02f,-3.338968262387339e-02f,1.458882766631249e-02f,-5.447783160629145e-03f,1.564349008099823e-03f,-2.712540049036710e-04f,0.000000000000000e+00f},{-2.109001516749571e-04f,1.521513227239975e-03f,-5.812659960190146e-03f,1.642115364852495e-02f,-3.878811372177957e-02f,8.330480144968889e-02f,-1.825748718642029e-01f,6.261390773723937e-01f,6.261390773723937e-01f,-1.825748718642029e-01f,8.330480144968889e-02f,-3.878811372177957e-02f,1.642115364852495e-02f,-5.812659960190146e-03f,1.521513227239975e-03f,-2.109001516749571e-04f,0.000000000000000e+00f},{-2.712540049036710e-04f,1.564349008099823e-03f,-5.447783160629145e-03f,1.458882766631249e-02f,-3.338968262387339e-02f,7.105816479007124e-02f,-1.622503565256817e-01f,8.965922426770334e-01f,2.890996118120723e-01f,-1.047434837657767e-01f,4.885552555232631e-02f,-2.239432023443359e-02f,9.140677071631138e-03f,-3.045218972441753e-03f,7.141920962698365e-04f,-7.149138607658700e-05f,0.000000000000000e+00f}};
    std::cout<<"wave,host,midi,frame,stationary_pitch_points,worst_relative_error_db,worst_abs_rms,worst_guard_loss_db,largest_original_rms\n";
    for(int wave=4;wave<=9;++wave){
        std::array<std::array<Spec,9>,17> specs;
        for(int f=0;f<=16;++f){
            const auto frame=phys->frameRead(wave,float(f)/16);
            const float* src=f==16?frame.second:frame.first;
            for(int mip=0;mip<9;++mip)specs[f][mip]=fftFrame(src+mip*512);
        }
        for(int host:{44100,48000,96000})for(int midi:{36,48,60,72,84,96}){
            double maxHz=rate(midi,2);std::array<double,17>worst{},worsta{},worstguard{},largest{};
            for(double semis:{-2.,-1.,0.,1.,2.}){
                double hz=rate(midi,semis),lod=std::clamp(std::log2(hz/(4.*host)*1024),0.,8.);
                int lo=int(lod),hi=std::min(lo+1,8);double fLod=lod-lo;
                std::array<double,len/2+1> errors{},guardLoss{};
                for(int h=0;h<=len/2;++h){
                    double norm=h*hz/host;
                    double y=std::clamp((h*maxHz/host-.43)/.055,0.,1.);double gain=.5+.5*std::cos(pi*y);
                    guardLoss[h]=(1-gain)*(1-gain);
                    double e=0;
                    for(int r=0;r<4;++r){
                        C t{};for(int k=0;k<17;++k)t+=double(poly[r][k])*std::polar(1.,-2*pi*norm*k);
                        t*=gain*std::polar(1.,2*pi*norm*(8.-r/4.));
                        e+=std::norm(t-C(1.))*.25;
                    }
                    errors[h]=e;
                }
                for(int f=0;f<=16;++f){
                    double energy=0,err=0,removed=0;
                    for(int h=0;h<=len/2;++h){
                        auto q=specs[f][lo][h]+fLod*(specs[f][hi][h]-specs[f][lo][h]);
                        double p=std::norm(q)*(h==0||h==len/2?1.:2.);
                        energy+=p;err+=p*errors[h];removed+=p*guardLoss[h];
                    }
                    largest[f]=std::max(largest[f],std::sqrt(energy));
                    worst[f]=std::max(worst[f],std::sqrt(err/std::max(1e-300,energy)));
                    worsta[f]=std::max(worsta[f],std::sqrt(err));
                    worstguard[f]=std::max(worstguard[f],std::sqrt(removed/std::max(1e-300,energy)));
                }
            }
            auto db=[](double x){return 20*std::log10(std::max(1e-300,x));};
            for(int f=0;f<17;++f)std::cout<<wave<<","<<host<<","<<midi<<","<<f<<",5,"<<std::setprecision(12)<<db(worst[f])<<","<<worsta[f]<<","<<db(worstguard[f])<<","<<largest[f]<<"\n";
        }
    }
}

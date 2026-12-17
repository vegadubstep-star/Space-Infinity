#include "../Source/AnalogueCircuit.h"
#include "../Source/SignatureVoicing.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
constexpr double pi=3.14159265358979323846;
void need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
uint32_t rng=0x719aa3bu;
float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)/16777215.f;}
double db(double ratio){return 20*std::log10(std::max(1.e-20,ratio));}
struct Stats{double sq=0,mean=0;float peak=0;int n=0;void add(float x){need(std::isfinite(x),"Nonfinite audio");sq+=double(x)*x;mean+=x;peak=std::max(peak,std::abs(x));++n;}double rms()const{return std::sqrt(sq/n);}};
void pitch(){
    double maxCents=0;
    for(int i=-15000;i<=15000;++i){
        double octave=i/100./1200.;
        maxCents=std::max(maxCents,std::abs(1200*std::log2(finePitchRatio(octave)/std::exp2(octave))));
    }
    for(double x:{-.5,.5,1.5,-1.5})need(finePitchRatio(x)==std::exp2(x),"large pitch fallback");
    need(maxCents<.00001,"fine drift error exceeds 0.00001 cents");
    std::cout<<"Max fine-drift error: "<<maxCents<<" cents\n";
}
void filters(){
    PreparedAnalogueSvf fast;double s1[2]{},s2[2]{},maxError=0;
    for(int i=0;i<240000;++i){
        double g=.0005+.8*std::pow(.5+.5*std::sin(i*.0003),3.);
        double k=.12+1.29*random();
        if(i%17==0)fast.prepare(g,k);else{g=fast.g;k=fast.damping;}
        const float sample=2*random()-1;
        auto a=fast.process(sample,s1),b=analogueSvf(sample,g,k,s2);
        for(size_t j=0;j<a.size();++j){need(std::isfinite(a[j]),"SVF instability");maxError=std::max(maxError,double(std::abs(a[j]-b[j])));}
    }
    need(maxError<2.e-6,"Prepared SVF response changed");
    AnalogueLadder ladder;AcidResonantFilter acid;
    std::array<double,4> a{},b{};
    double e1=0,e2=0;
    for(int i=0;i<100000;++i){
        double g=.001+.95*random();float drive=.25f+2.f*random(),x=2*random()-1;
        double in=std::tanh(x*drive)/drive;
        for(auto& z:a){const double y=g*in+(1-g)*z;z=2*y-z;in=y;}
        e1=std::max(e1,std::abs(double(ladder.process(x,g,0,drive))-in));
        auto c=acid.prepare(g,0,drive);double val=c.inverseDrive*std::tanh(x*.18f/c.inverseDrive),third=0;
        for(size_t j=0;j<4;++j){const double y=c.poles[j]*val+(1-c.poles[j])*b[j];b[j]=2*y-b[j];val=y;if(j==2)third=y;}
        e2=std::max(e2,std::abs(double(acid.processPrepared(x,c))-(.65f*val+.35f*third)/.18f));
    }
    need(e1<3.e-6&&e2<3.e-6,"Zero feedback solution differs from reference");
    std::cout<<"Prepared SVF max error "<<maxError<<", ladder/acid zero-feedback errors "<<e1<<"/"<<e2<<"\n";
}
void voicing(){
    for(double rate:{44100.,96000.,192000.,384000.}){
        infinity::SignatureCoefficients c;c.prepare(rate);double minDelta=20,maxDelta=-20,maxPeak=0;
        for(int midi=24;midi<=108;midi+=6){
            const double hz=440*std::exp2((midi-69)/12.);
            infinity::SignatureVoice fixed,adaptive,mono,bypassed;
            double phase=0;Stats a,b;
            for(int i=0;i<int(rate*.12);++i){
                phase+=hz/rate;if(phase>=1)phase-=1;
                const float raw=.7f*(float(2*phase-1)-analoguePolyBlep(phase,hz/rate));
                float x=raw,y=raw,z=raw,sideA=raw*.3f,sideB=sideA,zero=0,off=raw,offSide=sideA;
                fixed.oscillator(0,x,sideA,.65f,7,true,c);
                adaptive.oscillator(0,y,sideB,.65f,7,true,c,hz);
                mono.oscillator(0,z,zero,.65f,7,false,c,hz);
                bypassed.oscillator(0,off,offSide,0,7,true,c,hz);
                need(std::abs(y-z)<1.e-6&&zero==0,"Mono sum changed with width");
                need(off==raw&&offSide==raw*.3f,"Disabled voicing changed samples");
                if(i>rate*.045){a.add(x);b.add(y);}
            }
            const double delta=db(b.rms()/a.rms());minDelta=std::min(minDelta,delta);maxDelta=std::max(maxDelta,delta);maxPeak=std::max(maxPeak,double(b.peak));
            need(std::abs(delta)<1.7,"Key-tracked voicing excessive gain change");
            need(b.peak<1.1f,"Key-tracked oscillator peak");
        }
        need(std::max(std::abs(minDelta),std::abs(maxDelta))>.08,"No audible-range pitch profile difference");
        std::cout<<"Rate "<<rate<<" Hz, MIDI 24..108; adaptive dry RMS delta "<<minDelta<<" to "<<maxDelta<<" dB, peak "<<maxPeak<<"\n";
    }
}
volatile double sink=0;
template<class Fn>double bench(Fn fn){
    std::vector<double> t;
    for(int trial=0;trial<5;++trial){auto start=std::chrono::steady_clock::now();sink=fn();t.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());}
    std::sort(t.begin(),t.end());return t[2];
}
void cpu(){
    constexpr int n=900000;
    std::vector<double> exponents(n);std::vector<float> audio(n);
    for(int i=0;i<n;++i){exponents[i]=(random()-.5)*.1;audio[i]=random()*2-1;}
    auto oldPitch=bench([&]{double sum=0;for(double x:exponents)sum+=std::exp2(x);return sum;});
    auto newPitch=bench([&]{double sum=0;for(double x:exponents)sum+=finePitchRatio(x);return sum;});
    auto oldFilter=bench([&]{double l[2]{},r[2]{};double sum=0;for(float x:audio)sum+=analogueSvf(x,.081,.8,l)[0]+analogueSvf(-x,.081,.8,r)[0];return sum;});
    auto newFilter=bench([&]{double l[2]{},r[2]{};double sum=0;PreparedAnalogueSvf f;for(float x:audio){f.prepare(.081,.8);sum+=f.process(x,l)[0]+f.process(-x,r)[0];}return sum;});
    std::cout<<"Isolated kernel medians only (ms): exp2 "<<oldPitch<<" -> "<<newPitch<<"; stereo SVF "<<oldFilter<<" -> "<<newFilter<<"\n";
}
}
int main(){try{pitch();filters();voicing();cpu();std::cout<<"PASS Premium Dry Core\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

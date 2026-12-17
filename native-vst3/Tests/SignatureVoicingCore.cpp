#include "../Source/SignatureVoicing.h"
#include "../Source/AnalogueCircuit.h"
#include "../Source/CircuitVoicing.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
constexpr double pi=3.14159265358979323846;
constexpr float balanced=.65f;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
double db(double gain){return 20*std::log10(std::max(1.e-20,gain));}
uint32_t rng=0xa4876f2d;
float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)/8388607.5f-1;}
void bypass(){
    infinity::SignatureCoefficients c;c.prepare(192000);
    infinity::SignatureVoice state;
    for(int i=0;i<100000;++i){
        float m=random(),s=random(),l=random(),r=random(),om=m,os=s,ol=l,orr=r;
        state.oscillator(0,m,s,0,16,true,c);state.preFilter(m,s,0,c);state.resonanceBody(m,s,0,5,.9f,1000,c);state.postVca(l,r,0,c);
        require(m==om&&s==os&&l==ol&&r==orr,"zero signature not transparent");
    }
    require(infinity::signatureDrift(0,1,1)==1,"drift bypass");
    for(int i=0;i<3;++i)require(infinity::signatureCurve(.5f,0,1,i,true)==.5f,"authored envelope changed");
    for(float d:{-1.f,0.f,1.f})for(float k:{-1.f,0.f,1.f}){
        double cents=1200*std::log2(infinity::signatureDrift(1,d,k));
        require(std::abs(cents)<1.051&&std::abs(cents-(.70*d+.35*k))<.001,"signature drift too large");
    }
}
double sideLevel(double rate,double hz){
    infinity::SignatureCoefficients c;c.prepare(rate);
    infinity::SignatureVoice state;double in=0,out=0;
    for(int i=0;i<int(rate*.25);++i){
        float m=0,s=float(.5*std::sin(2*pi*hz*i/rate)),x=s;
        state.oscillator(0,m,s,balanced,7,true,c);
        require(m==0,"side leaked into mono");
        if(i>rate*.1){in+=double(x)*x;out+=double(s)*s;}
    }
    return db(std::sqrt(out/in));
}
void stereo(double rate){
    const auto low=sideLevel(rate,60),high=sideLevel(rate,4200);
    require(low<high-1.5&&high>-.9,"side contour does not focus bass");
    infinity::SignatureCoefficients c;c.prepare(rate);
    infinity::SignatureVoice a,b;
    for(int i=0;i<20000;++i){
        float m=random(),s=random(),x=m,z=0;
        a.oscillator(0,m,s,balanced,7,true,c);
        b.oscillator(0,x,z,balanced,7,false,c);
        require(m==x&&z==0,"mono sum or zero width changed");
    }
    std::cout<<"rate "<<rate<<" side gain at 60 Hz: "<<low<<" dB, 4.2 kHz: "<<high<<" dB\n";
}
void envelopes(double rate){
    for(bool amp:{true,false}){
        AnalogueEnvelope original,signature;
        const float attack=.012f,decay=.05f,sustain=.42f,release=.08f;
        for(int i=0;i<int(rate*.10);++i){
            original.next(false,rate,attack,decay,sustain,release,0,0,0,0);
            auto x=signature.next(false,rate,attack,decay,sustain,release,0,
                infinity::signatureCurve(0,0,balanced,0,amp),
                infinity::signatureCurve(0,0,balanced,1,amp),
                infinity::signatureCurve(0,0,balanced,2,amp));
            require(std::isfinite(x)&&x>=0&&x<=1.000001f,"envelope range");
            require(original.stage==signature.stage,"envelope timing changed");
        }
        require(signature.level==sustain,"sustain endpoint changed");
        for(int i=0;i<int(rate*.08)+12;++i){
            original.next(true,rate,attack,decay,sustain,release);
            signature.next(true,rate,attack,decay,sustain,release,0,0,0,
                infinity::signatureCurve(0,0,balanced,2,amp));
        }
        require(original.level==0&&signature.level==0,"release endpoint changed");
    }
}
struct Stats {double sum=0,energy=0,peak=0;int n=0;
    void add(double x){sum+=x;energy+=x*x;peak=std::max(peak,std::abs(x));++n;}
    double rms()const{return std::sqrt(energy/n);}
};
void colour(double rate){
    // Integer-cycle sine, and level matching by ratios of harmonic
    // amplitude to the measured fundamental rather than total loudness.
    infinity::SignatureCoefficients c;c.prepare(rate);infinity::SignatureVoice s;
    Stats dry,wet;double f1r=0,f1i=0,f2r=0,f2i=0,f3r=0,f3i=0;
    for(int i=0;i<int(rate);++i){
        const double phase=2*pi*200*i/rate;
        float m=float(.8*std::sin(phase)),side=0,x=m*.14f;
        s.preFilter(m,side,balanced,c);float l=(m+side)*.14f,r=(m-side)*.14f;s.postVca(l,r,balanced,c);
        require(l==r&&std::isfinite(l),"mono colour mismatch");
        if(i>=int(rate*.5)){
            dry.add(x);wet.add(l);
            f1r+=l*std::cos(phase);f1i+=l*std::sin(phase);
            f2r+=l*std::cos(2*phase);f2i+=l*std::sin(2*phase);
            f3r+=l*std::cos(3*phase);f3i+=l*std::sin(3*phase);
        }
    }
    const double fundamental=std::hypot(f1r,f1i),h2=db(std::hypot(f2r,f2i)/fundamental),h3=db(std::hypot(f3r,f3i)/fundamental),level=db(wet.rms()/dry.rms());
    require(h2>-65&&h2<-28&&h3>-65&&h3<-28,"excessive or missing harmonics");
    require(std::abs(level)<.8,"colour changed loudness excessively");
    require(std::abs(wet.sum/wet.n)<2.e-5,"DC residual");
    std::cout<<"rate "<<rate<<" colour delta "<<level<<" dB; H2 "<<h2<<" dBc, H3 "<<h3<<" dBc\n";
}
void resonance(double rate){
    infinity::SignatureCoefficients c;c.prepare(rate);infinity::SignatureVoice s;
    Stats in,out;
    for(int i=0;i<int(rate*.2);++i){
        float m=float(.3*std::sin(2*pi*110*i/rate)),side=0,x=m;
        s.resonanceBody(m,side,balanced,1,.9f,900,c);
        if(i>rate*.1){in.add(x);out.add(m);}
        float a=.123f,b=-.013f;infinity::SignatureVoice excluded;
        for(int mode:{2,3,6,7,8,9,10,11,12,13,14}){
            excluded.resonanceBody(a,b,1,mode,.95f,900,c);
            require(a==.123f&&b==-.013f,"non-LP leaked bass");
        }
    }
    const double gain=db(out.rms()/in.rms());
    require(gain>.15&&gain<.8,"low-pass resonance compensation outside target");
    std::cout<<"rate "<<rate<<" resonant LP support "<<gain<<" dB\n";
}
// Representative dry oversampled voice probe. Same oscillators, fixed phase,
// filter, VCA and existing circuit on both revisions. It is not the VST host.
struct Probe {
    infinity::SignatureCoefficients c;infinity::SignatureVoice s;
    infinity::CircuitVoicing existing;
    AnalogueLadder ladder;AnalogueEnvelope env;
    std::array<double,16> phase{},step{};
    std::array<float,16> weights{};
    double rate;int taps;float amount,normal;
    Probe(double sr,int count,float a):rate(sr),taps(count),amount(a){
        c.prepare(sr);existing.prepare(sr);float sum=0;
        for(int i=0;i<taps;++i){
            double spread=taps==1?0:2.*i/(taps-1)-1.;phase[i]=std::fmod(.317*i,1.);
            step[i]=220*std::exp2(spread*18/1200.)/rate;
            sum+=(weights[i]=float(1-.3*std::abs(spread)));
        }
        normal=sum/infinity::unisonBodyGain(weights.data(),taps);
    }
    float next(int n,bool timed=false){
        float m=0,side=0;
        for(int i=0;i<taps;++i){
            phase[i]+=step[i];if(phase[i]>=1)phase[i]-=1;
            const float v=(float(2*phase[i]-1)-analoguePolyBlep(phase[i],step[i]))*weights[i]/normal;
            m+=v;side+=v*.8f*(taps==1?0:2.f*i/(taps-1)-1);
        }
        if(amount>0)s.oscillator(0,m,side,amount,taps,taps>1,c);
        if(amount>0)s.preFilter(m,side,amount,c);
        m=ladder.process(m,.06,.4f,1.1f,.4f);
        if(amount>0)s.resonanceBody(m,side,amount,5,.4f,2200,c);
        float e=timed?env.next(n>int(rate*.3),rate,.006f,.18f,.72f,.12f,0,
                 infinity::signatureCurve(0,0,amount,0,true),infinity::signatureCurve(0,0,amount,1,true),infinity::signatureCurve(0,0,amount,2,true)):1.f;
        float l=existing.process((m+side)*.14f*e,0),r=existing.process((m-side)*.14f*e,1);
        if(amount>0)s.postVca(l,r,amount,c);
        return .5f*(l+r);
    }
};
void automation(){
    infinity::SignatureCoefficients c;c.prepare(192000);
    infinity::SignatureVoice state;
    for(int i=0;i<200000;++i){
        const float amount=.5f+.5f*float(std::sin(2*pi*i/12000.));
        float m=2.0f*random(),side=.5f*random();
        state.oscillator(i&1,m,side,amount,1+i%16,i%3!=0,c);
        state.preFilter(m,side,amount,c);state.resonanceBody(m,side,amount,i%15,.95f,20+(i%20000),c);
        float l=.14f*(m+side),r=.14f*(m-side);state.postVca(l,r,amount,c);
        require(std::isfinite(l)&&std::isfinite(r)&&std::abs(l)<2&&std::abs(r)<2,"unstable signature automation");
    }
}
void probe(){
    for(int voices:{1,7,16}){
        Probe original(192000,voices,0),signature(192000,voices,balanced);
        Stats a,b;constexpr int n=96000;
        std::vector<float> dry,wet;dry.reserve(n);wet.reserve(n);
        for(int i=0;i<n;++i){auto u=original.next(i,true),v=signature.next(i,true);require(std::isfinite(u)&&std::isfinite(v),"invalid dry voice");if(i>1000){a.add(u);b.add(v);dry.push_back(u);wet.push_back(v);}}
        const double match=a.rms()/b.rms();double difference=0;
        for(size_t i=0;i<dry.size();++i){const double d=dry[i]-wet[i]*match;difference+=d*d;}
        require(std::abs(match*b.rms()-a.rms())<1.e-9,"RMS matching failed");
        std::cout<<"dry "<<voices<<" taps: level-matched difference "<<db(std::sqrt(difference/dry.size())/a.rms())<<" dB relative to dry RMS\n";
        require(std::abs(db(b.rms()/a.rms()))<1.25,"dry voice loudness changed excessively");
        require(b.peak<a.peak*1.12,"dry voice transient headroom lost");
        std::cout<<"dry "<<voices<<" taps: RMS delta "<<db(b.rms()/a.rms())<<" dB, peak delta "<<db(b.peak/a.peak)<<" dB\n";
        std::array<double,3> before{},after{};
        for(int pass=0;pass<3;++pass)for(int mode=0;mode<2;++mode){
            Probe p(192000,voices,mode?balanced:0);
            Stats out;const auto start=std::chrono::steady_clock::now();
            for(int i=0;i<n;++i)out.add(p.next(i));
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            require(out.rms()>0,"benchmark optimized away");
            (mode?after:before)[pass]=ms;
        }
        std::sort(before.begin(),before.end());std::sort(after.begin(),after.end());
        std::cout<<"dry "<<voices<<" taps: isolated probe median original "<<before[1]<<" ms, signature "<<after[1]<<" ms, delta "<<100*(after[1]/before[1]-1)<<"%\n";
    }
}
}
int main(){
    try{
        bypass();automation();
        for(double rate:{48000.,96000.,192000.}){stereo(rate);envelopes(rate);colour(rate);resonance(rate);}
        probe();
        std::cout<<"PASS Signature Sound core\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}

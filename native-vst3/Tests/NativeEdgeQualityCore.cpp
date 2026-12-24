#include "../Source/NativeEdgeQuality.h"
#include "../Source/UnisonSawAvx2.h"
#include "../Source/CircuitVoicing.h"
#include "../Source/VoiceOnsetFade.h"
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
void testRawTriangle(){
    using namespace infinity::nativeedge;
    const auto& ramp=rawTriangleRamp();
    constexpr double pi=3.141592653589793238462643383;
    for(int rate:{44100,48000,96000})for(int hz:{110,220,440,880,1760,3520}){
        const double increment=double(hz)/rate;
        std::array<double,6> re{},im{};
        double foldRe=0,foldIm=0,oldRe=0,oldIm=0;
        const int folded=rate==48000&&hz==880?400:0;
        for(int i=0;i<rate;++i){
            const double phase=double((static_cast<long long>(i)*hz)%rate)/rate;
            const double x=ramp.sample(phase,increment);
            require(std::isfinite(x)&&x==ramp.sample(phase,-increment),"triangle slope finite reverse rate");
            require(std::abs(x+ramp.sample(wrap(phase+.5),increment))<2.e-6,"triangle half cycle symmetry");
            for(int k=0;k<6;++k){
                const int h=2*k+1;
                if(h*hz>=rate*.32)continue;
                const double a=2*pi*h*phase;
                re[k]+=x*std::cos(a);im[k]+=x*std::sin(a);
            }
            if(folded){
                const double a=2*pi*folded*i/rate,c=std::cos(a),s=std::sin(a);
                foldRe+=x*c;foldIm+=x*s;
                const double y=4*std::abs(phase-.5)-1;
                oldRe+=y*c;oldIm+=y*s;
            }
        }
        double worst=0;
        for(int k=0;k<6;++k){
            const int h=2*k+1;
            if(h*hz>=rate*.32)continue;
            const double ideal=4/(pi*pi*h*h)*rate;
            worst=(std::max)(worst,std::abs(20*std::log10(std::hypot(re[k],im[k])/ideal)));
        }
        require(worst<.075,"triangle intended in-band harmonic amplitude");
        if(folded){
            const double old=20*std::log10(std::hypot(oldRe,oldIm)/std::hypot(re[0],im[0]));
            const double current=20*std::log10((std::max)(1.e-20,std::hypot(foldRe,foldIm))/std::hypot(re[0],im[0]));
            std::cout<<"Raw triangle 48k/880Hz 400Hz fold "<<old<<" -> "<<current<<" dBc\n";
            require(current<-95&&old-current>30,"raw triangle 400Hz fold");
        }
        std::cout<<"Raw triangle "<<rate<<"/"<<hz<<" max intended harmonic error "<<worst<<" dB\n";
    }
    require(ramp.sample(0.,0.)==1.f&&ramp.sample(.5,0.)==-1.f&&ramp.sample(.37,.5)==0.f,"triangle zero and Nyquist");
}
void testTriangleVector(){
#if defined(__x86_64__) || defined(_M_X64)
    if(!infinity::sawAvx2Available())return;
    using namespace infinity::nativeedge;
    const auto& ramp=rawTriangleRamp();
    std::mt19937_64 rng(532);std::uniform_real_distribution<double> u(0,1);
    std::array<double,16> p{},q{},rates{},spread{};
    std::array<float,16> weight{},pan{};
    auto seed=[&]{
        for(int i=0;i<16;++i){
            p[i]=u(rng);spread[i]=(i-7.5)/7.5;rates[i]=std::exp2((i-7.5)*.0075);
            weight[i]=float(u(rng)*.1);pan[i]=float(spread[i]);
        }
        q=p;
    };
    auto compare=[&](double pitch,double detune,float gain,float width){
        float old=.014f,newer=old,oldSide=-.019f,newSide=oldSide;
        for(int i=0;i<16;++i){
            const double d=pitch*rates[i]*(detune==0.?1.:1.+detune*spread[i]);
            p[i]=wrap(p[i]+d);const float v=ramp.sample(p[i],d)*(gain*weight[i]);
            old+=v;if(width>0.f)oldSide+=v*width*pan[i];
        }
        renderTriangle16Avx2(ramp,q.data(),rates.data(),spread.data(),weight.data(),pan.data(),pitch,detune,gain,width,newer,newSide);
        require(p==q&&old==newer&&oldSide==newSide,"triangle exact phase/mix parity");
    };
    for(int i=0;i<300000;++i){seed();compare(.00005+.25*u(rng),(u(rng)-.5)*.15,float(.1+u(rng)),float(u(rng)));}
    seed();
    for(int i=0;i<40000;++i){
        // Sustained moving phases, support-boundary crossings, dense
        // overlapping correction fallback and occasional reverse rate.
        const double pitch=(i%7==0?-.01:(i%2?.03125:.0625))*(.95+.1*double(i%127)/126);
        compare(pitch,.1*std::sin(.014*i),.71f,i%5==0?0.f:.87f);
    }
    std::cout<<"Raw triangle vector: 300000 random + 40000 moving exact phase/mix stacks\n";
#endif
}
void testCircuitOnset(){
    using infinity::VoiceOnsetFade;
    // Ramp semantics, including old output tail, no second new-signal fade,
    // and disabled de-click. Identity circuit: exact legacy mix.
    for(int length:{72,192}){
        int before=length,legacy=length;
        for(int frame=0;frame<=length;++frame){
            float l=.3f,r=-.17f,oldL=l,oldR=r;
            VoiceOnsetFade::beforeCircuit(l,r,before,length,true);
            VoiceOnsetFade::finish(l,r,.11f,-.09f,before,length,true);
            VoiceOnsetFade::beforeCircuit(oldL,oldR,legacy,length,false);
            VoiceOnsetFade::finish(oldL,oldR,.11f,-.09f,legacy,length,false);
            require(std::abs(l-oldL)<=1.e-7f&&std::abs(r-oldR)<=1.e-7f&&before==legacy,"onset identity/voice-steal tail");
            if(frame==0)require(l==.11f&&r==-.09f,"first sample exact old output");
            if(frame==length)require(l==.3f&&r==-.17f,"fade reaches full signal");
        }
    }
    // Exact native StepTable + actual CircuitVoicing; stationary waveform
    // repeats every 2048 samples. Nonperiodic difference in the early window
    // isolates circuit state settling, rather than stationary folded energy.
    constexpr double step=150./4096.;
    double sumOld=0,sumNew=0;
    for(int length:{72,192})for(bool clean:{false,true})for(double initial:{0.,.25,.5,.75}){
        infinity::CircuitVoicing oldCircuit,newCircuit;
        oldCircuit.prepare(48000);newCircuit.prepare(48000);
        int remainingOld=length,remainingNew=length;
        double phase=initial;
        std::array<float,2048> oldHistory{},newHistory{};
        double oldResidual=0,newResidual=0,lateDelta=0;
        for(int n=0;n<32768;++n){
            phase=infinity::nativeedge::wrap(phase+step);
            const float sample=.14f*infinity::nativeedge::sawWith(infinity::nativeedge::table(clean),phase,step);
            float a=sample,b=sample,c=sample,d=sample;
            VoiceOnsetFade::beforeCircuit(a,b,remainingOld,length,false);
            VoiceOnsetFade::beforeCircuit(c,d,remainingNew,length,true);
            a=oldCircuit.process(a,0);b=oldCircuit.process(b,1);
            c=newCircuit.process(c,0);d=newCircuit.process(d,1);
            VoiceOnsetFade::finish(a,b,0,0,remainingOld,length,false);
            VoiceOnsetFade::finish(c,d,0,0,remainingNew,length,true);
            const int j=n%2048;
            if(n>=6144&&n<8192){
                const double x=a-oldHistory[size_t(j)],y=c-newHistory[size_t(j)];
                oldResidual+=x*x;newResidual+=y*y;
            }
            oldHistory[size_t(j)]=a;newHistory[size_t(j)]=c;
            if(n>=24576)lateDelta=(std::max)(lateDelta,std::abs(double(c)-a));
            require(std::isfinite(c)&&c==d,"symmetric finite circuit onset");
        }
        std::cout<<"Circuit onset length "<<length<<" clean "<<clean<<" phase "<<initial
                 <<" early period residual "<<oldResidual<<" -> "<<newResidual<<" settled max delta "<<lateDelta<<'\n';
        // Measured phase sweep; DC protection and stable waveform preserved.
        sumOld+=oldResidual;sumNew+=newResidual;
        require(newResidual<1.e-9,"bounded early circuit settling memory");
        require(lateDelta<=1.e-6,"settled circuit sound unchanged");
    }
    require(sumNew<sumOld*.1,"phase sweep aggregate circuit settling reduction");
}
}
int main(int argc,char** argv){
    try{
        infinity::nativeedge::prepare();
        if(argc==1){testCircuitOnset();testRawTriangle();testTriangleVector();}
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
            const bool shared=argc>=6&&(std::string(argv[5])=="shared"||std::string(argv[5])=="positive");
            const bool positive=argc>=6&&std::string(argv[5])=="positive";
            const bool disjoint=argc>=6&&(std::string(argv[5])=="disjoint"||std::string(argv[5])=="disjoint-vector");
            const bool disjointVector=argc>=6&&std::string(argv[5])=="disjoint-vector";
            const bool adjacent=argc>=6&&std::string(argv[5])=="adjacent";
            const bool prepared=argc>=6&&(std::string(argv[5])=="prepared"||adjacent);
            const bool clean=argc==7;
            const auto& t=infinity::nativeedge::table(clean);
            const bool vectorAvailable=infinity::sawAvx2Available();
            for(int i=0;i<sr;++i){
                phase=infinity::nativeedge::wrap(phase+d);
                const float raw=shape==0?float(2*phase-1):(phase<.48?1.f:-1.f);
                const float p=shape==0?raw-blep(phase,d):raw+blep(phase,d)-blep(phase-.48,d);
                float a=0,side=0;
                if(prepared){
#if defined(__x86_64__) || defined(_M_X64)
                    if(vectorAvailable){
                        const double extent=d*t.radius;
                        const int mode=shape==0?(extent<.5?0:extent<1.?3:-1):(extent<.24?2:extent<.48?1:-1);
                        if(mode>=0&&adjacent)
                            infinity::nativeedge::renderAdjacentPreparedStack16Avx2(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,mode,a,side);
                        else if(mode>=0)
                            infinity::nativeedge::renderPreparedStack16Avx2(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,mode,a,side);
                        else
                            infinity::nativeedge::renderStackAvx2(t,phases.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,shape==1,a,side);
                    }else
#endif
                    if(shape==0)infinity::nativeedge::renderSharedStack<false>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
                    else infinity::nativeedge::renderSharedStack<true>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
                }else if(disjoint&&shape==1&&d*t.radius<.24){
#if defined(__x86_64__) || defined(_M_X64)
                    if(disjointVector&&vectorAvailable)
                        infinity::nativeedge::renderDisjointPulse16Avx2(t,phases.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,a,side);
                    else
#endif
                    infinity::nativeedge::renderDisjointPulse16(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,a,side);
                }else if((positive||disjoint)&&(shape==0||d*t.radius<.48)){
                    if(shape==0)infinity::nativeedge::renderPositive16<false>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,a,side);
                    else infinity::nativeedge::renderPositive16<true>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,a,side);
                }else if(shared||disjoint){
                    if(shape==0)infinity::nativeedge::renderSharedStack<false>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
                    else infinity::nativeedge::renderSharedStack<true>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
                }else if(!stack)a=shape==0?infinity::nativeedge::sawWith(t,phase,d):infinity::nativeedge::pulseWith(t,phase,d);
                else{
#if defined(__x86_64__) || defined(_M_X64)
                    if(vectorAvailable)infinity::nativeedge::renderStackAvx2(t,phases.data(),rates.data(),weights.data(),pan.data(),d,.48,1,0,shape==1,a,side);
                    else
#endif
                    if(shape==0)infinity::nativeedge::renderSharedStack<false>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
                    else infinity::nativeedge::renderSharedStack<true>(t,phases.data(),rates.data(),rates.data(),weights.data(),pan.data(),16,d,.48,1,0,a,side);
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
        float maxMid=0,maxSide=0,maxSharedMid=0,maxSharedSide=0;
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
                std::array<double,16> inverse{};
                for(int i=0;i<16;++i)inverse[i]=1./rates[i];
                x=phase;mid=side=0;
                if(pulse)infinity::nativeedge::renderSharedStack<true>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),16,pitch,duty,.12f,.9f,mid,side);
                else infinity::nativeedge::renderSharedStack<false>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),16,pitch,duty,.12f,.9f,mid,side);
                require(x==y,"shared reciprocal phase parity");
                maxSharedMid=std::max(maxSharedMid,std::abs(mid-refMid));maxSharedSide=std::max(maxSharedSide,std::abs(side-refSide));
                require(maxSharedMid<1.e-6f&&maxSharedSide<1.e-6f,"shared reciprocal sinc edge stack parity");
                // Test actual optimized full 16 stack only when its
                // production eligibility bounds hold, including arbitrary
                // duty and all overlapping edges within each plateau.
                const double maxStep=pitch*(*std::max_element(rates.begin(),rates.end()));
                if(maxStep<.5&&(!pulse||maxStep*t.radius<(std::min)(duty,1.-duty))){
                    x=phase;mid=side=0;
                    if(pulse)infinity::nativeedge::renderPositive16<true>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,mid,side);
                    else infinity::nativeedge::renderPositive16<false>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,mid,side);
                    require(x==y&&std::abs(mid-refMid)<1.e-6f&&std::abs(side-refSide)<1.e-6f,"fixed positive stack phase/mix parity");
                }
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
        std::cout<<"Shared reciprocal stack max mix error "<<maxSharedMid<<" / "<<maxSharedSide<<'\n';
        std::cout<<"Native edge stack maximum SIMD mix error "<<maxMid<<" / "<<maxSide<<'\n';

        // Smooth changing pitch and detune coefficients: refresh shared
        // reciprocals at the actual ramp rate, never hold an obsolete ratio.
        for(bool clean:{false,true})for(bool pulse:{false,true}){
            const auto& t=infinity::nativeedge::table(clean);
            std::array<double,16> x{},y{},rates{},inverse{},spread{};
            std::array<float,16> weights{},pan{};
            for(int i=0;i<16;++i){x[i]=y[i]=uniform(random);spread[i]=2.*i/15.-1.;weights[i]=.5f;pan[i]=float(spread[i]);}
            for(int sample=0;sample<10000;++sample){
                const double pitch=.008+.006*std::sin(sample*.001);
                const double detune=.02+.018*std::sin(sample*.003);
                const double duty=.48+.12*std::sin(sample*.002);
                for(int i=0;i<16;++i){rates[i]=std::exp2(detune*spread[i]);inverse[i]=1./rates[i];}
                float m=0,s=0,refM=0,refS=0;
                if(pulse){
                    const auto extent=pitch*(*std::max_element(rates.begin(),rates.end()))*t.radius;
                    if(extent<.5*(std::min)(duty,1.-duty)&&pitch*t.radius>=.06)
                        infinity::nativeedge::renderDisjointPulse16(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,m,s);
                    else if(extent<(std::min)(duty,1.-duty))
                        infinity::nativeedge::renderPositive16<true>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,m,s);
                    else infinity::nativeedge::renderSharedStack<true>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),16,pitch,duty,.12f,.9f,m,s);
                    infinity::nativeedge::renderStack<true>(t,y.data(),rates.data(),spread.data(),weights.data(),pan.data(),16,pitch,0.,duty,.12f,.9f,refM,refS);
                }else{
                    infinity::nativeedge::renderPositive16<false>(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,.9f,m,s);
                    infinity::nativeedge::renderStack<false>(t,y.data(),rates.data(),spread.data(),weights.data(),pan.data(),16,pitch,0.,duty,.12f,.9f,refM,refS);
                }
                require(x==y&&std::abs(m-refM)<1.e-6f&&std::abs(s-refS)<1.e-6f,"moving shared pitch/detune/duty parity");
            }
        }
        // Exercise 60k strictly disjoint stacks including values immediately
        // below the bound, arbitrary duty, partial gains, zero width and
        // moving tap ratios. Phase and ordered accumulation are preserved.
        float disjointMidDelta=0,disjointSideDelta=0;
        for(bool clean:{false,true})for(int trial=0;trial<30000;++trial){
            const auto& t=infinity::nativeedge::table(clean);
            std::array<double,16> phase{},rates{},inverse{};
            std::array<float,16> weights{},pan{};
            const double duty=.03+.94*uniform(random);
            double maxRate=0.;
            for(int i=0;i<16;++i){
                phase[i]=uniform(random);rates[i]=.7+.6*uniform(random);inverse[i]=1./rates[i];
                maxRate=(std::max)(maxRate,rates[i]);weights[i]=i%5==0?0.f:float(uniform(random));pan[i]=float(2*uniform(random)-1);
            }
            const double pitch=.5*(std::min)(duty,1.-duty)/(t.radius*maxRate)*(trial%4==0?.999999999:.001+.998*uniform(random));
            const float width=trial%7==0?0.f:.9f;
            auto y=phase,x=phase;
            float rm=0,rs=0,m=0,s=0;
            infinity::nativeedge::renderPositive16<true>(t,y.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,rm,rs);
            infinity::nativeedge::renderDisjointPulse16(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,m,s);
            disjointMidDelta=(std::max)(disjointMidDelta,std::abs(m-rm));disjointSideDelta=(std::max)(disjointSideDelta,std::abs(s-rs));
            require(x==y&&std::abs(m-rm)<1.e-6f&&std::abs(s-rs)<1.e-6f,"disjoint scalar phase/mix parity");
#if defined(__x86_64__) || defined(_M_X64)
            if(infinity::sawAvx2Available()){
                y=phase;x=phase;rm=rs=m=s=0;
                infinity::nativeedge::renderStackAvx2(t,y.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,true,rm,rs);
                infinity::nativeedge::renderDisjointPulse16Avx2(t,x.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,m,s);
                disjointMidDelta=(std::max)(disjointMidDelta,std::abs(m-rm));disjointSideDelta=(std::max)(disjointSideDelta,std::abs(s-rs));
                require(x==y&&std::abs(m-rm)<1.e-6f&&std::abs(s-rs)<1.e-6f,"disjoint AVX2 phase/mix parity");
            }
#endif
        }
        std::cout<<"Disjoint pulse stack max mix error "<<disjointMidDelta<<" / "<<disjointSideDelta<<'\n';
#if defined(__x86_64__) || defined(_M_X64)
        // Every new dispatch mode, including full non-unit duty, phases
        // exactly at onset/plateau edges, support-boundary neighboring
        // pitches and zero weights/width.
        if(infinity::sawAvx2Available()){
            float preparedMid=0,preparedSide=0;
            for(bool clean:{false,true})for(int mode=0;mode<4;++mode)for(int trial=0;trial<15000;++trial){
                const auto& t=infinity::nativeedge::table(clean);
                std::array<double,16> phase{},rates{},inverse{};
                std::array<float,16> weights{},pan{};
                const double duty=.03+.94*uniform(random);
                const double shorter=(std::min)(duty,1.-duty);
                double maxRate=0;
                for(int i=0;i<16;++i){
                    phase[i]=trial%11==0?(i%3==0?0.:i%3==1?duty:1.):uniform(random);
                    rates[i]=.7+.6*uniform(random);inverse[i]=1./rates[i];maxRate=(std::max)(maxRate,rates[i]);
                    weights[i]=i%5==0?0.f:float(uniform(random));pan[i]=float(2*uniform(random)-1);
                }
                const double bound=mode==0?.5:mode==3?1.:mode==2?.5*shorter:shorter;
                const double pitch=bound/(t.radius*maxRate)*(trial%4==0?.999999999:.001+.998*uniform(random));
                const float width=trial%7==0?0.f:.9f;
                const bool pulse=mode==1||mode==2;
                auto x=phase,y=phase,z=phase;
                float m=0,s=0,rm=0,rs=0,zmid=0,zside=0;
                infinity::nativeedge::renderAdjacentPreparedStack16Avx2(t,z.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,mode,zmid,zside);
                infinity::nativeedge::renderPreparedStack16Avx2(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,mode,m,s);
                infinity::nativeedge::renderStackAvx2(t,y.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,pulse,rm,rs);
                preparedMid=(std::max)(preparedMid,std::abs(m-rm));preparedSide=(std::max)(preparedSide,std::abs(s-rs));
                require(x==y&&std::abs(m-rm)<1.e-6f&&std::abs(s-rs)<1.e-6f,"prepared AVX2 phase/mix parity");
                require(x==z&&m==zmid&&s==zside,"adjacent AVX2 exact phase/mix parity");
            }
            // Moving pitch/ratio/duty and stereo, with actual persistent
            // phases across all dispatch boundaries and fallback. Preserve
            // phase even when a tap gain is zero.
            for(bool clean:{false,true})for(bool pulse:{false,true}){
                const auto& t=infinity::nativeedge::table(clean);
                std::array<double,16> x{},y{},z{},rates{},inverse{};
                std::array<float,16> weights{},pan{};
                for(int i=0;i<16;++i){x[i]=y[i]=z[i]=uniform(random);pan[i]=float(2*uniform(random)-1);}
                for(int n=0;n<10000;++n){
                    const double pitch=.0005+.065*(.5+.5*std::sin(.007*n));
                    const double duty=.05+.9*(.5+.5*std::sin(.0023*n));
                    double maxRate=0.;
                    for(int i=0;i<16;++i){
                        rates[i]=1.+(.05+.04*std::sin(.0017*n))*(i/7.5-1.);
                        inverse[i]=1./rates[i];maxRate=(std::max)(maxRate,rates[i]);
                        weights[i]=n%5==0&&i%4==0?0.f:.6f;
                    }
                    const double extent=pitch*maxRate*t.radius,shorter=(std::min)(duty,1.-duty);
                    const int mode=pulse?(extent<.5*shorter?2:extent<shorter?1:-1):(extent<.5?0:extent<1.?3:-1);
                    const float width=float(.5+.5*std::sin(.0031*n));
                    float m=0,s=0,rm=0,rs=0;
                    if(mode>=0)
                        infinity::nativeedge::renderPreparedStack16Avx2(t,x.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,mode,m,s);
                    else
                        infinity::nativeedge::renderStackAvx2(t,x.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,pulse,m,s);
                    float zm=0,zs=0;
                    if(mode>=0&&pitch*t.radius>=.08)
                        infinity::nativeedge::renderAdjacentPreparedStack16Avx2(t,z.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,mode,zm,zs);
                    else if(mode>=0)
                        infinity::nativeedge::renderPreparedStack16Avx2(t,z.data(),rates.data(),inverse.data(),weights.data(),pan.data(),pitch,duty,.12f,width,mode,zm,zs);
                    else
                        infinity::nativeedge::renderStackAvx2(t,z.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,pulse,zm,zs);
                    require(x==z&&m==zm&&s==zs,"moving adjacent AVX2 exact phase/mix parity");
                    infinity::nativeedge::renderStackAvx2(t,y.data(),rates.data(),weights.data(),pan.data(),pitch,duty,.12f,width,pulse,rm,rs);
                    preparedMid=(std::max)(preparedMid,std::abs(m-rm));preparedSide=(std::max)(preparedSide,std::abs(s-rs));
                    require(x==y&&std::abs(m-rm)<1.e-6f&&std::abs(s-rs)<1.e-6f,"moving prepared AVX2 phase/mix parity");
                }
            }
            std::cout<<"Prepared and adjacent AVX2 120000 randomized stacks + 40000 moving frames; adjacent exact; prepared max mix error "<<preparedMid<<" / "<<preparedSide<<'\n';
        }
#endif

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

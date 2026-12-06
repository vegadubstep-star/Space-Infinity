#include "../Source/AnalogueCircuit.h"
#include "fixtures/LegacyAnalogueCircuit.h"
#include <iostream>
#include <stdexcept>

namespace {
void need(bool value,const char* why){if(!value)throw std::runtime_error(why);}
}
int main(){try{
    constexpr double pi=3.14159265358979323846;
    int checks=0;
    double worstLowLevelRelativeError=0,oldLowLevelRelativeError=0;
    for(double rate:{176400.,192000.,384000.,768000.})
    for(double cutoff:{80.,600.,5000.})
    for(float resonance:{0.f,.4f,.9f}){
        AnalogueLadder filter;legacyanalogue::AnalogueLadder old;
        const double t=std::tan(pi*cutoff/rate),g=t/(1+t);
        constexpr float input=1.e-8f;
        const double feedback=4.0f*resonance,expected=input*(1+feedback*.25)/(1+feedback);
        float last=0,previous=0;
        for(int n=0;n<int(rate*1.0);++n){last=filter.process(input,g,resonance,1);previous=old.process(input,float(g),resonance,1);}
        const double error=std::abs(last/expected-1);
        worstLowLevelRelativeError=std::max(worstLowLevelRelativeError,error);
        oldLowLevelRelativeError=std::max(oldLowLevelRelativeError,std::abs(previous/expected-1));
        if(!(std::isfinite(last)&&error<.002))std::cerr<<rate<<" Hz / cutoff "<<cutoff<<" / res "<<resonance<<" got "<<last<<" expected "<<expected<<" error "<<error<<"\n";
        need(std::isfinite(last)&&error<.002,"ladder low-level DC gain inaccurate");
        filter.reset();need(filter.process(0,g,resonance,1)==0,"ladder reset retains signal");++checks;
    }
    double acidWorst=0;
    for(double rate:{176400.,192000.,384000.,768000.})
    for(float resonance:{0.f,.4f,.9f}){
        AcidResonantFilter filter;
        const double g=std::tan(pi*600/rate),feedback=4.2f*std::pow(std::clamp(resonance/.95f,0.f,1.f),1.25f);
        constexpr float input=1.e-8f;const double expected=input*(1+.5f*feedback)/(1+feedback);
        float last=0;for(int n=0;n<int(rate*.5);++n)last=filter.process(input,g,resonance,.8f);
        const double error=std::abs(last/expected-1);acidWorst=std::max(acidWorst,error);
        if(!(std::isfinite(last)&&error<.002))std::cerr<<"acid "<<rate<<" res "<<resonance<<" got "<<last<<" expected "<<expected<<" error "<<error<<"\n";
        need(std::isfinite(last)&&error<.002,"acid low-level solve loses quiet signal");
        filter.reset();need(filter.process(0,g,resonance,.8f)==0,"acid reset retains signal");++checks;
    }
    // Changing a held sustain level has the same physical one-millisecond
    // time constant, independent of the internal processing rate.
    double envelopeWorst=0;
    for(double rate:{44100.,48000.,96000.,176400.,192000.,384000.,768000.}){
        AnalogueEnvelope env;env.stage=2;env.level=.8f;
        const int samples=int(rate*.001);
        for(int n=0;n<samples;++n)env.next(false,rate,.01f,.1f,.2f,.1f);
        const double expected=.2+.6*std::exp(-samples/(rate*.001));
        const double error=std::abs(env.level-expected);envelopeWorst=std::max(envelopeWorst,error);
        need(error<2.e-5,"sustain response depends on sample rate");++checks;
        // Release captures the actual voltage during attack and finishes at zero.
        AnalogueEnvelope attack;for(int n=0;n<int(rate*.003);++n)attack.next(false,rate,.05f,.1f,.6f,.002f);
        const float level=attack.level;float previous=level;
        for(int n=0;n<int(rate*.002)+2;++n){const float x=attack.next(true,rate,.05f,.1f,.6f,.002f);need(x<=previous+1.e-6f&&x>=0,"release jumps or reverses");previous=x;}
        need(attack.level==0,"release endpoint not silent");++checks;
    }
    // Analytic bilinear low-pass response at low cutoffs, including the highest
    // supported 4x rate, measured by coherent quadrature after settling.
    double responseWorst=0;
    for(double rate:{176400.,192000.,384000.,768000.})
    for(double cutoff:{20.,80.,400.})
    for(double resonance:{0.,.9}){
        double state[2]{};const double g=std::tan(pi*cutoff/rate),k=1.4142-1.34*resonance;
        const double omega=2*pi*cutoff/rate;
        const int settle=int(std::ceil(rate*20/cutoff)),count=int(std::ceil(rate*8/cutoff));
        double xx=0,xy=0,yy=0,yx=0;
        for(int n=0;n<settle+count;++n){const double si=std::sin(omega*n),co=std::cos(omega*n);const auto y=analogueSvf(float(si*.001),g,k,state);
            need(std::isfinite(y[0]),"SVF non-finite");
            if(n>=settle){xx+=si*si;xy+=si*co;yy+=co*co;yx+=y[0]*si; /* LP is -90 degrees at cutoff */}
        }
        // A second independent run captures cosine projection without keeping audio.
        state[0]=state[1]=0;double yc=0;
        for(int n=0;n<settle+count;++n){const auto y=analogueSvf(float(.001*std::sin(omega*n)),g,k,state);if(n>=settle)yc+=y[0]*std::cos(omega*n);}
        const double determinant=xx*yy-xy*xy;
        const double sinGain=(yx*yy-yc*xy)/determinant,cosGain=(yc*xx-yx*xy)/determinant;
        const double amplitude=std::hypot(sinGain,cosGain),expected=.001/k;
        const double error=std::abs(amplitude/expected-1);responseWorst=std::max(responseWorst,error);
        need(error<.0005,"SVF low cutoff departs from analytic response");++checks;
    }
    std::cout<<"Analogue precision cases "<<checks<<"\nLadder relative DC error "<<worstLowLevelRelativeError
             <<" (frozen float reference "<<oldLowLevelRelativeError<<")\nAcid relative DC error "<<acidWorst
             <<"\nSustain absolute response error "<<envelopeWorst<<"\nSVF relative response error "<<responseWorst<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

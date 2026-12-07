#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
namespace studio {
// Delay MIDI-onset pulses alongside the wet audio. Each echo gets its own
// length envelope; the dry signal and audio feedback path remain untouched.
class DelayRepeatShaper {
public:
    struct Settings {int mode=0;float left=.18f,right=.18f,softness=.25f;};
    void prepare(double rate){sr=rate;const auto size=size_t(rate*4)+8;for(auto& b:triggers)b.assign(size,0);position=0;pending=0;mixPole=-std::expm1(-1/(rate*.003));age.fill(1.e12);previous.fill(0);cooldown.fill(0);mix=0;}
    void configure(Settings value){s=value;}
    void noteOn(){pending=1;}
    std::array<float,2> process(float l,float r,float leftSamples,float rightSamples,int routing,float feedback){
        const std::array<float,2> pulse{read(0,leftSamples),read(1,rightSamples)};const float fb=std::clamp(feedback,0.f,.95f);
        if(routing==2){triggers[0][position]=pending+pulse[1]*fb*fb;triggers[1][position]=pulse[0];}
        else if(routing==3){triggers[0][position]=pending;triggers[1][position]=pulse[0]+pulse[1]*fb;}
        else if(routing==4){triggers[0][position]=pending+pulse[1]*fb;triggers[1][position]=pulse[0]*fb;}
        else for(int ch=0;ch<2;++ch)triggers[size_t(ch)][position]=pending+pulse[size_t(ch)]*fb;
        pending=0;position=(position+1)%triggers[0].size();std::array<float,2> wet{l,r};
        const double target=s.mode?1.:0.;mix+=(target-mix)*mixPole;if(std::abs(target-mix)<1.e-5f)mix=target;
        for(size_t ch=0;ch<2;++ch){if(cooldown[ch]>0)--cooldown[ch];if(pulse[ch]>1.e-7f&&previous[ch]<=1.e-7f&&cooldown[ch]==0){age[ch]=0;cooldown[ch]=int(sr*.0005);}previous[ch]=pulse[ch];
            if(s.mode==0&&mix<1.e-5f){mix=0;age[ch]+=1;continue;}
            const double length=std::max(.005,double(ch?s.right:s.left))*sr,edge=std::max(sr*.0005,length*std::clamp(double(s.softness),0.,1.)*.45);
            const auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};
            const auto opening=smooth(age[ch]/(sr*(.0005+.0015*std::clamp(double(s.softness),0.,1.))));
            double gain=0;if(age[ch]<length){const auto end=smooth((length-age[ch])/edge);gain=s.mode==2?opening*std::exp(-6.90775527898*age[ch]/length)*end:s.mode==3?smooth(age[ch]/std::max(1.,length-edge))*end:opening*end;}
            age[ch]+=1;
            // Exact dry/wet bypass at the default, including tiny samples.
            wet[ch]*=float(1+mix*(gain-1));
        }
        return wet;
    }
private:
    float read(size_t ch,float samples)const{const auto& b=triggers[ch];double at=double(position)-std::clamp(double(samples),1.,double(b.size()-3));if(at<0)at+=double(b.size());const auto a=size_t(at);const float f=float(at-a);return b[a]+f*(b[(a+1)%b.size()]-b[a]);}
    Settings s;double sr=48000;std::array<std::vector<float>,2> triggers;size_t position=0;float pending=0;double mix=0,mixPole=0;std::array<double,2> age{};std::array<float,2> previous{};std::array<int,2> cooldown{};
};
}

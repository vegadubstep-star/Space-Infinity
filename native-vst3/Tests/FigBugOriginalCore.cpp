#include "../Source/FigBugOriginalCore.h"
#include <chrono>
#include <iostream>
#include <array>
#include <vector>
#include <stdexcept>
using namespace infinity;
namespace original=infinity::figbug_original;
static rebuild::TableBank bank;
struct Note{original::WTVoicedStereoOscillator a{8},b{8};int midi=60;};
int main(int argc,char**){
    const bool strict=argc>1; int failed=0;
    bank.prepare();
    for(const auto [rate,block]:std::array<std::pair<int,int>,4>{{{44100,128},{48000,64},{48000,128},{96000,128}}}){
        original::Wavetable waveA,waveB;
        waveA.addTable(new original::BandLimitedLookupTable(bank,rebuild::Wave::Saw,rate));
        waveB.addTable(new original::BandLimitedLookupTable(bank,rebuild::Wave::Triangle,rate));
        std::array<Note,24> notes{};
        int chord[]{48,51,55,58,60,63,67,70};
        for(int i=0;i<24;++i){
            auto& n=notes[i];n.midi=chord[i%8]+2*(i/8);
            n.a.setSampleRate(rate);n.b.setSampleRate(rate);
            n.a.setWavetable(&waveA);n.b.setWavetable(&waveB);
            float phases[8];for(int j=0;j<8;++j)phases[j]=(j+.21f*(i%4))/8.f;
            n.a.noteOn(phases);n.b.noteOn(phases);
        }
        original::WTVoicedStereoOscillatorParams p;p.voices=8;p.gain=.25f;p.spread=1.f;
        std::array<float,128> l{},r{},outL{},outR{};
        std::vector<double> times;times.reserve(720);double energy=0;
        for(int k=0;k<752;++k){
            auto start=std::chrono::steady_clock::now();
            p.detune=.6f+.35f*std::sin(float(k)*.17f);
            outL.fill(0);outR.fill(0);
            for(int i=0;i<24;++i){
                auto& n=notes[i];original::juce::AudioSampleBuffer b(l.data(),r.data(),block);b.clear();
                n.a.processAdding(float(n.midi),p,b);n.b.processAdding(float(n.midi+12),p,b);
                for(int j=0;j<block;++j){outL[j]+=l[j]/24.f;outR[j]+=r[j]/24.f;}
            }
            if(k>=32)times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
            for(int j=0;j<block;++j){if(!std::isfinite(outL[j])||!std::isfinite(outR[j]))throw std::runtime_error("nonfinite upstream output");energy+=outL[j]*outL[j]+outR[j]*outR[j];}
        }
        if(!(energy>0))return 1;
        const auto deadline=1000.*block/rate;int misses=0;for(double v:times)misses+=v>deadline;
        std::sort(times.begin(),times.end());
        if(strict&&(misses>0||times[712]>.6*deadline))++failed;
        std::cout<<"ORIGINAL_GIN_8 voices=24 osc=2 rate="<<rate<<" block="<<block<<" p50="<<times[359]<<" p99="<<times[712]<<" max="<<times.back()<<" budget="<<deadline<<" misses="<<misses<<"/"<<times.size()<<"\n";
    }
    return failed?2:0;
}

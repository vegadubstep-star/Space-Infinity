#include "SettledRenderFrame.h"
#include <random>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <cstdlib>
#include <vector>
#include <array>
#include <algorithm>
#include <type_traits>
// Model the documented linear getNextValue contract. Native JUCE regression
// still required: this only tests the pure new latch and control derivation.
struct Smooth {
    float current=0,target=0,step=0;
    int remain=0;
    bool isSmoothing() const{return remain>0;}
    float getNextValue(){
        if(!isSmoothing())return target;
        if(--remain>0)current+=step;else current=target;
        return current;
    }
    void set(float t,int n){
        if(target==t)return;
        target=t;remain=n;
        if(n==0)current=t;else step=(target-current)/n;
    }
};
struct Global {
    // 43 independent smoothed controls, including 10 mixer/pan groups.
    std::array<Smooth,43> v{};
    bool settled()const{return std::all_of(v.begin(),v.end(),[](auto& x){return !x.isSmoothing();});}
    void read(infinity::RenderScalarFrame& f,bool upgraded,bool declick,const std::array<float,10>& gainTargets,const std::array<float,2>& scanTargets){
        int i=0;const auto get=[&]{return v[i++].getNextValue();};
        f.detune=get();f.melt=get();f.airCoefficient=get();f.airMix=get();f.pinkMix=get();f.inputDrive=get();
        for(size_t j=0;j<10;++j){const float x=get();f.live[j]=declick?x:gainTargets[j];}
        for(size_t j=0;j<2;++j){const float x=get();f.scanned[j]=declick&&v[i-1].isSmoothing()?x:scanTargets[j];}
        f.character=get();f.labLevel=get();f.signature=get();f.density=get();
        for(auto& x:f.detail)x=get();for(auto& x:f.pan)x=get();
        f.stereo=get();f.range=get();f.cutoff=get();f.resonance=get();
        f.fineSampleRatio=get();f.coreDrive=get();
        f.derive(upgraded);
    }
};
static bool eq(const infinity::RenderScalarFrame& a,const infinity::RenderScalarFrame& b){
    // No padding or unused bytes included.
#define F(x) if(std::memcmp(&a.x,&b.x,sizeof(a.x))!=0)return false
    F(detune);F(melt);F(airCoefficient);F(airMix);F(pinkMix);F(inputDrive);F(live);F(scanned);
    F(character);F(labLevel);F(signature);F(density);F(detail);F(pan);F(stereo);F(range);F(cutoff);F(resonance);F(coreDrive);F(fineSampleRatio);
    F(voltageBlend);F(wanderScale);F(thermalScale);F(voicePitchScale);F(filterSpreadScale);F(envSpreadScale);F(voiceLevelScale);F(pulseDriftScale);F(commonTiming);F(circuitDrive);F(warmthDrive);F(warmthBias);
#undef F
    return true;
}
static volatile float sink;
int main(){
    std::mt19937 g(1357);std::uniform_real_distribution<float> u(0.f,1.f);Global a{},b{};uint64_t frames=0,latched=0,reads=0;
    std::array<float,10> gainTargets{};std::array<float,2> scanTargets{};
    for(int block=0;block<12000;++block){
        bool upgraded=block%7!=0,declick=block%5!=0;
        if(block%4==0){
            const int index=g()%43;const float t=u(g);const int length=block%3==0?0:1+int(g()%512);
            a.v[index].set(t,length);b.v[index].set(t,length);
        }
        for(auto& x:gainTargets)x=u(g);for(auto& x:scanTargets)x=u(g);
        infinity::SettledBlockFrame<infinity::RenderScalarFrame> latch;
        const auto read=[&](auto& frame){b.read(frame,upgraded,declick,gainTargets,scanTargets);++reads;};
        latch.begin(b.settled(),read);
        for(int s=0;s<256+int(block%3)*128;++s){
            infinity::RenderScalarFrame old;a.read(old,upgraded,declick,gainTargets,scanTargets);
            const auto& now=latch.next(read);
            if(!eq(old,now)){std::fprintf(stderr,"frame mismatch %d %d\n",block,s);return 1;}
            ++frames;latched+=latch.settled();
        }
        for(size_t i=0;i<a.v.size();++i)if(std::memcmp(&a.v[i],&b.v[i],sizeof(Smooth))!=0){std::fprintf(stderr,"state mismatch\n");return 2;}
    }
    std::printf("exact %llu frames, %llu settled frames, %llu frame reads\n",(unsigned long long)frames,(unsigned long long)latched,(unsigned long long)reads);
    // Isolated frame prep diagnostic. Not a callback test.
    auto trial=[&](bool cached,int scenario){
        Global state{};float sum=0;std::array<float,10> gains{};std::array<float,2> scans{};
        const auto start=std::chrono::steady_clock::now();
        for(int block=0;block<4000;++block){
            const float target=float((block*117+21)%997)/997;
            // fixed values, moving one control, or many movers.
            if(scenario==0)for(size_t k=0;k<state.v.size();++k)state.v[k].set(target,0);
            if(scenario==1)state.v[block%state.v.size()].set(target,768);
            if(scenario==2)for(size_t k=0;k<state.v.size();++k)state.v[k].set(target,768);
            auto read=[&](auto& f){state.read(f,true,true,gains,scans);};
            infinity::SettledBlockFrame<infinity::RenderScalarFrame> frame;
            frame.begin(cached&&state.settled(),read);
            for(int s=0;s<256;++s){
                const auto& f=frame.next(read);
                // use across all groups so the optimizer cannot discard reads.
                sum+=f.detune+f.melt+f.airCoefficient+f.airMix+f.pinkMix+f.inputDrive+f.character+f.labLevel+f.signature+f.density+
                     f.stereo+f.range+f.cutoff+f.resonance+f.coreDrive+float(f.fineSampleRatio)+f.voltageBlend+f.wanderScale+f.thermalScale+f.voicePitchScale+
                     f.filterSpreadScale+f.envSpreadScale+f.voiceLevelScale+f.pulseDriftScale+f.commonTiming+f.circuitDrive+f.warmthDrive+f.warmthBias;
                for(auto x:f.live)sum+=x;for(auto x:f.scanned)sum+=x;for(auto x:f.detail)sum+=x;for(auto x:f.pan)sum+=x;
            }
        }
        sink=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    };
    for(int sc=0;sc<3;++sc){
        std::array<double,4>a{},b{};
        for(int i=0;i<4;++i)if(i%2==0){a[i]=trial(false,sc);b[i]=trial(true,sc);}else{b[i]=trial(true,sc);a[i]=trial(false,sc);}
        std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());const double x=(a[1]+a[2])*.5,y=(b[1]+b[2])*.5;
        std::printf("%d,%.3f,%.3f,%.3f\n",sc,x,y,100*(x-y)/x);
    }
}

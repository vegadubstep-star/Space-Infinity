#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/GinResidentCutoff0928.h"
#include <array>
#include <bit>
#include <cassert>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <random>
#include <vector>
using namespace infinity;
using namespace infinity::gin0928::control;
template<class T> bool eq(T a,T b){if constexpr(sizeof(T)==8)return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);else if constexpr(sizeof(T)==4)return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);else return a==b;}
void compare(const VoiceFilterCoefficients& a,const VoiceFilterCoefficients& b){
    assert(eq(a.previousFrequency,b.previousFrequency)&&eq(a.onePole,b.onePole)&&eq(a.previousRate,b.previousRate)&&eq(a.g,b.g)&&eq(a.acidG,b.acidG)&&a.previousMode==b.previousMode&&a.previousStereo==b.previousStereo&&a.previousContinuous==b.previousContinuous&&eq(a.anchorFrequency,b.anchorFrequency)&&eq(a.anchorG,b.anchorG)&&eq(a.anchorAcidG,b.anchorAcidG)&&eq(a.anchorOnePole,b.anchorOnePole)&&eq(a.anglePerHz,b.anglePerHz));
}
struct State {ExactExp2Cache ratio;VoiceFilterCoefficients coeff;float smooth=0;};
void original(Lane& l,const Config& c,ExactExp2Cache* shared){
    float t=l.sharedTarget?l.target:std::clamp(l.base*(shared?l.cache->getShared(l.octave,*shared):l.cache->get(l.octave)),20.f,float(c.sr*.4));
    if(*l.smooth<=0)*l.smooth=t;else *l.smooth+=c.smoothing*(t-*l.smooth);
    l.coeff->update(*l.smooth,c.sr,c.mode,true,true);
}
int main(){
    Counts exact{},approx{};uint64_t ages=0,compares=0;double maxFreqError=0,maxGError=0,maxPoleError=0,relative=0,norm=0;
    for(double sr:{176400.,192000.,384000.})
    for(int fmode=0;fmode<=4;++fmode)
    for(int fixture=0;fixture<5;++fixture)
    for(bool share:{false,true}){
        State states[4][8]{};ExactExp2Cache shared[4];Resident rr[2]{};
        for(int k=0;k<9000;++k){
            Config c{sr,fixture==3?1.f:.009f,(k/1500+fmode)%5,false};
            Lane lane[4][8]{};
            float bases[8],octaves[8],targets[8];unsigned sharedMask=0;
            for(int j=0;j<8;++j){
                int z=fixture==2?j/4:j;
                const float x=fixture==0?float(z*.09):fixture==3?float(std::sin(k*.003+z*.22)*8.4):float(std::sin(k*.00072+z*.22)*2.1);
                const float base=float(750+410*z+(fixture==4?std::sin(k*.004)*600:0));
                const bool st=fixture==4&&(k/300+j)%5==0;bases[j]=base;octaves[j]=x;targets[j]=float(1750+z*10);if(st)sharedMask|=1u<<j;
                for(int a=0;a<4;++a){
                    auto& s=states[a][j];
                    if(k%1703==0&&j==3)s=State{};
                    lane[a][j]={&s.ratio,&s.coeff,&s.smooth,base,x,float(1750+z*10),st};
                }
                if(k==0||(k%1703==0&&j==3)){rr[0].acquire(j,lane[1][j]);rr[1].acquire(j,lane[3][j]);}
                original(lane[0][j],c,share?&shared[0]:nullptr);
                Config b=c;b.bounded=true;scalar(lane[2][j],b,share?&shared[2]:nullptr);
            }
            rr[0].advance(bases,octaves,targets,sharedMask,c,share?&shared[1]:nullptr,&exact);c.bounded=true;rr[1].advance(bases,octaves,targets,sharedMask,c,share?&shared[3]:nullptr,&approx);
            for(int j=0;j<8;++j){
                rr[0].release(j,lane[1][j]);rr[1].release(j,lane[3][j]);
                const auto& a=states[0][j];const auto& b=states[1][j];const auto& d=states[2][j];const auto& e=states[3][j];
                assert(eq(a.smooth,b.smooth)&&eq(a.ratio.exponent,b.ratio.exponent)&&eq(a.ratio.ratio,b.ratio.ratio));
                assert(eq(d.smooth,e.smooth)&&eq(d.ratio.exponent,e.ratio.exponent)&&eq(d.ratio.ratio,e.ratio.ratio));
                compare(a.coeff,b.coeff);compare(d.coeff,e.coeff);
                maxFreqError=std::max(maxFreqError,std::abs(double(a.smooth)-e.smooth));
                maxGError=std::max(maxGError,std::abs(a.coeff.g-e.coeff.g));
                maxPoleError=std::max(maxPoleError,std::abs(double(a.coeff.onePole)-e.coeff.onePole));
                relative+=(a.coeff.g-e.coeff.g)*(a.coeff.g-e.coeff.g);norm+=a.coeff.g*a.coeff.g;
                ++ages;compares+=2;
            }
            if(share){assert(eq(shared[0].exponent,shared[1].exponent)&&eq(shared[0].ratio,shared[1].ratio));assert(eq(shared[2].exponent,shared[3].exponent)&&eq(shared[2].ratio,shared[3].ratio));}
        }
    }
    std::cout<<std::setprecision(12)<<"ages "<<ages<<" exact complete numerical state comparisons "<<compares<<" maxFcDiffHz "<<maxFreqError<<" maxGDiff "<<maxGError<<" maxPoleDiff "<<maxPoleError<<" gRelativeDb "<<10*std::log10(relative/norm)<<" anchors "<<exact.anchors<<" continuous "<<exact.continuous<<" held "<<exact.held<<" groups "<<exact.group<<" boundedExp "<<approx.approx<<"\n";
    // Timing at the actual stage boundary, alternating original scalar, exact
    // cohort and bounded cohort. Fixture input generation outside timed section.
    constexpr int N=120000;std::vector<std::array<float,8>> oct(N);
    for(int k=0;k<N;++k)for(int j=0;j<8;++j)oct[k][j]=float(std::sin(k*.00019+j*.22)*1.5);
    volatile double sink=0;
    for(int modeFilter:{0,4})for(int pass=0;pass<6;++pass){
        const int mode=pass<3?pass:5-pass;Config c{192000.,.01f,modeFilter,mode==2};State s[8];Lane lanes[8];Resident r;float bases[8],targets[8]{};
        for(int j=0;j<8;++j){bases[j]=float(1800+60*j);lanes[j]={&s[j].ratio,&s[j].coeff,&s[j].smooth,bases[j],0,0,false};r.acquire(j,lanes[j]);}
        auto start=std::chrono::steady_clock::now();
        for(int k=0;k<N;++k){
            if(mode==0){for(int j=0;j<8;++j)lanes[j].octave=oct[k][j];for(auto& lane:lanes)original(lane,c,nullptr);}
            else r.advance(bases,oct[k].data(),targets,0,c,nullptr);
        }
        auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(mode!=0)for(int j=0;j<8;++j)r.release(j,lanes[j]);sink=s[0].coeff.g+s[1].coeff.onePole;
        std::cout<<"bench "<<modeFilter<<" "<<mode<<" "<<ms<<" "<<sink<<"\n";
    }
}

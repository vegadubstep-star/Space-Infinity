#include "PhaseMajor25.h"
#include "VoiceState.h"
#include "PositivePair23.h"
#include "AdjacentTable16.h"
#include "PositiveSaw.h"
#include "OriginalPost23.h"
#include <cstring>
#include <random>
#include <cstdio>
#include <cmath>
#include <algorithm>
using namespace infinity;
using namespace infinity::tile23;
using Voice=InfinityHotVoice;
struct Pan {
    float position,leftGain,rightGain;
    void apply(float& mid,float& side)const noexcept{
        if(position==0)return;
        const float l=(mid+side)*leftGain,r=(mid-side)*rightGain;
        mid=(l+r)*.5f;side=(l-r)*.5f;
    }
};
struct Controls {std::array<OscPostControls,2> osc;std::array<Pan,2> pan;};
bool equal(float a,float b){return std::memcmp(&a,&b,sizeof a)==0;}
bool comparePost(const PreparedPositivePair& a,const PreparedPositivePair& b){
    return equal(a.post.raw,b.post.raw)&&equal(a.post.rawSide,b.post.rawSide)&&
        equal(a.post.bypass,b.post.bypass)&&equal(a.post.bypassSide,b.post.bypassSide);
}
bool compareState(const Voice& a,const Voice& b){
    return std::memcmp(a.phaseA.lanes.data(),b.phaseA.lanes.data(),128*sizeof(double))==0&&
        std::memcmp(a.phaseB.lanes.data(),b.phaseB.lanes.data(),128*sizeof(double))==0&&
        std::memcmp(&a.signature,&b.signature,sizeof(a.signature))==0&&
        std::memcmp(a.unisonFades.data(),b.unisonFades.data(),sizeof(a.unisonFades))==0;
}
void original(Voice& v,size_t osc,PreparedPositivePair& f,float before,float beforeSide,const Controls& c,const SignatureCoefficients& sig){
    auto& p=f.post;
    reference23::post(v,int(osc),p.raw,p.rawSide,p.bypass,p.bypassSide,before,beforeSide,p.voiceSignature,
        osc==0?p.voiceGain1:p.voiceGain2,f.width[osc],f.freq,c.osc,c.pan,sig);
}
void extracted(Voice& v,size_t osc,PreparedPositivePair& f,float before,float beforeSide,const Controls& c,const SignatureCoefficients& sig){
    auto& p=f.post;
    if(osc==0)finishA(v,p.raw,p.rawSide,p.bypass,p.bypassSide,before,beforeSide,p.voiceSignature,p.voiceGain1,f.width[0],
        f.freq,v.source==0,c.osc[0],c.pan[0],sig);
    else finishB(v,p.raw,p.rawSide,p.bypass,p.bypassSide,before,beforeSide,p.voiceSignature,p.voiceGain2,f.width[1],
        f.freq,c.osc[1],c.pan[1],sig);
}
int main(){
    std::mt19937 gen(220912);auto u=[&](){return std::generate_canonical<float,24>(gen);};auto bipolar=[&](){return 2*u()-1;};
    size_t postFrames=0,pairFrames=0,tileCount=0,partialCount=0,wrapCount=0,mixedMipCount=0;
    for(double sr:{176400.,192000.,384000.}){
        SignatureCoefficients sig;sig.prepare(sr);
        Voice a{},b{};
        for(int t=0;t<24000;++t){
            PreparedPositivePair x{},y{};x.freq=10.+20000*u();x.post.raw=bipolar();x.post.rawSide=bipolar();
            x.post.bypass=bipolar();x.post.bypassSide=bipolar();x.post.voiceSignature=t%11==0?0.f:u();
            x.post.voiceGain1=t%7==0?0.f:u();x.post.voiceGain2=t%13==0?0.f:u();x.width={t%19==0?0.f:u(),t%17==0?0.f:u()};
            a.source=b.source=t%3==0?3:0;y=x;Controls c{};
            for(int osc=0;osc<2;++osc){
                float pos=t%5==0?0.f:bipolar(),angle=(pos+1)*3.14159265358979323846f*.25f;
                c.osc[osc]={1+t%16,(t/113)%22,96,1.f/96,t%3==0?0.f:u(),u(),u(),.5+1.5*u()};
                c.pan[osc]={pos,std::cos(angle)*1.41421356237f,std::sin(angle)*1.41421356237f};
                const float pre=bipolar(),preSide=bipolar();
                original(a,osc,x,pre,preSide,c,sig);extracted(b,osc,y,pre,preSide,c,sig);
                if(!comparePost(x,y)||!compareState(a,b)){std::printf("post mismatch sr %.0f t %d osc %d\n",sr,t,osc);return 1;}
                ++postFrames;
            }
        }
        for(int mask=0;mask<4;++mask)for(float morph:{0.f,.003f,.37f,.999f}){
            std::array<std::array<double,16>,2> ratio{},logs{};
            std::array<std::array<float,16>,2> weights{},stereo{};
            std::array<std::array<float,2*9*512>,2> frames{};
            std::array<PositiveStackView,2> bank{};std::array<phase25::CompactPair,2> packed;uint64_t covered=0;
            for(int osc=0;osc<2;++osc){
                for(int k=0;k<16;++k){ratio[osc][k]=std::exp2((k-7.5)*3./1200);logs[osc][k]=std::log2(ratio[osc][k]);weights[osc][k]=.05f+u()*.08f;stereo[osc][k]=bipolar();}
                for(float& x:frames[osc])x=bipolar()*.4f;
                bank[osc]={ratio[osc].data(),logs[osc].data(),weights[osc].data(),stereo[osc].data(),
                    {frames[osc].data(),frames[osc].data()+9*512,morph},(mask&(1<<osc))==0};packed[osc].prepare(frames[osc].data(),frames[osc].data()+9*512);
            }
            Voice ref{},candidate{};for(int j=0;j<128;++j){
                ref.phaseA.lanes[j]=candidate.phaseA.lanes[j]=double(u());
                ref.phaseB.lanes[j]=candidate.phaseB.lanes[j]=double(u());
            }
            for(int tile=0;tile<1200;++tile){
                int count=tile%4==0?1+int(gen()%7):8;
                if(count==8)++tileCount;else ++partialCount;
                PreparedPositivePair x[8]{},y[8]{};Controls c[8]{};
                for(int t=0;t<count;++t){
                    auto& f=x[t];f.freq=20+10000*u();f.post.raw=bipolar();f.post.rawSide=bipolar();f.post.bypass=bipolar();f.post.bypassSide=bipolar();
                    f.post.voiceSignature=tile%13==0?0.f:u();f.post.voiceGain1=.01f+u();f.post.voiceGain2=.01f+u();
                    for(int osc=0;osc<2;++osc){
                        float pos=tile%7==0?0.f:bipolar(),angle=(pos+1)*3.14159265358979323846f*.25f;
                        c[t].osc[osc]={16,16+(tile/17)%3,96,1.f/96,u(),u(),u(),.5+1.5*u()};
                        c[t].pan[osc]={pos,std::cos(angle)*1.41421356237f,std::sin(angle)*1.41421356237f};
                        f.rate[osc]=(tile%4==0?1./1024.:tile%3==0?.001:.24)*(.93+.12*u());
                        f.top[osc]=f.rate[osc]<1./(1024*ratio[osc][15]);f.lod[osc]=f.top[osc]?-1024:std::log2(f.rate[osc]*1024);
                        if(!f.top[osc]&&f.rate[osc]<1./(1024*ratio[osc][0]))++mixedMipCount;
                        f.stackLevel[osc]=.01f+u();f.width[osc]=.01f+u();
                    }
                    y[t]=f;
                    for(size_t osc=0;osc<2;++osc){
                        const auto& k=bank[osc];auto* phases=osc?ref.phaseB.data():ref.phaseA.data();
                        const float pre=f.post.raw,preSide=f.post.rawSide;
                        if(phases[0]+f.rate[osc]*ratio[osc][0]>=1)++wrapCount;
                        if(k.saw)renderPositiveSaw16(phases,k.ratios,k.weights,k.stereo,f.rate[osc],1.f,f.stackLevel[osc],f.width[osc],f.post.raw,f.post.rawSide);
                        else renderAdjacentTable16(phases,k.ratios,k.logs,k.weights,k.stereo,f.rate[osc],f.lod[osc],f.top[osc],k.frame,f.stackLevel[osc],f.width[osc],f.post.raw,f.post.rawSide);
                        original(ref,osc,f,pre,preSide,c[t],sig);
                    }
                }
                for(int osc=0;osc<2;++osc){
                    bank[osc].compact=nullptr;bool mixed=false;
                    for(int t=0;t<count;++t)mixed=mixed||!y[t].top[osc];
                    if(count==8&&!bank[osc].saw&&morph!=0.f&&mixed){bank[osc].compact=&packed[osc];covered+=uint64_t(count);}
                }
                renderPreparedPair(candidate,count,bank,y,[&](size_t osc,int t,PreparedPositivePair& f,float pre,float preSide){
                    extracted(candidate,osc,f,pre,preSide,c[t],sig);});
                for(int t=0;t<count;++t)if(!comparePost(x[t],y[t])){
                    std::printf("audio mismatch sr %.0f mask %d morph %.3f tile %d frame %d length %d\n",sr,mask,morph,tile,t,count);return 2;}
                if(!compareState(ref,candidate)){std::printf("state mismatch sr %.0f mask %d tile %d\n",sr,mask,tile);return 3;}
                pairFrames+=count;
            }
            if(mask&&morph!=0.f){if(!covered)return 4;std::printf("covered %llu stack frames mask %d morph %.3f\n",(unsigned long long)covered,mask,morph);}
        }
    }
    std::printf("exact post stage calls=%zu; exact pair internal frames=%zu; full tiles=%zu; short tiles=%zu; first-tap wraps=%zu; mixed mip cases=%zu\n",
      postFrames,pairFrames,tileCount,partialCount,wrapCount,mixedMipCount);
}

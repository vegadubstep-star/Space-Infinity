#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/GinActualTailCohort0928.h"
#include "../Source/OscillatorMelt.h"
#include "../Source/StereoCircuitKernels.h"
#include <bit>
#include <cassert>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <random>
#include <vector>
using namespace infinity;
using namespace infinity::gin0928;
using namespace infinity::gin0928::tail;
using P=padframe0928::Packet;
struct Voice {
    uint64_t age=1;
    SignatureVoice signature;
    double dcInput[2]{},dcOutput[2]{};
    SecondaryFilter secondaryFilter;
    AnalogueColour colour,voltageColour;
};
static void same(float a,float b){assert(std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b));}
static void same(double a,double b){assert(std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b));}
static void same(const Voice& a,const Voice& b){
    for(int ch=0;ch<2;++ch){
        same(a.signature.filterBass[ch],b.signature.filterBass[ch]);same(a.dcInput[ch],b.dcInput[ch]);same(a.dcOutput[ch],b.dcOutput[ch]);
        same(a.colour.memory[ch],b.colour.memory[ch]);same(a.colour.input[ch],b.colour.input[ch]);same(a.colour.output[ch],b.colour.output[ch]);
        same(a.voltageColour.memory[ch],b.voltageColour.memory[ch]);same(a.voltageColour.input[ch],b.voltageColour.input[ch]);same(a.voltageColour.output[ch],b.voltageColour.output[ch]);
        same(a.secondaryFilter.channel[ch].ic1,b.secondaryFilter.channel[ch].ic1);same(a.secondaryFilter.channel[ch].ic2,b.secondaryFilter.channel[ch].ic2);
    }
    for(int j=0;j<4;++j)same(a.secondaryFilter.weights[j],b.secondaryFilter.weights[j]);
    same(a.secondaryFilter.g,b.secondaryFilter.g);same(a.secondaryFilter.k,b.secondaryFilter.k);
    assert(a.secondaryFilter.fresh==b.secondaryFilter.fresh&&a.secondaryFilter.active==b.secondaryFilter.active);
}
static void refMelt(P& p,float melt){
    if(melt>0&&p.voiceGain1>1.e-6f&&p.voiceGain2>1.e-6f){
        const auto a=studio::oscillatorMelt(p.raw,p.rawSide,melt),b=studio::oscillatorMelt(p.bypass,p.bypassSide,melt);
        p.raw=a[0];p.rawSide=a[1];p.bypass=b[0];p.bypassSide=b[1];
    }
}
static void refTail(Voice& v,const P& p,float level,const Controls& c,float& l,float& r,double& pi,double& po){
    float m=p.filtered,w=p.filteredSide;
    v.signature.resonanceBody(m,w,p.voiceSignature,c.filterMode,p.voiceRes,p.voiceFc,c.signature);
    v.secondaryFilter.process(m,w,c.secondary);
    if(c.character>0.f){
        float channels[]{m+w,m-w};
        for(int ch=0;ch<2;++ch){const float x=channels[ch];channels[ch]=x-v.dcInput[ch]+c.dcCoefficient*v.dcOutput[ch];v.dcInput[ch]=x;v.dcOutput[ch]=channels[ch];}
        m=.5f*(channels[0]+channels[1]);w=.5f*(channels[0]-channels[1]);
    }
    if(p.movingDrive!=0.f){
        const float ratio=(1.f+9.f*std::clamp(c.drive+.45f*p.movingDrive,0.f,1.f))/(1.f+9.f*c.drive);
        m=std::tanh(m*ratio);w=std::tanh(w*ratio);
    }
    float body=m+p.rawSub+p.bypass;if(p.foundation!=0)body+=p.foundation;
    const float vl=body+w+p.bypassSide,vr=body-w-p.bypassSide;
    if(c.filterMatch){float inputMid=p.raw+p.rawSub+p.bypass;if(p.foundation!=0)inputMid+=p.foundation;
        const double powerWeight=double(level)*level;pi=powerWeight*(inputMid*inputMid+(p.rawSide+p.bypassSide)*(p.rawSide+p.bypassSide));po=powerWeight*(double(vl)*vl+double(vr)*vr)*.5;}
    l=vl*level;r=vr*level;
    if(c.voltageBlend<.999999f){const auto q=colourPair(v.colour,c.colour,l,r);l=q[0];r=q[1];}
    if(c.voltageBlend>.000001f){const auto q=colourPair(v.voltageColour,c.voltage,vl,vr);const float cl=q[0]*level,cr=q[1]*level;l+=c.voltageBlend*(cl-l);r+=c.voltageBlend*(cr-r);}
}
static void seed(Voice& v,int j,int gen){
    v={};v.age=uint64_t(gen);
    // Deliberate nonzero initial histories to catch owner/state mistakes.
    for(int ch=0;ch<2;++ch){
        const float k=float(1+j+ch)*.001f;
        v.signature.filterBass[ch]=k;v.dcInput[ch]=-double(k)*1.00000000001;v.dcOutput[ch]=double(k)*1.00000000001;
        v.colour.memory[ch]=k;v.colour.input[ch]=-k;v.colour.output[ch]=k*2;
        v.voltageColour.memory[ch]=-k;v.voltageColour.input[ch]=k;v.voltageColour.output[ch]=-k;
        v.secondaryFilter.channel[ch].ic1=k;v.secondaryFilter.channel[ch].ic2=-k;
    }
}
// Stage-only benchmark, with precomputed input/control frames. Includes
// packet copying, owner acquire/release, melt, actual secondary filtering,
// DC, moving drive, both colour histories and filter-match powers. Excludes
// source, primary filter, host/FX and control/packet preparation.
static void benchmark(const math::TanhTable& table) {
    constexpr int frames=8192;
    struct Frame {
        std::array<P,24> p{};
        std::array<float,24> level{};
    };
    std::vector<Frame> input(frames);
    for(int n=0;n<frames;++n)for(int j=0;j<24;++j){
        const float t=float(n*.017+j*.23);
        auto& x=input[n].p[j];x.slot=j;
        x.raw=.6f*std::sin(t);x.rawSide=.25f*std::cos(t*1.3f);
        x.filtered=.7f*std::sin(t*.7f);x.filteredSide=.2f*std::cos(t*.8f);
        x.rawSub=.08f*std::sin(t*.2f);x.bypass=.09f*std::cos(t*.9f);
        x.bypassSide=.03f*std::sin(t*.3f);x.foundation=.02f*std::sin(t*.1f);
        x.voiceSignature=.6f;x.voiceRes=.2f+.5f*std::abs(std::sin(t*.014f));
        x.voiceFc=60+10000*std::abs(std::cos(t*.009f));
        x.movingDrive=j%3==0?0.f:.4f*std::sin(t*.3f);
        x.voiceGain1=.55f;x.voiceGain2=.63f;input[n].level[j]=.14f*(.5f+.3f*std::sin(t*.001f));
    }
    for(int scenario=0;scenario<4;++scenario){
        SignatureCoefficients sig;sig.prepare(192000);
        const auto sec=SecondaryFilterSettings::prepare(scenario&1?2:0,192000,2345,.4f);
        const auto col=AnalogueColourSettings::make(scenario&2?.2f:0.f,.3f,.2f,.1f,192000);
        const auto volt=AnalogueColourSettings::voltage(.35f,.2f,.2f,.1f,192000,1.5f);
        const Controls c{0,.65f,std::exp(-6.283185307179586*3.0/192000),.36f,.55f,true,sig,sec,col,volt};
        const float melt=scenario&2?.35f:0.f;
        double reference=0;
        for(int rep=0;rep<8;++rep){
            constexpr int order[]{0,1,2,1,0,2,2,0};const int mode=order[rep];
            std::array<Voice,24> v;Bank b;
            for(int j=0;j<24;++j)seed(v[j],j,1);
            double checksum=0;
            const auto t0=std::chrono::steady_clock::now();
            for(int n=0;n<frames;++n){
                auto q=input[n].p;
                if(mode==0){
                    for(int j=0;j<24;++j){
                        float l,r;double pi,po;refMelt(q[j],melt);
                        refTail(v[j],q[j],input[n].level[j],c,l,r,pi,po);
                        checksum+=double(l)+double(r)+pi+po;
                    }
                }else{
                    for(size_t base=0;base<24;base+=8){
                        SecondaryFilter* secStates[8];
                        for(int j=0;j<8;++j){b.acquire(base+j,v[base+j]);secStates[j]=&v[base+j].secondaryFilter;}
                        const auto* lut=mode==2?&table:nullptr;
                        meltEight(q.data(),base,melt,lut);
                        Result r;runEight(b,q.data(),base,input[n].level.data()+base,secStates,c,lut,r);
                        for(int j=0;j<8;++j)checksum+=double(r.left[j])+double(r.right[j])+r.inputPower[j]+r.outputPower[j];
                    }
                }
                if(n%256==255&&mode)for(int j=0;j<24;++j)b.release(j,v[j]);
            }
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
            if(rep==0)reference=checksum;
            if(mode!=2)same(checksum,reference);
            else assert(std::abs(checksum-reference)<std::max(1.e-5,std::abs(reference)*1.e-5));
            std::cout<<"bench "<<scenario<<" "<<rep<<" "<<mode<<" "<<ms<<" "<<checksum<<"\n";
        }
    }
}
int main(){
    math::TanhTable table;
    uint64_t ages=0,checks=0,groups=0;double err=0,ref=0,peak=0,meltErr=0,meltRef=0,meltPeak=0;
    for(int sr:{176400,192000,384000})for(int filterMode=0;filterMode<=4;++filterMode)for(int scenario=0;scenario<12;++scenario){
        std::array<Voice,24> a,b,d;
        Bank bbank,dbank;
        for(int j=0;j<24;++j){seed(a[j],j,1);b[j]=d[j]=a[j];}
        SignatureCoefficients sig;sig.prepare(sr);
        for(int n=0;n<2048;++n){
            // Block-local or discontinuous control updates; original note filter
            // settings, state and topology remain independent.
            const float scene=float(scenario)/11.f,motion=float(.5+.5*std::sin(n*.013+scenario*.3));
            const bool animate=(scenario&1)!=0;
            const float k=animate?motion:scene;
            const auto secondary=SecondaryFilterSettings::prepare((scenario+n/257)%4,sr,800+4000*k,.7f*k);
            const auto colour=AnalogueColourSettings::make(scene*k,.3f*k,.2f*k,.1f*k,sr);
            const auto voltage=AnalogueColourSettings::voltage(.7f*scene*k,.2f*k,.2f*k,.1f*k,sr,1+k);
            const auto c=Controls{filterMode,(scenario+n/127)%3?scene:0.f,std::exp(-6.283185307179586*3.0/sr),.1f+.8f*k,(scenario+n/337)%3==0?0.f:(scenario+n/337)%3==1?1.f:k,true,sig,secondary,colour,voltage};
            float melt=(scenario%3)?k:0.f;
            std::array<P,24> p{},q{},r{};float levels[24],rl[24],rr[24];double pi[24],po[24];
            for(int j=0;j<24;++j){
                if(n&&n%257==0){bbank.release(j,b[j]);dbank.release(j,d[j]);same(a[j],b[j]);++checks;}
                // New owner with old bank data still resident: never restore
                // stale generation state into the new voice.
                if(n&&n%503==0&&j%3==0){seed(a[j],j,int(n)+1);b[j]=d[j]=a[j];}
                auto& x=p[j];x.slot=j;const float t=float(n*.021+j*.33+scene);
                x.filtered=2.f*std::sin(t);x.filteredSide=.8f*std::cos(t*1.33f);
                x.raw=.6f*std::sin(t*1.17f);x.rawSide=.4f*std::cos(t*.83f);
                x.rawSub=.17f*std::sin(t*.31f);x.bypass=j%3==0?0.f:.24f*std::cos(t*.23f);
                x.bypassSide=j%3==0?0.f:.11f*std::sin(t*.41f);x.foundation=j%4==0?0.f:.02f*std::sin(t);
                x.voiceSignature=.15f+.7f*k;x.voiceRes=.1f+.84f*motion;
                x.voiceFc=20+14000*motion; x.movingDrive=j%3==0?0.f:float(.5*std::sin(t*.26));
                x.voiceGain1=j%8==0?0.f:.6f;x.voiceGain2=j%9==0?0.f:.7f;levels[j]=.14f*(.1f+.9f*motion);
                q[j]=r[j]=x;
                refMelt(p[j],melt);
                refTail(a[j],p[j],levels[j],c,rl[j],rr[j],pi[j],po[j]);
            }
            for(size_t base=0;base<24;base+=8){
                meltEight(q.data(),base,melt,nullptr);meltEight(r.data(),base,melt,&table);
                SecondaryFilter* bs[8];SecondaryFilter* ds[8];
                for(int j=0;j<8;++j){
                    size_t i=base+j;bbank.acquire(i,b[i]);dbank.acquire(i,d[i]);
                    bs[j]=&b[i].secondaryFilter;ds[j]=&d[i].secondaryFilter;
                    same(p[i].raw,q[i].raw);same(p[i].rawSide,q[i].rawSide);same(p[i].bypass,q[i].bypass);same(p[i].bypassSide,q[i].bypassSide);
                    for(auto v: {std::pair{p[i].raw,r[i].raw},std::pair{p[i].rawSide,r[i].rawSide},std::pair{p[i].bypass,r[i].bypass},std::pair{p[i].bypassSide,r[i].bypassSide}}){
                        const double delta=double(v.first)-v.second;meltPeak=std::max(meltPeak,std::abs(delta));meltErr+=delta*delta;meltRef+=double(v.first)*v.first;}
                }
                Result x,y;runEight(bbank,q.data(),base,levels+base,bs,c,nullptr,x);runEight(dbank,r.data(),base,levels+base,ds,c,&table,y);
                for(int j=0;j<8;++j){
                    const size_t i=base+j; same(x.left[j],rl[i]);same(x.right[j],rr[i]);same(x.inputPower[j],pi[i]);same(x.outputPower[j],po[i]);
                    for(auto v:{std::pair{rl[i],y.left[j]},std::pair{rr[i],y.right[j]}}){
                        const double delta=double(v.first)-v.second;peak=std::max(peak,std::abs(delta));err+=delta*delta;ref+=double(v.first)*v.first;}
                    ++ages;
                }
                ++groups;
            }
        }
        for(int j=0;j<24;++j){bbank.release(j,b[j]);dbank.release(j,d[j]);same(a[j],b[j]);++checks;}
    }
    const auto db=[](double a,double b){return 10*std::log10(a/b);};
    assert(peak<1e-4&&db(err,ref)<-90&&meltPeak<1e-5&&db(meltErr,meltRef)<-100);
    std::cout<<std::setprecision(12)<<"exact actual melt/post ages "<<ages<<" cohorts "<<groups<<" exact complete state checks "<<checks
             <<" bounded post peak "<<peak<<" relative dB "<<db(err,ref)<<" melt peak "<<meltPeak<<" relative dB "<<db(meltErr,meltRef)<<"\n";
    benchmark(table);
}

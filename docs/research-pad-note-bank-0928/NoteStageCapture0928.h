#pragma once
// Research-only, injected during an explicitly selected count build.
#include "AnalogueCircuit.h"
#include "SignatureVoicing.h"
#include "VoiceExtensions.h"
#include "StereoCircuitKernels.h"
#if defined(__x86_64__) || defined(_M_X64)
#include "PostVoiceSoA.h"
#endif
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <cstring>
namespace notestudy {
using State=std::array<double,50>;
using Colour=std::array<double,11>;
using Values=std::array<double,29>;
using Output=std::array<double,12>;
using Post=std::array<double,12>;
struct Record {
    uint64_t frame,age;
    uint32_t slot,window,mode,flags;
    Values input;
    Colour colour,voltageColour;
    State before,after;
    Output output;
    Post postBefore,postAfter;
    std::array<double,12> lifecycleBefore,lifecycleAfter;
};
static_assert(sizeof(Record)==1720);
enum Field { raw,side,g,fc,onePole,res,signature,character,dcCoefficient,secMode,secG,secK,secSlew,secA,bass,sub,bypass,bypassSide,foundation,drive,blend,level,processedDrive,onset,currentLevel,centreWeight,density,voiceStereo,calibrationTuneA };
enum Flags : uint32_t { Stereo=1, Draining=2, Released=4, Batch=8, Match=16, Circuit=32, Finished=64, PostSeen=128, Pressure=256 };
template<class V> State snapshot(const V& v) noexcept {
    State x{};
    size_t i=0;
    const auto push=[&](auto q){x[i++]=double(q);};
    for(const auto* q:{&v.svf,&v.svfCascade}){push(q->g);push(q->damping);push(q->reciprocal);push(q->previousG);push(q->previousDamping);}
    for(const auto* q:{v.filterState,v.filterSideState,v.filterCascade,v.filterSideCascade})for(int k=0;k<2;++k)push(q[k]);
    push(v.cutoff);push(v.stereoSide);
    for(auto q:v.signature.filterBass)push(q);
    for(auto q:v.secondaryFilter.channel){push(q.ic1);push(q.ic2);}
    for(auto q:v.secondaryFilter.weights)push(q);
    push(v.secondaryFilter.g);push(v.secondaryFilter.k);push(v.secondaryFilter.active);push(v.secondaryFilter.fresh);
    for(auto q:v.dcInput)push(q);for(auto q:v.dcOutput)push(q);
    for(const auto* c:{&v.colour,&v.voltageColour}){
        for(auto q:c->memory)push(q);for(auto q:c->input)push(q);for(auto q:c->output)push(q);
    }
    if(i!=x.size())std::abort();
    return x;
}
inline Colour settings(const AnalogueColourSettings& c) noexcept {
    return {c.gain,c.bias,c.centre,c.normalisation,c.memory,c.memorySlew,c.dcCoefficient,c.wet,c.shapeWet,double(c.active),double(c.distort)};
}
inline AnalogueColourSettings restoreColour(const Colour& x) noexcept {
    AnalogueColourSettings c;
    c.gain=float(x[0]);c.bias=float(x[1]);c.centre=float(x[2]);c.normalisation=float(x[3]);c.memory=float(x[4]);
    c.memorySlew=float(x[5]);c.dcCoefficient=float(x[6]);c.wet=float(x[7]);c.shapeWet=float(x[8]);c.active=x[9]!=0;c.distort=x[10]!=0;
    return c;
}
struct Stage {
    PreparedAnalogueSvf svf,svfCascade;
    double filterState[2]{},filterSideState[2]{},filterCascade[2]{},filterSideCascade[2]{};
    float cutoff=0,stereoSide=0;
    infinity::SignatureVoice signature;
    infinity::SecondaryFilter secondaryFilter;
    double dcInput[2]{},dcOutput[2]{};
    AnalogueColour colour,voltageColour;
    explicit Stage(const State& x) noexcept {
        size_t i=0;
        const auto pop=[&](){return x[i++];};
        for(auto* q:{&svf,&svfCascade}){q->g=pop();q->damping=pop();q->reciprocal=pop();q->previousG=pop();q->previousDamping=pop();}
        for(auto* q:{filterState,filterSideState,filterCascade,filterSideCascade})for(int k=0;k<2;++k)q[k]=pop();
        cutoff=float(pop());stereoSide=float(pop());
        for(auto& q:signature.filterBass)q=float(pop());
        for(auto& q:secondaryFilter.channel){q.ic1=pop();q.ic2=pop();}
        for(auto& q:secondaryFilter.weights)q=float(pop());
        secondaryFilter.g=float(pop());secondaryFilter.k=float(pop());secondaryFilter.active=pop()!=0;secondaryFilter.fresh=pop()!=0;
        for(auto& q:dcInput)q=pop();for(auto& q:dcOutput)q=pop();
        for(auto* c:{&colour,&voltageColour}){
            for(auto& q:c->memory)q=float(pop());for(auto& q:c->input)q=float(pop());for(auto& q:c->output)q=float(pop());
        }
        if(i!=x.size())std::abort();
    }
};
// Reference replay starts from captured real state, never mutates processor
// state. Keep exact expressions (including float rounding) for the scoped
// stereo/mono modes 0..4. The bank is an independent offline proof.
inline bool replay(const Record& r) noexcept {
    Stage v(r.before);
    const auto f=[&](Field i){return float(r.input[size_t(i)]);};
    const bool stereo=(r.flags&Stereo)!=0;
    const int mode=int(r.mode);
    if(mode<0||mode>4)return false;
    float filtered,filteredSide=0;
    const float m=f(raw),s=f(side),a=f(onePole),rr=f(res);
    const double gg=r.input[g];
    if(mode==0){
        v.cutoff+=a*(m*(1+rr*0.7f)-v.cutoff);
        filtered=v.cutoff;
    }else{
        v.svf.prepare(gg,1.4142f-rr*1.34f);
        if(mode==4)v.svfCascade.prepare(gg,1.4142f);
        if(stereo){
            auto response=infinity::svfStereoPair(v.svf,m,s,v.filterState,v.filterSideState,mode==4?0:mode-1);
            if(mode==4)response=infinity::svfStereoPair(v.svfCascade,response[0],response[1],v.filterCascade,v.filterSideCascade,0);
            filtered=response[0];filteredSide=response[1];
        }else{
            const auto response=v.svf.process(m,v.filterState);
            filtered=mode==4?v.svfCascade.process(response[0],v.filterCascade)[0]:response[size_t(mode-1)];
        }
    }
    if(!stereo||mode==0){v.stereoSide+=a*(s*(stereo?1+rr*.7f:1)-v.stereoSide);filteredSide=v.stereoSide;}
    infinity::SignatureCoefficients coeff{};coeff.bass=f(bass);
    if(f(signature)>0)v.signature.resonanceBody(filtered,filteredSide,f(signature),mode,rr,f(fc),coeff);
    const infinity::SecondaryFilterSettings secondary{int(r.input[secMode]),f(secG),f(secK),f(secSlew),r.input[secA]};
    v.secondaryFilter.process(filtered,filteredSide,secondary);
    if(f(character)>0.0f){
        float ch[]{filtered+filteredSide,filtered-filteredSide};
        for(size_t j=0;j<2;++j){const float input=ch[j];ch[j]=float(input-v.dcInput[j]+r.input[dcCoefficient]*v.dcOutput[j]);v.dcInput[j]=input;v.dcOutput[j]=ch[j];}
        filtered=.5f*(ch[0]+ch[1]);filteredSide=.5f*(ch[0]-ch[1]);
    }
    if(filtered!=r.output[0]||filteredSide!=r.output[1])return false;
    if(f(processedDrive)!=0.f){
        const float ratio=(1.0f+9.0f*std::clamp(f(drive)+.45f*f(processedDrive),0.f,1.f))/(1.0f+9.0f*f(drive));
        filtered=std::tanh(filtered*ratio);filteredSide=std::tanh(filteredSide*ratio);
    }
    if(filtered!=r.output[2]||filteredSide!=r.output[3])return false;
    float body=filtered+f(sub)+f(bypass);
    if(f(foundation)!=0)body+=f(foundation);
    const float l=body+filteredSide+f(bypassSide),right=body-filteredSide-f(bypassSide);
    if(l!=r.output[4]||right!=r.output[5])return false;
    float vl=l*f(level),vr=right*f(level);
    if(f(blend)<.999999f){const auto result=infinity::colourPair(v.colour,restoreColour(r.colour),vl,vr);vl=result[0];vr=result[1];}
    if(f(blend)>.000001f){const auto result=infinity::colourPair(v.voltageColour,restoreColour(r.voltageColour),l,right);
        const float cl=result[0]*f(level),cr=result[1]*f(level);vl+=f(blend)*(cl-vl);vr+=f(blend)*(cr-vr);}
    vl*=f(onset);vr*=f(onset);
    return vl==r.output[6]&&vr==r.output[7]&&snapshot(v)==r.after;
}
struct Capture {
    static constexpr uint32_t windows[]{0,200,230,700,1000,1125,1384,1386,1452,1453,1600};
    static constexpr size_t cap=(8*64+3*256)*24;
    struct Early {uint64_t frame,age;uint32_t slot,window;std::array<double,6> fields;};
    static_assert(sizeof(Early)==72);
    std::unique_ptr<Early[]> early;
    size_t earlyN=0;
    uint32_t block=0,window=0;
    size_t n=0;
    std::unique_ptr<Record[]> data;
    const char* folder=nullptr;
    uint64_t frame=0;
    bool on=false;
    std::array<Record*,24> current{};
    void prepare(bool permitted,int size) {
        folder=std::getenv("INFINITY_QA_NOTE_CAPTURE");n=earlyN=0;on=false;current.fill(nullptr);data.reset();early.reset();
        if(folder){if(!permitted||(size!=128&&size!=256))std::abort();block=uint32_t(size);data=std::make_unique<Record[]>(cap);early=std::make_unique<Early[]>(cap);}
    }
    void beginFrame(uint64_t f) noexcept {
        if(!data)return;
        if(on)for(auto* q:current)if(q&&!(q->flags&Finished))std::abort();
        on=false;frame=f;const auto cb=(f-1)/block;
        for(uint32_t w=0;w<11;++w)if(cb==windows[w]&&(w==2||w==6||w==7||(f-1)%block<64)){on=true;window=w;current.fill(nullptr);break;}
    }
    Record* begin(unsigned slot,uint64_t age,int mode,uint32_t flags,const Values& input,const Colour& c,const Colour& vc,const State& before) noexcept {
        if(!on)return nullptr;
        if(slot>=24||current[slot]||n>=cap||mode<0||mode>4)std::abort();
        auto& q=data[n++];q={};q.frame=frame;q.age=age;q.slot=slot;q.window=window;q.mode=uint32_t(mode);q.flags=flags;q.input=input;q.colour=c;q.voltageColour=vc;q.before=before;
        return current[slot]=&q;
    }
    template<class V> void earlySum(size_t slot,const V& v,float l,float r) noexcept {
        if(!on||current[slot])return;
        if(earlyN>=cap)std::abort();
        early[earlyN++]={frame,v.age,uint32_t(slot),window,{l,r,double(v.retireRemaining),double(v.retireLength),double(v.active),double(v.released)}};
    }
    template<class Bank> static Post postState(const Bank& v,size_t slot) noexcept {
        const size_t k=slot*2;Post p{};
        for(size_t j=0;j<2;++j){p[j]=v.bass[k+j];p[2+j]=v.mud[k+j];p[4+j]=v.air[k+j];p[6+j]=v.dcIn[k+j];p[8+j]=v.dcOut[k+j];p[10+j]=v.postDc[k+j];}
        return p;
    }
    bool replayPost(const Record& r) const noexcept {
#if defined(__x86_64__) || defined(_M_X64)
        infinity::postsoa::Bank bank;bank.prepare(double(block)*375);
        infinity::SignatureCoefficients coeff;coeff.prepare(double(block)*375);
        const infinity::postsoa::Controls controls(float(r.input[signature]),float(r.input[density]));
        for(int j=0;j<2;++j){bank.bass[j]=r.postBefore[j];bank.mud[j]=r.postBefore[2+j];bank.air[j]=r.postBefore[4+j];
            bank.dcIn[j]=r.postBefore[6+j];bank.dcOut[j]=r.postBefore[8+j];bank.postDc[j]=float(r.postBefore[10+j]);}
        float l=float(r.output[6]),right=float(r.output[7]);
        infinity::postsoa::scalarOne(bank,0,l,right,float(r.input[centreWeight]),(r.flags&Circuit)!=0,controls,coeff);
        return l==r.output[8]&&right==r.output[9]&&postState(bank,0)==r.postAfter;
#else
        (void)r;return false;
#endif
    }
    void finish(size_t slot,float l,float r) noexcept {
        if(on&&current[slot]){auto& q=*current[slot];if(q.flags&Finished)std::abort();q.output[10]=l;q.output[11]=r;q.flags|=Finished;}
    }
    void report(int sc) const noexcept {
        if(!data)return;
        uint64_t exact=0,post=0,drain=0,postExact=0;
        for(size_t i=0;i<n;++i){const auto& q=data[i];if(!(q.flags&Finished)||!(q.flags&PostSeen))std::abort();++post;if(q.flags&Draining)++drain;if(replay(q))++exact;if(replayPost(q))++postExact;}
        char path[2048];const int len=std::snprintf(path,sizeof(path),"%s/note-packets-%d.bin",folder,sc);
        if(len<0||size_t(len)>=sizeof(path))std::abort();
        auto* file=std::fopen(path,"wb");if(!file)std::abort();
        const char magic[8]={'S','I','N','P','0','0','0','1'};
        const uint64_t count64=n;const uint32_t bytes=sizeof(Record);
        if(std::fwrite(magic,1,8,file)!=8||std::fwrite(&count64,8,1,file)!=1||
           std::fwrite(&block,4,1,file)!=1||std::fwrite(&bytes,4,1,file)!=1||
           std::fwrite(data.get(),sizeof(Record),n,file)!=n)std::abort();
        const uint64_t earlyCount=earlyN;
        if(std::fwrite(&earlyCount,8,1,file)!=1||std::fwrite(early.get(),sizeof(Early),earlyN,file)!=earlyN||std::fclose(file)!=0)std::abort();
        std::printf("QA_NOTE_PACKET_CAPTURE,%d,%u,%llu,%u,%llu,%llu,%llu,%llu,%llu\n",sc,block,
            static_cast<unsigned long long>(n),bytes,static_cast<unsigned long long>(exact),static_cast<unsigned long long>(post),static_cast<unsigned long long>(drain),static_cast<unsigned long long>(postExact),static_cast<unsigned long long>(earlyN));
        // Preserve captured evidence if compiler FP expressions differ.
        // The Python gate rejects any nonexact replay; no result assumed.
    }
};
}


// Independent actual captured-frame downstream bank.
// No source, control or lifecycle capture is repeated. Vector groups handle
// actual per-note G, resonance, gain and independent states with no averaging.
#include "NoteStageCapture0928.h"
#include <immintrin.h>
#include <iostream>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <vector>
#include <cstring>
using namespace notestudy;
struct FilterResult{float mid=0,side=0;};
FilterResult scalarFilter(const Record& r,Stage& v) noexcept {
    const auto f=[&](Field i){return float(r.input[size_t(i)]);};
    const bool stereo=(r.flags&Stereo)!=0;
    const int mode=int(r.mode);
    float filtered=0,filteredSide=0;
    const float m=f(raw),s=f(side),a=f(onePole),rr=f(res);
    const double gg=r.input[g];
    if(mode==0){
        v.cutoff+=a*(m*(1+rr*.7f)-v.cutoff);filtered=v.cutoff;
    }else{
        v.svf.prepare(gg,1.4142f-rr*1.34f);
        if(mode==4)v.svfCascade.prepare(gg,1.4142f);
        if(stereo){
            auto y=infinity::svfStereoPair(v.svf,m,s,v.filterState,v.filterSideState,mode==4?0:mode-1);
            if(mode==4)y=infinity::svfStereoPair(v.svfCascade,y[0],y[1],v.filterCascade,v.filterSideCascade,0);
            filtered=y[0];filteredSide=y[1];
        }else{
            const auto y=v.svf.process(m,v.filterState);
            filtered=mode==4?v.svfCascade.process(y[0],v.filterCascade)[0]:y[size_t(mode-1)];
        }
    }
    if(!stereo||mode==0){v.stereoSide+=a*(s*(stereo?1+rr*.7f:1)-v.stereoSide);filteredSide=v.stereoSide;}
    return {filtered,filteredSide};
}
// Exact actual replay from the original captured reference beginning after
// the main filter. All nonlinear and colour operations are unchanged.
std::array<float,8> finish(const Record& r,Stage& v,FilterResult result) noexcept {
    std::array<float,8> o{};
    const auto f=[&](Field i){return float(r.input[size_t(i)]);};
    float filtered=result.mid,filteredSide=result.side;
    const float rr=f(res);
    int mode=int(r.mode);
    infinity::SignatureCoefficients coeff{};coeff.bass=f(bass);
    if(f(signature)>0)v.signature.resonanceBody(filtered,filteredSide,f(signature),mode,rr,f(fc),coeff);
    const infinity::SecondaryFilterSettings secondary{int(r.input[secMode]),f(secG),f(secK),f(secSlew),r.input[secA]};
    v.secondaryFilter.process(filtered,filteredSide,secondary);
    if(f(character)>0.0f){
        float ch[]{filtered+filteredSide,filtered-filteredSide};
        for(size_t j=0;j<2;++j){const float input=ch[j];ch[j]=float(input-v.dcInput[j]+r.input[dcCoefficient]*v.dcOutput[j]);v.dcInput[j]=input;v.dcOutput[j]=ch[j];}
        filtered=.5f*(ch[0]+ch[1]);filteredSide=.5f*(ch[0]-ch[1]);
    }
    o[0]=filtered;o[1]=filteredSide;
    if(f(processedDrive)!=0.f){
        const float ratio=(1.0f+9.0f*std::clamp(f(drive)+.45f*f(processedDrive),0.f,1.f))/(1.0f+9.0f*f(drive));
        filtered=std::tanh(filtered*ratio);filteredSide=std::tanh(filteredSide*ratio);
    }
    o[2]=filtered;o[3]=filteredSide;
    float body=filtered+f(sub)+f(bypass);
    if(f(foundation)!=0)body+=f(foundation);
    const float l=body+filteredSide+f(bypassSide),right=body-filteredSide-f(bypassSide);
    o[4]=l;o[5]=right;
    float vl=l*f(level),vr=right*f(level);
    if(f(blend)<.999999f){const auto result=infinity::colourPair(v.colour,restoreColour(r.colour),vl,vr);vl=result[0];vr=result[1];}
    if(f(blend)>.000001f){const auto result=infinity::colourPair(v.voltageColour,restoreColour(r.voltageColour),l,right);
        const float cl=result[0]*f(level),cr=result[1]*f(level);vl+=f(blend)*(cl-vl);vr+=f(blend)*(cr-vr);}
    vl*=f(onset);vr*=f(onset);
    o[6]=vl;o[7]=vr;return o;
}
void onepole8(const Record* const* r,Stage* const* v,FilterResult* out){
    // Mid/side in different SIMD banks; actual per-note coefficients.
    alignas(32) float m[8],s[8],a[8],rr[8],z[8],w[8],sideR[8];
    for(int j=0;j<8;++j){m[j]=float(r[j]->input[raw]);s[j]=float(r[j]->input[side]);a[j]=float(r[j]->input[onePole]);rr[j]=1+float(r[j]->input[res])*.7f;sideR[j]=(r[j]->flags&Stereo)?rr[j]:1.f;z[j]=v[j]->cutoff;w[j]=v[j]->stereoSide;}
    auto k=_mm256_load_ps(a),mz=_mm256_load_ps(z),sz=_mm256_load_ps(w);
    mz=_mm256_add_ps(mz,_mm256_mul_ps(k,_mm256_sub_ps(_mm256_mul_ps(_mm256_load_ps(m),_mm256_load_ps(rr)),mz)));
    sz=_mm256_add_ps(sz,_mm256_mul_ps(k,_mm256_sub_ps(_mm256_mul_ps(_mm256_load_ps(s),_mm256_load_ps(sideR)),sz)));
    _mm256_store_ps(z,mz);_mm256_store_ps(w,sz);
    for(int j=0;j<8;++j){v[j]->cutoff=z[j];v[j]->stereoSide=w[j];out[j]={z[j],w[j]};}
}
void svf4(const Record* const* r, Stage* const* v,FilterResult* out){
    // Arbitrary per-lane G, damping and reciprocal; all four notes keep
    // continuous independent mid and side and cascade state.
    const int mode=r[0]->mode;
    alignas(32) double g[4],inv[4],damping[4],g2[4],inv2[4],a[4],b[4];
    alignas(16) float x[4],y[2][4];
    for(int j=0;j<4;++j){
        v[j]->svf.prepare(r[j]->input[notestudy::g],1.4142f-float(r[j]->input[res])*1.34f);
        g[j]=v[j]->svf.g;inv[j]=v[j]->svf.reciprocal;damping[j]=v[j]->svf.damping;
        if(mode==4){v[j]->svfCascade.prepare(g[j],1.4142f);g2[j]=v[j]->svfCascade.g;inv2[j]=v[j]->svfCascade.reciprocal;}
    }
    for(int c=0;c<2;++c){
        for(int j=0;j<4;++j){x[j]=float(r[j]->input[c?side:raw]);auto* state=c?v[j]->filterSideState:v[j]->filterState;a[j]=state[0];b[j]=state[1];}
        auto xa=_mm256_cvtps_pd(_mm_load_ps(x)),aa=_mm256_load_pd(a),bb=_mm256_load_pd(b),gg=_mm256_load_pd(g);
        const auto band=_mm256_mul_pd(_mm256_add_pd(aa,_mm256_mul_pd(gg,_mm256_sub_pd(xa,bb))),_mm256_load_pd(inv));
        const auto lo=_mm256_add_pd(bb,_mm256_mul_pd(gg,band));
        _mm256_store_pd(a,_mm256_sub_pd(_mm256_add_pd(band,band),aa));_mm256_store_pd(b,_mm256_sub_pd(_mm256_add_pd(lo,lo),bb));
        for(int j=0;j<4;++j){auto* state=c?v[j]->filterSideState:v[j]->filterState;state[0]=a[j];state[1]=b[j];}
        auto yv=_mm256_cvtpd_ps(mode==2?_mm256_sub_pd(_mm256_sub_pd(xa,_mm256_mul_pd(_mm256_load_pd(damping),band)),lo):mode==3?band:lo);
        if(mode==4){
            for(int j=0;j<4;++j){auto* state=c?v[j]->filterSideCascade:v[j]->filterCascade;a[j]=state[0];b[j]=state[1];}
            xa=_mm256_cvtps_pd(yv);aa=_mm256_load_pd(a);bb=_mm256_load_pd(b);gg=_mm256_load_pd(g2);
            const auto band2=_mm256_mul_pd(_mm256_add_pd(aa,_mm256_mul_pd(gg,_mm256_sub_pd(xa,bb))),_mm256_load_pd(inv2));
            const auto lo2=_mm256_add_pd(bb,_mm256_mul_pd(gg,band2));
            _mm256_store_pd(a,_mm256_sub_pd(_mm256_add_pd(band2,band2),aa));_mm256_store_pd(b,_mm256_sub_pd(_mm256_add_pd(lo2,lo2),bb));
            for(int j=0;j<4;++j){auto* state=c?v[j]->filterSideCascade:v[j]->filterCascade;state[0]=a[j];state[1]=b[j];}
            yv=_mm256_cvtpd_ps(lo2);
        }
        _mm_store_ps(y[c],yv);
    }
    for(int j=0;j<4;++j)out[j]={y[0][j],y[1][j]};
}
struct Data {
    std::array<std::optional<Stage>,24> slots;
    std::array<State,24> previous{};
    std::array<uint64_t,24> frame{},age{};
    std::array<uint32_t,24> flags{},window{};
    uint64_t n=0,one=0,svf=0,scalar=0,continuous=0,initial=0,ownerSwitch=0,nativeExact=0;
    void process(const Record* records,int count){
        const Record* r[24]{};Stage* v[24]{};FilterResult out[24]{};
        for(int j=0;j<count;++j){
            auto& q=records[j];auto& s=slots[q.slot];
            bool contiguous=s&&frame[q.slot]+1==q.frame&&age[q.slot]==q.age&&window[q.slot]==q.window&&((flags[q.slot]^q.flags)&Draining)==0;
            if(contiguous){
                // Actual capture's state snapshots are a direct continuity
                // gate. Any break must be unambiguously another generation
                // or downstream owner, not papered over by fresh loading.
                if(previous[q.slot]!=q.before)throw std::runtime_error("captured continuity differs");
                ++continuous;
            }else{
                if(s&&((flags[q.slot]^q.flags)&Draining))++ownerSwitch;
                ++initial;
            }
            // Replay each captured state independently: libm results are not
            // guaranteed bit-identical between GCC and MSVC.
            s.emplace(q.before);previous[q.slot]=q.after;
            frame[q.slot]=q.frame;age[q.slot]=q.age;window[q.slot]=q.window;flags[q.slot]=q.flags;
            r[j]=&q;v[j]=&*s;
        }
        for(int j=0;j<count;){
            int mode=r[j]->mode;bool valid=true;
            int width=mode==0?8:4;
            if(j+width>count)valid=false;
            if(valid)for(int k=0;k<width;++k)if(r[j+k]->mode!=uint32_t(mode)||(mode!=0&&!(r[j+k]->flags&Stereo)))valid=false;
            if(!valid){out[j]=scalarFilter(*r[j],*v[j]);++scalar;++j;}
            else if(mode==0){onepole8(r+j,v+j,out+j);j+=8;one+=8;}
            else{svf4(r+j,v+j,out+j);j+=4;svf+=4;}
        }
        for(int j=0;j<count;++j){
            const auto& q=*r[j];Stage scalar(q.before);
            const auto sy=scalarFilter(q,scalar);
            const auto so=finish(q,scalar,sy),bo=finish(q,*v[j],out[j]);
            if(sy.mid!=out[j].mid||sy.side!=out[j].side||so!=bo||snapshot(scalar)!=snapshot(*v[j]))
                throw std::runtime_error("local scalar/vector differs");
            if(std::equal(so.begin(),so.end(),q.output.begin())&&snapshot(scalar)==q.after)++nativeExact;
            ++n;
        }
    }
};
int main(){
    char magic[8];uint64_t count;uint32_t block,bytes;
    std::cin.read(magic,8);std::cin.read(reinterpret_cast<char*>(&count),8);std::cin.read(reinterpret_cast<char*>(&block),4);std::cin.read(reinterpret_cast<char*>(&bytes),4);
    if(std::memcmp(magic,"SINP0001",8)||bytes!=sizeof(Record))return 2;
    std::array<Record,24> row;int size=0;Data data;
    for(uint64_t i=0;i<count;++i){
        Record r;std::cin.read(reinterpret_cast<char*>(&r),sizeof(r));if(!std::cin)return 3;
        if(size&&(r.frame!=row[0].frame||r.window!=row[0].window)){data.process(row.data(),size);size=0;}
        if(size>=24||r.slot>=24)throw std::runtime_error("packet ordering");
        row[size++]=r;
    }
    if(size)data.process(row.data(),size);
    // The artifact's early contribution records are separate and unchanged.
    uint64_t early=0;std::cin.read(reinterpret_cast<char*>(&early),8);
    std::cin.ignore(std::streamsize(early)*72);
    if(!std::cin||std::cin.peek()!=EOF)throw std::runtime_error("truncated or unexpected early records");
    std::cout<<block<<","<<count<<","<<data.n<<","<<data.one<<","<<data.svf<<","<<data.scalar<<","<<data.continuous<<","<<data.initial<<","<<data.ownerSwitch<<","<<data.nativeExact<<","<<early<<"\n";
}

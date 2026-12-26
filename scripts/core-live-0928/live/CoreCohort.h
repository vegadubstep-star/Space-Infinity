#pragma once
#include "CoreReference.h"
#include "CohortSource.h"
// Cohort-owned full-rate source through final per-note post processing.
// Exact original scalar libm for nonlinearities. No alternate filter rate.
namespace co {
namespace stage {
using V=__m256; using D=__m256d;
using namespace cohort;
struct alignas(32) Doubles {
    double v[8]{};
    D load(int j)const{return _mm256_load_pd(v+j);}
    void save(int j,D x){_mm256_store_pd(v+j,x);}
};
struct alignas(32) State {
    broadstage::Stage body,voltage;
    broadstage::V pole[2];
    Doubles svf[2][2],cascade[2][2],bass[2],mud[2],air[2],dcIn[2],dcOut[2];
    void unpack(const std::array<par::Voice,8>& v,const par::Context& c,int first){
        for(int j=0;j<8;++j){
            const auto& q=v[j];const auto& s=q.state;
            body.profile[j]=s.sig.tone[0].profile;
            for(int ch=0;ch<2;++ch){
                for(int o=0;o<2;++o){
                    const auto& t=s.sig.tone[o];
                    body.lo[o][ch].v[j]=t.low[ch];body.body[o][ch].v[j]=t.body[ch];body.air[o][ch].v[j]=t.air[ch];
                }
                body.preDc[ch].v[j]=s.sig.pre.dc[ch];body.postDc[ch].v[j]=q.post.postDc[ch];body.bass[ch].v[j]=s.sig.filterBass[ch];
                body.mem[ch].v[j]=s.colour.memory[ch];body.input[ch].v[j]=s.colour.input[ch];body.output[ch].v[j]=s.colour.output[ch];
                voltage.mem[ch].v[j]=q.voltage.memory[ch];voltage.input[ch].v[j]=q.voltage.input[ch];voltage.output[ch].v[j]=q.voltage.output[ch];
                pole[ch].v[j]=s.pole[ch];
                for(int a=0;a<2;++a){svf[ch][a].v[j]=s.svf[ch][a];cascade[ch][a].v[j]=s.cascade[ch][a];}
                bass[ch].v[j]=q.post.bass[ch];mud[ch].v[j]=q.post.mud[ch];air[ch].v[j]=q.post.air[ch];dcIn[ch].v[j]=q.post.dcIn[ch];dcOut[ch].v[j]=q.post.dcOut[ch];
            }
        }
    }
    void pack(std::array<par::Voice,8>& v,const par::Context& c){
        for(int j=0;j<8;++j){auto& q=v[j];auto& s=q.state;
            for(int ch=0;ch<2;++ch){
                for(int o=0;o<2;++o){auto& t=s.sig.tone[o];if(c.signature>0)t.profile=body.profile[j];t.low[ch]=body.lo[o][ch].v[j];t.body[ch]=body.body[o][ch].v[j];t.air[ch]=body.air[o][ch].v[j];}
                s.sig.pre.dc[ch]=body.preDc[ch].v[j];q.post.postDc[ch]=body.postDc[ch].v[j];s.sig.filterBass[ch]=body.bass[ch].v[j];
                s.colour.memory[ch]=body.mem[ch].v[j];s.colour.input[ch]=body.input[ch].v[j];s.colour.output[ch]=body.output[ch].v[j];
                q.voltage.memory[ch]=voltage.mem[ch].v[j];q.voltage.input[ch]=voltage.input[ch].v[j];q.voltage.output[ch]=voltage.output[ch].v[j];
                s.pole[ch]=pole[ch].v[j];
                for(int a=0;a<2;++a){s.svf[ch][a]=svf[ch][a].v[j];s.cascade[ch][a]=cascade[ch][a].v[j];}
                q.post.bass[ch]=bass[ch].v[j];q.post.mud[ch]=mud[ch].v[j];q.post.air[ch]=air[ch].v[j];q.post.dcIn[ch]=dcIn[ch].v[j];q.post.dcOut[ch]=dcOut[ch].v[j];
            }
        }
    }
    V filter(V x,int ch,const par::Frame& fr,int first,int mode){
        if(mode==0){alignas(32) float alpha[8],res[8];for(int j=0;j<8;++j){auto& q=fr.local[first+j];alpha[j]=q.alpha;res[j]=1+q.res*.7f;}
        auto z=pole[ch].load(0);z=add(z,mul(_mm256_load_ps(alpha),sub(mul(x,_mm256_load_ps(res)),z)));pole[ch].store(0,z);return z;}
        auto stage=[&](V x,Doubles* state,bool secondary){
            __m128 out[2];for(int j=0;j<8;j+=4){
                alignas(32) double g4[4],r4[4];
                for(int i=0;i<4;++i){const auto& local=fr.local[first+j+i];auto& q=secondary?local.second:local.filter;g4[i]=q.g;r4[i]=q.reciprocal;}
                auto z1=state[0].load(j),z2=state[1].load(j),g=_mm256_load_pd(g4),sig=_mm256_cvtps_pd(j?_mm256_extractf128_ps(x,1):_mm256_castps256_ps128(x));
                auto band=_mm256_mul_pd(_mm256_add_pd(z1,_mm256_mul_pd(g,_mm256_sub_pd(sig,z2))),_mm256_load_pd(r4));
                auto lp=_mm256_add_pd(z2,_mm256_mul_pd(g,band));
                state[0].save(j,_mm256_sub_pd(_mm256_add_pd(band,band),z1));state[1].save(j,_mm256_sub_pd(_mm256_add_pd(lp,lp),z2));
                out[j/4]=_mm256_cvtpd_ps(lp);
            }return cat(out[0],out[1]);
        };
        x=stage(x,svf[ch],false);if(mode==4)x=stage(x,cascade[ch],true);return x;
    }
    V postCircuit(int ch,V x,const infinity::postsoa::OwnedBank& coef,const infinity::postsoa::Controls& c){
        __m128 out[2];
        for(int j=0;j<8;j+=4){
            auto sig=_mm256_cvtps_pd(j?_mm256_extractf128_ps(x,1):_mm256_castps256_ps128(x));
            auto clean=_mm256_add_pd(_mm256_sub_pd(sig,dcIn[ch].load(j)),_mm256_mul_pd(d(coef.dc),dcOut[ch].load(j)));
            dcIn[ch].save(j,sig);dcOut[ch].save(j,clean);
            auto advance=[&](Doubles& hist,double p){auto z=hist.load(j);z=_mm256_add_pd(z,_mm256_mul_pd(d(p),_mm256_sub_pd(clean,z)));hist.save(j,z);return z;};
            auto b=advance(bass[ch],coef.low),m=advance(mud[ch],coef.mid),a=advance(air[ch],coef.high);
            auto y=_mm256_add_pd(clean,_mm256_mul_pd(d(c.middle),_mm256_sub_pd(m,b)));
            y=_mm256_add_pd(y,_mm256_mul_pd(d(c.brilliance),_mm256_sub_pd(clean,a)));
            y=_mm256_add_pd(y,_mm256_mul_pd(d(.025),b));out[j/4]=_mm256_cvtpd_ps(y);
        }
        return cat(out[0],out[1]);
    }
    V resonance(V x,int ch,const par::Frame& fr,int first,float sig,int mode,const infinity::SignatureCoefficients& c){
        if(sig<=0)return x;
        alignas(32) float wet[8];for(int j=0;j<8;++j){auto& q=fr.local[first+j];wet[j]=sig*(mode==5?.075f:.125f)*std::clamp(q.res/.95f,0.f,1.f)*std::clamp((q.fc-60.f)/180.f,0.f,1.f);}
        auto b=body.advance(body.bass[ch],0,x,s(c.bass));return add(x,mul(_mm256_load_ps(wet),b));
    }
    V centre(const par::Frame& fr,int first){
        __m128 out[2];for(int j=0;j<8;j+=4)out[j/4]=_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_sub_pd(bass[0].load(j),bass[1].load(j)),_mm256_setr_pd(.175*fr.local[first+j].centre,.175*fr.local[first+j+1].centre,.175*fr.local[first+j+2].centre,.175*fr.local[first+j+3].centre)));
        return cat(out[0],out[1]);
    }
};
template<bool pairs> void render(const par::Input& in,par::Output& out) noexcept {
    using namespace infinity;
    auto& c=*in.ctx;auto& f=c.f;
    std::array<par::Voice,8> voices;std::copy(in.states,in.states+8,voices.begin());
    Phases phase[2];Pitch pitch;State bank;bank.unpack(voices,c,in.first);
    for(int j=0;j<8;++j)for(int o=0;o<2;++o)for(int t=0;t<16;++t)phase[o].v[t][j]=voices[j].phase.p[o][t];
    for(int k=0;k<in.count;++k){
        const auto& fr=in.frames[k];
        for(int j=0;j<8;++j) assert(fr.local[in.first+j].active);
        for(int j=0;j<8;++j){auto& ctl=fr.local[in.first+j];pitch.rate[j]=ctl.rate;pitch.base[j]=ctl.base;bank.body.prepare(c.sig,j,ctl.rate*f.rate);}
        auto raw=s(0),side=s(0);
        for(int o=0;o<2;++o){
            alignas(32) float gs[8],ws[8];for(int j=0;j<8;++j){auto& ctl=fr.local[in.first+j];gs[j]=ctl.gain[o];ws[j]=ctl.width[o];}
            auto m=raw,w=side,gain=_mm256_load_ps(gs),width=_mm256_load_ps(ws);
            auto frame=c.frames[o];frame.frameMix=fr.scan;
            if(c.waves[o]>=4)cohort::render<4,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            else if(c.waves[o]==1)cohort::render<1,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            else cohort::render<0,pairs>(phase[o],pitch,f.ratio[o].data(),f.log[o].data(),f.weights[o].data(),f.stereo[o].data(),frame,gain,width,m,w);
            raw=add(raw,bank.body.tone(o,0,0,sub(m,raw),c.signature,c.sig));
            side=add(side,bank.body.tone(o,1,0,sub(w,side),c.signature,c.sig));
        }
        alignas(32) float subs[8],noise[8],gains[8];
        for(int j=0;j<8;++j){
            auto& st=voices[j].state;auto id=in.first+j;
            st.subPhase+=pitch.rate[j]*.5;if(st.subPhase>=1)st.subPhase-=1;
            st.sub=float(.012*std::sin(st.subPhase*2*::pi));subs[j]=st.sub;
            auto& rng=st.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            noise[j]=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
            gains[j]=fr.local[id].env*.14f;
        }
        raw=add(raw,_mm256_load_ps(noise));
        if(c.signature>0){
            auto l=bank.body.signatureColour(0,0,add(raw,side),c.signature,c.sig,false),r=bank.body.signatureColour(1,0,sub(raw,side),c.signature,c.sig,false);
            raw=mul(s(.5f),add(l,r));side=mul(s(.5f),sub(l,r));
        }
        if(c.drive.amount>0){
            auto l=bank.body.drive(add(raw,side),c.drive,false),r=bank.body.drive(sub(raw,side),c.drive,false);
            raw=mul(s(.5f),add(l,r));side=mul(s(.5f),sub(l,r));
        }
        auto m=bank.resonance(bank.filter(raw,0,fr,in.first,f.mode),0,fr,in.first,c.signature,f.mode,c.sig);
        auto w=bank.resonance(bank.filter(side,1,fr,in.first,f.mode),1,fr,in.first,c.signature,f.mode,c.sig);
        m=add(m,_mm256_load_ps(subs));
        auto vl=add(m,w),vr=sub(m,w),gain=_mm256_load_ps(gains),l=mul(vl,gain),r=mul(vr,gain);
        if(c.voltageBlend<.999999f){l=bank.body.colour(0,0,l,c.col,false);r=bank.body.colour(1,0,r,c.col,false);}
        if(c.voltageBlend>.000001f){auto cl=mul(bank.voltage.colour(0,0,vl,c.voltage,false),gain),cr=mul(bank.voltage.colour(1,0,vr,c.voltage,false),gain);l=add(l,mul(s(c.voltageBlend),sub(cl,l)));r=add(r,mul(s(c.voltageBlend),sub(cr,r)));}
        alignas(32) float fades[8];for(int j=0;j<8;++j)fades[j]=fr.local[in.first+j].onset?fr.local[in.first+j].onsetGain:1.f;
        l=mul(l,_mm256_load_ps(fades));r=mul(r,_mm256_load_ps(fades));
        if(c.circuit){l=bank.postCircuit(0,l,voices[0].post,c.post);r=bank.postCircuit(1,r,voices[0].post,c.post);auto lo=bank.centre(fr,in.first);l=sub(l,lo);r=add(r,lo);}
        if(c.post.signature){
            l=bank.body.signatureColour(0,0,l,c.signature,c.sig,true);r=bank.body.signatureColour(1,0,r,c.signature,c.sig,true);
        }
        alignas(32) float left[8],right[8];_mm256_store_ps(left,l);_mm256_store_ps(right,r);
        for(int j=0;j<8;++j){out.pcm[j][k][0]=left[j];out.pcm[j][k][1]=right[j];}
    }
    bank.pack(voices,c);
    for(int j=0;j<8;++j){for(int o=0;o<2;++o)for(int t=0;t<16;++t)voices[j].phase.p[o][t]=phase[o].v[t][j];out.states[j]=voices[j];}
}
}
}

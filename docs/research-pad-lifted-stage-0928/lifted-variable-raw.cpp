#include "broad_fixture.cpp"
#include "PostVoiceSoA.h"
#include "reference-variable.h"
#include "VariableStage0928.h"
#include <iomanip>
#include <limits>
namespace lifted {
using M=__m256;
inline M S(float x){return _mm256_set1_ps(x);}
inline M A(M a,M b){return _mm256_add_ps(a,b);}
inline M D(M a,M b){return _mm256_sub_ps(a,b);}
inline M P(M a,M b){return _mm256_mul_ps(a,b);}
inline M Q(M a,M b){return _mm256_div_ps(a,b);}
constexpr int max=256;
struct alignas(32) Block {
    float lr[2*max],delta[2*max],history[2*max],fed[2*max];
    float sub[max];
};
inline M load(const float*p){return _mm256_loadu_ps(p);}
inline void store(float*p,M v){_mm256_storeu_ps(p,v);}
struct SharedTape {
    variable0928::SignatureTape sig;
    variable0928::DriveTape drive;
    variable0928::ColourTape col,voltage;
    void prepare(const par::Frame* frames,int n){
        for(int k=0;k<n;++k){ const auto& f=frames[k];
            sig.set(k,f.signature);drive.set(k,f.drive);
            col.set(k,f.col,f.blend<.999999f);
            voltage.set(k,f.voltage,f.blend>.000001f);
        }
    }
};
void render(const par::Input& in,par::Output& out,bool rational,const SharedTape& tape) noexcept {
    using namespace infinity;
    const auto& c=*in.ctx;const auto& f=c.f;
    for(int j=0;j<par::group;++j){
        const auto id=in.first+j;const auto& note=f.initial[id];
        auto v=in.states[j];auto& s=v.state;
        int start=std::clamp(note.start-in.start,0,in.count);
        for(int k=0;k<start;++k){out.pcm[j][k][0]=out.pcm[j][k][1]=0;}
        for(int a=start;a<in.count;a+=max){
            const int n=std::min(max,in.count-a);
            Block b, voltage;
            variable0928::Scratch scratch;
            SharedTape tail;const SharedTape* use=&tape;if(a!=0){tail.prepare(in.frames+a,n);use=&tail;}
            float gainTape[max];
            for(int k=0;k<n;++k){
                const auto& fr=in.frames[a+k];const auto& p=*fr.c;
                float raw=0,side=0;
                for(int o=0;o<2;++o){
                    float m=raw,w=side,gain=(o==0?.58f:.36f)*(0.9f+.1f*fr.scan);
                    auto* ph=v.phase.p[o].data();
                    if(c.waves[o]>=4){
                        auto frame=c.frames[o];frame.frameMix=fr.scan;
                        renderAdjacentTable16(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,c.base[id],false,frame,gain,1,m,w);
                    }else if(c.waves[o]==1)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                    else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                    m-=raw;w-=side; // Original oscillator B begins with the previous stereo accumulator.
                s.sig.oscillator(o,m,w,fr.signature,16,true,c.sig,note.pitch*f.rate);
                    raw+=m;side+=w;
                }
                s.subPhase+=note.pitch*.5;if(s.subPhase>=1)s.subPhase-=1;
                s.sub=float(.012*std::sin(s.subPhase*2*::pi));b.sub[k]=s.sub;
                auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
                raw+=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
                b.lr[2*k]=fr.signature>0?raw+side:raw;b.lr[2*k+1]=fr.signature>0?raw-side:side;
            }
            // First L/R conversion is original preFilter. Original converts
            // back to M/S, then drive does its own conversion; preserve both
            // rounded operations even though they are algebraic inverses.
            variable0928::signature(b.lr,n,scratch,s.sig.pre.dc.data(),use->sig,c.sig,false);
            for(int k=0;k<n;++k){
                float l=b.lr[2*k],r=b.lr[2*k+1];
                const auto& fr=in.frames[a+k];float m=fr.signature>0?.5f*(l+r):l,w=fr.signature>0?.5f*(l-r):r;
                if(fr.drive.amount>0){b.lr[2*k]=m+w;b.lr[2*k+1]=m-w;}
                else {b.lr[2*k]=m;b.lr[2*k+1]=w;}
            }
            variable0928::drive(b.lr,n,use->drive,rational);
            for(int k=0;k<n;++k){
                const auto& fr=in.frames[a+k];const auto& p=*fr.c;
                float raw=b.lr[2*k],side=b.lr[2*k+1];
                if(fr.drive.amount>0){float l=raw,r=side;raw=.5f*(l+r);side=.5f*(l-r);}
                float m,w;
                if(f.mode==0){
                    s.pole[0]+=fr.alpha*(raw*(1+p.resonance*.7f)-s.pole[0]);m=s.pole[0];
                    s.pole[1]+=fr.alpha*(side*(1+p.resonance*.7f)-s.pole[1]);w=s.pole[1];
                }else{
                    auto y=svfStereoPair(fr.filter,raw,side,s.svf[0],s.svf[1],0);
                    if(f.mode==4)y=svfStereoPair(fr.second,y[0],y[1],s.cascade[0],s.cascade[1],0);
                    m=y[0];w=y[1];
                }
                s.sig.resonanceBody(m,w,fr.signature,f.mode,p.resonance,fr.fc,c.sig);
                m+=b.sub[k];
                const float gain=f.env[in.start+a+k][id]*.14f;
                const float vl=m+w,vr=m-w;gainTape[k]=gain;
                b.lr[2*k]=vl*gain;b.lr[2*k+1]=vr*gain;
                voltage.lr[2*k]=vl;voltage.lr[2*k+1]=vr;
            }
            variable0928::colour(b.lr,n,scratch,s.colour,use->col,rational);
            variable0928::colour(voltage.lr,n,scratch,v.voltage,use->voltage,rational);
            for(int k=0;k<n;++k){const auto& fr=in.frames[a+k];if(fr.blend>.000001f){float cl=voltage.lr[2*k]*gainTape[k],cr=voltage.lr[2*k+1]*gainTape[k];b.lr[2*k]+=fr.blend*(cl-b.lr[2*k]);b.lr[2*k+1]+=fr.blend*(cr-b.lr[2*k+1]);}
                auto controls=fr.post;controls.signature=false;
                infinity::postsoa::scalarOwnedOne(v.post,0,b.lr[2*k],b.lr[2*k+1],1-.35f*fr.scan,c.circuit,controls,c.sig);
            }
            variable0928::signature(b.lr,n,scratch,v.post.postDc.data(),use->sig,c.sig,true);
            for(int k=0;k<n;++k){out.pcm[j][a+k][0]=b.lr[2*k];out.pcm[j][a+k][1]=b.lr[2*k+1];}
        }
        out.states[j]=v;
    }
}
}
struct LiftResult{double ms;std::vector<float> output;std::array<par::Voice,notes> states;};
LiftResult run(const par::Context& ctx,const std::vector<par::Frame>& frames,int tile,int mode){
    auto& f=ctx.f;
    LiftResult r{};r.output.resize(size_t(f.N)*2);
    for(int i=0;i<notes;++i){for(int o=0;o<2;++o)r.states[i].phase.p[o]=f.initial[i].phase[o];r.states[i].state.noise+=i*9171;infinity::postsoa::Bank initial;initial.prepare(f.rate);auto& post=r.states[i].post;post.rate=initial.rate;post.low=initial.low;post.mid=initial.mid;post.high=initial.high;post.dc=initial.dc;}
    par::Input in;in.ctx=&ctx;par::Output out;lifted::SharedTape tape;
    const auto t=std::chrono::steady_clock::now();
    for(int offset=0;offset<f.N;offset+=tile){
        int n=std::min(tile,f.N-offset);if(mode)tape.prepare(frames.data()+offset,n);
        for(int j=0;j<notes;j+=par::group){
            in.first=j;in.start=offset;in.count=n;in.frames=frames.data()+offset;
            for(int k=0;k<par::group;++k)in.states[k]=r.states[j+k];
            if(mode==0)par::render(in,out);else lifted::render(in,out,mode==2,tape);
            for(int k=0;k<par::group;++k){r.states[j+k]=out.states[k];for(int i=0;i<n;++i){auto at=2*size_t(offset+i);r.output[at]+=out.pcm[k][i][0];r.output[at+1]+=out.pcm[k][i][1];}}
        }
    }
    r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
    return r;
}
int main(int argc,char**argv){
    Tables tables;
    std::cout<<"rate,filter,motion,wa,wb,drive,tile,pass,mode,ms,samples,pcm_exact,state_exact,phase_exact,relative_db,max_abs,rms_delta_db,mono_delta_db,max_step_delta\n";
    int which=0;
    for(int rate:{44100,48000,96000})for(int filter:{0,4})for(int motion:{0,2})for(int shape:{0,30,6}){
        int cas=which++;
        if(argc>1&&cas!=std::atoi(argv[1]))continue;
        const float drive=(shape==30?.24f:.045f);
        Fixture f(rate,filter,motion,shape,8400.,.32);
        par::Context c(f,tables,shape,7,drive);
        std::vector<par::Frame> frames(f.N);
        for(int i=0;i<f.N;++i){
            auto& fr=frames[i];auto& p=f.controls[i];
            fr.c=&p;
            fr.scan=motion?float(.5+.4*std::sin(i*2*pi*.33/f.rate)):.35f;
            fr.alpha=float(-std::expm1(-2*std::atan(p.g)));fr.fc=float(std::atan(p.g)*f.rate/pi);
            fr.filter.prepare(p.g,1.4142f-p.resonance*1.34f);fr.second.prepare(p.g,1.4142f);
            const float sweep=motion?float(.5+.5*std::sin(i*2*pi*1.7/f.rate)):.5f;
            fr.signature=motion&&i%733<17?0.f:.11f+.36f*sweep;
            fr.drive.configure(motion&&i%941<19?0.f:drive*(.6f+.8f*sweep),18.f);
            fr.col=AnalogueColourSettings::make(.012f*sweep,.015f*sweep,.04f*sweep,.025f*sweep,f.rate);
            fr.voltage=AnalogueColourSettings::voltage(.039f*sweep,.022f*sweep,.031f*sweep,.027f*sweep,f.rate,1.3f);
            fr.blend=shape==0?0.f:shape==30?(.2f+.6f*sweep):1.f;
            fr.post=infinity::postsoa::Controls(fr.signature,.37f+.1f*sweep);

        }
        LiftResult ref;const int sequence[]={0,1,2,2,1,0};
        for(int pass=0;pass<6;++pass){
            int mode=sequence[pass];auto r=run(c,frames,256,mode);
            if(pass==0)ref=r;
            bool exact=std::memcmp(ref.output.data(),r.output.data(),r.output.size()*sizeof(float))==0;
            bool state=true,phase=true;
            for(int j=0;j<notes;++j){state&=par::same(ref.states[j],r.states[j]);phase&=ref.states[j].phase.p[0]==r.states[j].phase.p[0]&&ref.states[j].phase.p[1]==r.states[j].phase.p[1];}
            long double e=0,p=0,q=0,m=0,rm=0;float mx=0;double ss=0,rs=0;
            for(size_t i=0;i<r.output.size();++i){double a=ref.output[i],b=r.output[i],d=b-a;e+=d*d;p+=a*a;q+=b*b;mx=std::max(mx,float(std::abs(d)));if(i>=2){ss=std::max(ss,std::abs(b-r.output[i-2]));rs=std::max(rs,std::abs(a-ref.output[i-2]));}}
            for(size_t i=0;i<r.output.size();i+=2){double a=(ref.output[i]+ref.output[i+1])*.5,b=(r.output[i]+r.output[i+1])*.5;rm+=a*a;m+=b*b;}
            std::cout<<rate<<','<<filter<<','<<motion<<','<<shape<<",7,"<<drive<<",256,"<<pass<<','<<mode<<','<<std::setprecision(10)<<r.ms<<','<<r.output.size()<<','<<exact<<','<<state<<','<<phase<<','<<(e==0?-999.:10*std::log10(e/p))<<','<<mx<<','<<10*std::log10(q/p)<<','<<10*std::log10(m/rm)<<','<<ss-rs<<std::endl;
            if(!phase||((mode<2)&&(!exact||!state)))return 3;
        }
    }
}

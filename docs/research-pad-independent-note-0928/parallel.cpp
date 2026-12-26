// Nonblocking independent-note research. Actual original 4x source and note
// kernels from the earlier synthetic fixture. Not the plugin or a release.
// Workers own private snapshots, never canonical voice state. The audio caller
// never waits, locks, allocates, or consumes an incomplete result.
#include "broad_fixture.cpp"
#include <thread>
#include <atomic>
#include <ctime>
#include <numeric>
#include <cassert>

namespace par {
constexpr int maxFrames=1024,group=4,groups=notes/group;
static_assert(groups==6);
struct Voice {
    Bank::Phase phase{};
    ActualNote state{};
};
struct Frame {
    const Control* c;
    PreparedAnalogueSvf filter,second;
    float scan,alpha,fc;
};
struct Context {
    const Fixture& f;
    infinity::SignatureCoefficients sig;
    infinity::MusicalDrive drive;
    AnalogueColourSettings col;
    infinity::BuiltinFrameRead frames[2];
    int waves[2];
    float signature=.25f;
    double base[notes]{};
    Context(const Fixture& fixture,const Tables& tables,int wa,int wb,float amount):f(fixture),waves{wa,wb}{
        sig.prepare(f.rate);drive.configure(amount,18.f);
        col=AnalogueColourSettings::make(.012f,.015f,.04f,.025f,f.rate);
        for(int o=0;o<2;++o)if(waves[o]>=4)frames[o]=tables.frame(waves[o]);
        for(int j=0;j<notes;++j)base[j]=std::log2(f.initial[j].pitch*1024.);
    }
};
struct Output {
    Voice states[group]{};
    alignas(32) float pcm[group][maxFrames][2]{};
};
struct Input {
    const Context* ctx=nullptr;
    Voice states[group]{};
    Frame frames[maxFrames]{};
    int first=0,start=0,count=0;
};
void render(const Input& in,Output& out) noexcept {
    using namespace infinity;
    const auto& c=*in.ctx;const auto& f=c.f;
    for(int j=0;j<group;++j){
        const auto id=in.first+j;const auto& note=f.initial[id];
        auto v=in.states[j];auto& s=v.state;
        for(int k=0;k<in.count;++k){
            const int n=in.start+k;auto& dest=out.pcm[j][k];
            if(n<note.start){dest[0]=dest[1]=0;continue;}
            const auto& fr=in.frames[k];const auto& p=*fr.c;
            float raw=0,side=0;
            for(int o=0;o<2;++o){
                float m=0,w=0,gain=o==0?.58f:.36f;
                auto* ph=v.phase.p[o].data();
                if(c.waves[o]>=4){
                    auto frame=c.frames[o];frame.frameMix=fr.scan;
                    renderAdjacentTable16(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,c.base[id],false,frame,gain,1,m,w);
                }else if(c.waves[o]==1)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),note.pitch,1,gain,1,m,w);
                s.sig.oscillator(o,m,w,c.signature,16,true,c.sig,note.pitch*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=note.pitch*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*std::sin(s.subPhase*2*::pi));
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            raw+=(float(rng>>8)*(2.f/16777215.f)-1.f)*.002f;
            s.sig.preFilter(raw,side,c.signature,c.sig);
            if(c.drive.amount>0){const float l=c.drive.process(raw+side),r=c.drive.process(raw-side);raw=.5f*(l+r);side=.5f*(l-r);}
            float m,w;
            if(f.mode==0){
                s.pole[0]+=fr.alpha*(raw*(1+p.resonance*.7f)-s.pole[0]);m=s.pole[0];
                s.pole[1]+=fr.alpha*(side*(1+p.resonance*.7f)-s.pole[1]);w=s.pole[1];
            }else{
                auto y=svfStereoPair(fr.filter,raw,side,s.svf[0],s.svf[1],0);
                if(f.mode==4)y=svfStereoPair(fr.second,y[0],y[1],s.cascade[0],s.cascade[1],0);
                m=y[0];w=y[1];
            }
            s.sig.resonanceBody(m,w,c.signature,f.mode,p.resonance,fr.fc,c.sig);
            m+=s.sub;
            const float gain=f.env[n][id]*.14f;
            auto colour=colourPair(s.colour,c.col,(m+w)*gain,(m-w)*gain);
            s.sig.postVca(colour[0],colour[1],c.signature,c.sig);
            dest[0]=colour[0];dest[1]=colour[1];
        }
        out.states[j]=v;
    }
}
bool same(const Voice& a,const Voice& b){
    const auto& x=a.state;const auto& y=b.state;
    if(a.phase.p[0]!=b.phase.p[0]||a.phase.p[1]!=b.phase.p[1]||x.noise!=y.noise||x.subPhase!=y.subPhase||x.sub!=y.sub)return false;
    for(int c=0;c<2;++c){
        if(x.pole[c]!=y.pole[c])return false;
        for(int k=0;k<2;++k)if(x.svf[c][k]!=y.svf[c][k]||x.cascade[c][k]!=y.cascade[c][k])return false;
        if(x.colour.memory[c]!=y.colour.memory[c]||x.colour.input[c]!=y.colour.input[c]||x.colour.output[c]!=y.colour.output[c]||x.sig.filterBass[c]!=y.sig.filterBass[c])return false;
        for(int o=0;o<2;++o){
            const auto& p=x.sig.tone[o];const auto& q=y.sig.tone[o];
            if(p.low!=q.low||p.body!=q.body||p.air!=q.air||
               p.profile.lower!=q.profile.lower||p.profile.upper!=q.profile.upper||p.profile.air!=q.profile.air||
               p.profile.bodyGain!=q.profile.bodyGain||p.profile.bassGain!=q.profile.bassGain||p.profile.airLoss!=q.profile.airLoss||
               p.profile.previousFrequency!=q.profile.previousFrequency||p.profile.previousPole!=q.profile.previousPole)return false;
        }
    }
    return x.sig.pre.dc==y.sig.pre.dc&&x.sig.post.dc==y.sig.post.dc;
}
// Single producer/consumer fixed mailbox. 0=free,1=work,2=done. Only the
// callback publishes 1; only worker publishes 2. Late output remains isolated.
struct alignas(64) Slot {
    std::atomic<unsigned> flag{0};
    std::atomic<bool> stop{false};
    Input input{};
    Output output{};
    std::thread thread;
    void startThread(){
        thread=std::thread([this]{
            while(!stop.load(std::memory_order_relaxed)){
                if(flag.load(std::memory_order_acquire)==1){
                    render(input,output);
                    flag.store(2,std::memory_order_release);
                }else std::this_thread::yield(); // worker only; research busy-poll
            }
        });
    }
    void finish(){stop.store(true,std::memory_order_relaxed);if(thread.joinable())thread.join();}
};
struct Trial {
    std::vector<float> pcm;
    std::array<Voice,notes> state{};
    std::vector<double> full,all;
    int submitted=0,onTime=0,duplicate=0,busy=0;
    double cpuMs=0,threadMs=0;
};
double cpu(clockid_t clock){
    timespec t{};clock_gettime(clock,&t);return t.tv_sec*1e3+t.tv_nsec*1e-6;
}
Trial run(const Context& c,int block,bool parallel){
    Trial r{};const auto& f=c.f;r.pcm.resize(f.N*2);
    r.full.reserve(f.N/(4*block)+1);r.all.reserve(f.N/(4*block)+1);
    for(int j=0;j<notes;++j){
        r.state[j].phase.p[0]=f.initial[j].phase[0];r.state[j].phase.p[1]=f.initial[j].phase[1];
        r.state[j].state.noise+=j*9171;
    }
    // All state/frames/PCM slots allocated before the measured callbacks.
    auto slots=std::make_unique<Slot[]>(groups-1);
    auto outputs=std::make_unique<Output[]>(groups);
    auto in=std::make_unique<Input>();
    if(parallel)for(int k=0;k<groups-1;++k)slots[k].startThread();
    int bsize=4*block;
    double cp0=cpu(CLOCK_PROCESS_CPUTIME_ID),th0=cpu(CLOCK_THREAD_CPUTIME_ID);
    for(int start=0;start<f.N;start+=bsize){
        auto t0=std::chrono::steady_clock::now();
        int count=std::min(bsize,f.N-start);
        in->ctx=&c;in->start=start;in->count=count;
        for(int k=0;k<count;++k){
            const int n=start+k;const auto& p=f.controls[n];auto& x=in->frames[k];x.c=&p;
            x.scan=f.motion?float(.5+.45*std::sin(n*2*::pi/f.rate)):.35f;
            x.fc=float(std::atan(p.g)*f.rate/::pi);
            x.alpha=1.f-std::exp(float(-2*::pi*x.fc/f.rate));
            x.filter.prepare(p.g,1.4142f-p.resonance*1.34f);x.second.prepare(p.g,1.4142f);
        }
        auto setup=[&](Input& dest,int g){
            dest.ctx=&c;dest.first=g*group;dest.start=start;dest.count=count;
            for(int k=0;k<group;++k)dest.states[k]=r.state[g*group+k];
            if(&dest!=in.get())std::copy_n(in->frames,count,dest.frames);
        };
        bool sent[groups]{};
        if(parallel)for(int g=1;g<groups;++g){
            // If stale work is complete, it can be reclaimed. If not, use
            // the canonical state and process locally, never overwrite it.
            auto& s=slots[g-1];unsigned status=s.flag.load(std::memory_order_acquire);
            if(status==2){s.flag.store(0,std::memory_order_relaxed);status=0;}
            if(status==0){setup(s.input,g);s.flag.store(1,std::memory_order_release);sent[g]=true;++r.submitted;}
            else ++r.busy;
        }
        setup(*in,0);render(*in,outputs[0]);
        // Try all ready results first. Then immediately compute any missing
        // group; double work is possible, waiting is not.
        bool finished[groups]{true,false,false,false,false,false};
        for(int g=1;g<groups;++g)if(sent[g]&&slots[g-1].flag.load(std::memory_order_acquire)==2){
            outputs[g]=slots[g-1].output;slots[g-1].flag.store(0,std::memory_order_relaxed);finished[g]=true;++r.onTime;
        }
        for(int g=1;g<groups;++g)if(!finished[g]){
            if(sent[g]&&slots[g-1].flag.load(std::memory_order_acquire)==2){
                outputs[g]=slots[g-1].output;slots[g-1].flag.store(0,std::memory_order_relaxed);++r.onTime;
            }else{
                if(sent[g])++r.duplicate;
                setup(*in,g);render(*in,outputs[g]);
            }
        }
        for(int g=0;g<groups;++g)for(int k=0;k<group;++k)r.state[g*group+k]=outputs[g].states[k];
        for(int k=0;k<count;++k){
            float l=0,rr=0;
            for(int g=0;g<groups;++g)for(int j=0;j<group;++j){
                if(start+k<f.initial[g*group+j].start)continue;
                l+=outputs[g].pcm[j][k][0];rr+=outputs[g].pcm[j][k][1];
            }
            r.pcm[2*(start+k)]=l;r.pcm[2*(start+k)+1]=rr;
        }
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
        r.all.push_back(ms);if(start>=f.initial[23].start&&count==bsize)r.full.push_back(ms);
    }
    r.cpuMs=cpu(CLOCK_PROCESS_CPUTIME_ID)-cp0;r.threadMs=cpu(CLOCK_THREAD_CPUTIME_ID)-th0;
    if(parallel)for(int k=0;k<groups-1;++k)slots[k].finish();
    return r;
}
void summary(const std::vector<double>& v,double deadline){
    auto a=v;std::sort(a.begin(),a.end());
    auto q=[&](double p){return a[std::min(a.size()-1,size_t(p*a.size()))];};
    std::cout<<a.size()<<','<<std::accumulate(a.begin(),a.end(),0.)/a.size()<<','<<q(.5)<<','<<q(.95)<<','<<q(.99)<<','<<q(.999)<<','<<a.back()<<','<<std::count_if(a.begin(),a.end(),[&](double x){return x>deadline;});
}
}
int main(){
    Tables tables;
    std::cout<<"rate,block,motion,filter,a,b,pass,parallel,deadline,full_count,mean,p50,p95,p99,p999,max,misses,submitted,ready,duplicate,busy,process_cpu_ms,caller_cpu_ms,exact\n";
    for(int rate:{44100,48000,96000})for(int block:{128,256})for(int variant:{0,1}){
        Fixture f(rate,variant?4:0,variant?2:0,0,1800.,.65);
        par::Context c(f,tables,variant?30:0,7,.045f);
        par::Trial ref;
        for(int pass=0;pass<4;++pass){
            bool parallel=pass==1||pass==2;
            auto r=par::run(c,block,parallel);
            if(pass==0)ref=r;
            bool ok=std::memcmp(ref.pcm.data(),r.pcm.data(),r.pcm.size()*4)==0;
            for(int j=0;j<notes;++j)ok=ok&&par::same(ref.state[j],r.state[j]);
            std::cout<<rate<<','<<block<<','<<f.motion<<','<<f.mode<<','<<c.waves[0]<<','<<c.waves[1]<<','<<pass<<','<<parallel<<','<<block*1000./rate<<',';
            par::summary(r.full,block*1000./rate);
            std::cout<<','<<r.submitted<<','<<r.onTime<<','<<r.duplicate<<','<<r.busy<<','<<r.cpuMs<<','<<r.threadMs<<','<<ok<<std::endl;
            if(!ok)return 3;
        }
    }
}

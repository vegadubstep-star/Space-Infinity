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

// Test-only allocation counters on caller and worker render scopes.
#include <cstdlib>
#include <new>
namespace allocation_audit {
thread_local int scope=0;
std::atomic<unsigned long long> news[3]{},deletes[3]{};
void allocated(){if(scope)++news[scope];}
void freed(void* p){if(p&&scope)++deletes[scope];}
struct Scope {int prior;explicit Scope(int next):prior(scope){scope=next;}~Scope(){scope=prior;}};
}
void* operator new(std::size_t n){allocation_audit::allocated();if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{allocation_audit::freed(p);std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t)noexcept{::operator delete(p);}
void* operator new(std::size_t n,std::align_val_t a){allocation_audit::allocated();void* p=nullptr;if(posix_memalign(&p,size_t(a),n?n:1)==0)return p;throw std::bad_alloc();}
void* operator new[](std::size_t n,std::align_val_t a){return ::operator new(n,a);}
void operator delete(void* p,std::align_val_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::align_val_t)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t,std::align_val_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t,std::align_val_t)noexcept{::operator delete(p);}
namespace par {
constexpr int maxFrames=1024,group=1,groups=notes/group;
static_assert(groups==24);
struct Voice {
    Bank::Phase phase{};
    ActualNote state{};
    unsigned generation=0;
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
    const Frame* frames=nullptr;
    int first=0,start=0,count=0;
};
bool render(const Input& in,Output& out,const std::atomic<bool>* cancel=nullptr) noexcept {
    using namespace infinity;
    const auto& c=*in.ctx;const auto& f=c.f;
    for(int j=0;j<group;++j){
        const auto id=in.first+j;const auto& note=f.initial[id];
        auto v=in.states[j];auto& s=v.state;
        for(int k=0;k<in.count;++k){
            if(cancel&&(k&31)==0&&cancel->load(std::memory_order_relaxed))return false;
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
    return true;
}
bool same(const Voice& a,const Voice& b){
    const auto& x=a.state;const auto& y=b.state;if(a.generation!=b.generation)return false;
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
// Three preallocated generations. Ready=1, claimed=2, complete=3.
// Only a successful claimant can access the job's private result. A late
// writer cannot touch canonical state, and its whole packet remains owned
// until its final release-store. No callback ever waits or recycles it early.
struct alignas(64) Job {
    std::atomic<unsigned> status{0};
    std::atomic<bool> cancel{false};
    Input input{};
    Output output{};
};
struct Pool {
    Frame frames[maxFrames]{};
    Job jobs[groups];
    bool free()const noexcept {
        for(auto& job:jobs){unsigned v=job.status.load(std::memory_order_acquire);if(v==1||v==2)return false;}
        return true;
    }
};
struct Team {
    std::unique_ptr<Pool[]> pools=std::make_unique<Pool[]>(3);
    std::atomic<bool> stop{false};
    std::vector<std::thread> threads;
    int polling=0,stallMs=0;
    std::atomic<unsigned> cancelled{0};
    explicit Team(int num,int poll,int stall=0):polling(poll),stallMs(stall){
        threads.reserve(num);
        for(int i=0;i<num;++i)threads.emplace_back([this,i]{
            int claims=0;
            while(!stop.load(std::memory_order_relaxed)){
                bool did=false;
                for(int k=0;k<3&&!did;++k)for(int n=0;n<groups;++n){
                    auto& job=pools[k].jobs[(n+i)%groups];unsigned ready=1;
                    if(job.status.load(std::memory_order_relaxed)==1&&job.status.compare_exchange_strong(ready,2,std::memory_order_acq_rel)){
                        if(stallMs&&++claims%4==0)std::this_thread::sleep_for(std::chrono::milliseconds(stallMs));
                        bool complete;{allocation_audit::Scope scope(2);complete=render(job.input,job.output,&job.cancel);}
                        if(!complete)cancelled.fetch_add(1,std::memory_order_relaxed);
                        job.status.store(complete?3:4,std::memory_order_release);
                        did=true;break;
                    }
                }
                if(!did){if(polling)std::this_thread::sleep_for(std::chrono::microseconds(polling));else std::this_thread::yield();}
            }
        });
    }
    ~Team(){stop.store(true,std::memory_order_relaxed);for(auto& t:threads)t.join();}
};
struct Trial {
    std::vector<float> pcm;
    std::array<Voice,notes> state{};
    std::vector<double> full,all;
    int submitted=0,onTime=0,duplicate=0,busy=0,cancelled=0;
    double cpuMs=0,threadMs=0;
};
double cpu(clockid_t clock){
    timespec t{};clock_gettime(clock,&t);return t.tv_sec*1e3+t.tv_nsec*1e-6;
}
Trial run(const Context& c,int block,int workers,int polling,int stall=0,bool resetTest=false){
    Trial r{};const auto& f=c.f;r.pcm.resize(f.N*2);
    r.full.reserve(f.N/(4*block)+1);r.all.reserve(f.N/(4*block)+1);
    for(int j=0;j<notes;++j){
        r.state[j].phase.p[0]=f.initial[j].phase[0];r.state[j].phase.p[1]=f.initial[j].phase[1];
        r.state[j].state.noise+=j*9171;
    }
    Team team(workers,polling,stall);
    auto outputs=std::make_unique<Output[]>(groups);
    auto localFrames=std::make_unique<Frame[]>(maxFrames);
    Input in{};
    int bsize=4*block;
    double cp0=cpu(CLOCK_PROCESS_CPUTIME_ID),th0=cpu(CLOCK_THREAD_CPUTIME_ID);
    for(int start=0;start<f.N;start+=bsize){
        auto t0=std::chrono::steady_clock::now();
        allocation_audit::Scope scope(1);
        int count=std::min(bsize,f.N-start);
        // Artificial generation reset/steal test, intentionally not part of
        // the audio benchmark or a click-quality fixture.
        if(resetTest&&(start/bsize)%7==3){
            int j=(start/bsize/7)%notes;
            auto& v=r.state[j];auto gen=v.generation+1;v=Voice{};v.generation=gen;
            for(int o=0;o<2;++o)for(int k=0;k<16;++k)v.phase.p[o][k]=std::fmod(f.initial[j].phase[o][k]+.137*gen,1.);
            v.state.noise=194372+j*9171+gen;
        }
        Pool* pool=nullptr;
        if(workers)for(int a=0;a<3;++a)if(team.pools[a].free()){pool=&team.pools[a];break;}
        Frame* frames=pool?pool->frames:localFrames.get();
        if(workers&&!pool)++r.busy;
        for(int k=0;k<count;++k){
            const int n=start+k;const auto& p=f.controls[n];auto& x=frames[k];x.c=&p;
            x.scan=f.motion?float(.5+.45*std::sin(n*2*::pi*.33/f.rate)):.35f;
            x.fc=float(std::atan(p.g)*f.rate/::pi);
            x.alpha=1.f-std::exp(float(-2*::pi*x.fc/f.rate));
            x.filter.prepare(p.g,1.4142f-p.resonance*1.34f);x.second.prepare(p.g,1.4142f);
        }
        auto setup=[&](Input& dest,int g){
            dest.ctx=&c;dest.first=g*group;dest.start=start;dest.count=count;dest.frames=frames;
            for(int k=0;k<group;++k)dest.states[k]=r.state[g*group+k];
        };
        if(pool){
            // Fill all immutable input packets before publishing work.
            for(int g=0;g<groups;++g){setup(pool->jobs[g].input,g);pool->jobs[g].cancel.store(false,std::memory_order_relaxed);}
            for(int g=0;g<groups;++g)pool->jobs[g].status.store(1,std::memory_order_release);
            r.submitted+=groups;
            // Caller participates in the same bounded work queue. Never waits.
            bool own[groups]{};
            for(int g=0;g<groups;++g){
                auto& job=pool->jobs[g];unsigned ready=1;
                if(job.status.load(std::memory_order_relaxed)==1&&job.status.compare_exchange_strong(ready,2,std::memory_order_acq_rel)){
                    render(job.input,outputs[g]);own[g]=true;
                    // The worker cannot claim this task after the release-store.
                    job.status.store(3,std::memory_order_release);
                }
            }
            // If worker is still running when its ordered results are needed,
            // compute the exact duplicate from the immutable job input.
            for(int g=0;g<groups;++g)if(!own[g]){
                auto& job=pool->jobs[g];
                if(job.status.load(std::memory_order_acquire)==3){
                    for(int k=0;k<group;++k){outputs[g].states[k]=job.output.states[k];std::copy_n(&job.output.pcm[k][0][0],count*2,&outputs[g].pcm[k][0][0]);}
                    ++r.onTime;
                }else{
                    // Worker only reads this input and writes its own output.
                    job.cancel.store(true,std::memory_order_relaxed);
                    render(job.input,outputs[g]);++r.duplicate;
                }
            }
        }else for(int g=0;g<groups;++g){setup(in,g);render(in,outputs[g]);}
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
    r.cpuMs=cpu(CLOCK_PROCESS_CPUTIME_ID)-cp0;r.threadMs=cpu(CLOCK_THREAD_CPUTIME_ID)-th0;r.cancelled=team.cancelled.load(std::memory_order_relaxed);
    return r;
}
void summary(const std::vector<double>& v,double deadline){
    auto a=v;std::sort(a.begin(),a.end());
    auto q=[&](double p){return a[std::min(a.size()-1,size_t(p*a.size()))];};
    std::cout<<a.size()<<','<<std::accumulate(a.begin(),a.end(),0.)/a.size()<<','<<q(.5)<<','<<q(.95)<<','<<q(.99)<<','<<q(.999)<<','<<a.back()<<','<<std::count_if(a.begin(),a.end(),[&](double x){return x>deadline;});
}
}
int main(int argc,char** argv){
    static_assert(std::atomic<unsigned>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
    const bool stress=argc>1;
    Tables tables;
    std::cout<<"rate,block,motion,filter,a,b,pass,workers,poll_us,deadline,full_count,mean,p50,p95,p99,p999,max,misses,submitted,ready,duplicate,busy,process_cpu_ms,caller_cpu_ms,cancelled_before_end,exact,prior_exact,stress,caller_new,caller_delete,worker_new,worker_delete\n";
    for(int rate:{44100,48000,96000})for(int block:{128,256})for(int variant:{0,1}){
        if(stress&&(rate!=48000||block!=128))continue;
        Fixture f(rate,variant?4:0,variant?2:0,0,1800.,.65);
        par::Context c(f,tables,variant?30:0,7,.045f);
        auto banks=std::make_unique<BankArray>();
        for(int j=0;j<notes;++j)for(int o=0;o<2;++o)(*banks)[j][o].base=c.base[j];
        auto prior=stage(f,tables,*banks,c.waves[0],c.waves[1],0,.045f,.25f);
        par::Trial ref;
        int workerCounts[]{0,3,5,7,7,5,3,0};
        for(int pass=0;pass<8;++pass){
            if(stress&&pass>=4)break;
            int workers=workerCounts[pass];
            for(auto& x:allocation_audit::news)x.store(0);
            for(auto& x:allocation_audit::deletes)x.store(0);
            auto r=par::run(c,block,workers,20,stress?20:0,stress);
            if(pass==0)ref=r;
            bool ok=std::memcmp(ref.pcm.data(),r.pcm.data(),r.pcm.size()*4)==0;
            bool priorOk=std::memcmp(prior.pcm.data(),r.pcm.data(),r.pcm.size()*4)==0;
            for(int j=0;j<notes;++j){
                ok=ok&&par::same(ref.state[j],r.state[j]);
                par::Voice pv{};pv.phase=prior.finalPhase[j];pv.state=prior.state[j];priorOk=priorOk&&par::same(pv,r.state[j]);
            }
            if(stress)priorOk=true; // deliberately different note-generation input
            std::cout<<rate<<','<<block<<','<<f.motion<<','<<f.mode<<','<<c.waves[0]<<','<<c.waves[1]<<','<<pass<<','<<workers<<','<<20<<','<<block*1000./rate<<',';
            par::summary(r.full,block*1000./rate);
            std::cout<<','<<r.submitted<<','<<r.onTime<<','<<r.duplicate<<','<<r.busy<<','<<r.cpuMs<<','<<r.threadMs<<','<<r.cancelled<<','<<ok<<','<<(stress?-1:int(priorOk))<<','<<stress<<','<<allocation_audit::news[1]<<','<<allocation_audit::deletes[1]<<','<<allocation_audit::news[2]<<','<<allocation_audit::deletes[2]<<std::endl;
            if(!ok||!priorOk||allocation_audit::news[1]||allocation_audit::deletes[1]||allocation_audit::news[2]||allocation_audit::deletes[2])return 3;
        }
    }
}

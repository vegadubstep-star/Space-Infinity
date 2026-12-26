#if !defined(CORE_ORIGINAL_LIBM_ONLY) || !defined(CORE_GIN_BOUNDED)
#error Exact original-libm reference and explicitly bounded candidate both required.
#endif
#include "PackedEngine.h"
#include "CoreTiming.h"
#include "CombinedEngine.h"
#include "GroupMajorEngine.h"
#include "HotControlEngine.h"
#include "ResidentEngine.h"
#include "GinCoreEngine.h"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <memory>
#include <new>
#include <numeric>
#include <cstdint>
#include <fstream>
#include <bit>
#ifdef _WIN32
#include <malloc.h>
#endif
namespace alloc {
thread_local bool watch=false;
thread_local uint64_t allocs=0,deletes=0;
void* plain(size_t n){if(watch)++allocs;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* align(size_t n,size_t a){if(watch)++allocs;
#ifdef _WIN32
 if(auto* p=_aligned_malloc(n?n:1,a))return p;
#else
 void* p=nullptr;if(posix_memalign(&p,a,n?n:1)==0)return p;
#endif
 throw std::bad_alloc();}
void drop(void* p){if(p&&watch)++deletes;std::free(p);}
void dropAlign(void* p){if(p&&watch)++deletes;
#ifdef _WIN32
 _aligned_free(p);
#else
 std::free(p);
#endif
}
}
void* operator new(size_t n){return alloc::plain(n);}void* operator new[](size_t n){return alloc::plain(n);}
void* operator new(size_t n,std::align_val_t a){return alloc::align(n,size_t(a));}void* operator new[](size_t n,std::align_val_t a){return alloc::align(n,size_t(a));}
void operator delete(void* p) noexcept{alloc::drop(p);}void operator delete[](void* p) noexcept{alloc::drop(p);}
void operator delete(void* p,size_t) noexcept{alloc::drop(p);}void operator delete[](void* p,size_t) noexcept{alloc::drop(p);}
void operator delete(void* p,std::align_val_t) noexcept{alloc::dropAlign(p);}void operator delete[](void* p,std::align_val_t) noexcept{alloc::dropAlign(p);}
void operator delete(void* p,size_t,std::align_val_t) noexcept{alloc::dropAlign(p);}void operator delete[](void* p,size_t,std::align_val_t) noexcept{alloc::dropAlign(p);}
using namespace livecore;
using Clock=std::chrono::steady_clock;
struct Result {
    std::vector<float> pcm;
    std::vector<double> ms;
    std::vector<bool> full;
    std::vector<uint64_t> stateHashes;
    std::vector<double> phases;
    Counts counts;bool silent=false;uint64_t mathValues=0,mathFallbacks=0,residentBuilds=0,residentReuses=0,residentFlushes=0;double processMs=0,callerMs=0;uint64_t inputHash=1469598103934665603ULL;
    uint64_t allocations=0,deletions=0,sourceValues=0,sourceVector=0,sourceCohort=0;double maxPhase=0;
    double budget=0;
};
template<class E> uint64_t hashState(const E& engine){
    // Hash explicit numerical control and output-side state, never padding.
    uint64_t h=1469598103934665603ULL;
    auto b=[&]<class T>(T v){for(unsigned char x:std::bit_cast<std::array<unsigned char,sizeof(T)>>(v)){h^=x;h*=1099511628211ULL;}};
    auto arr=[&](const auto& a){for(auto v:a)b(v);};
    auto env=[&](const AnalogueEnvelope& e){b(e.phase);b(e.sustainRate);b(e.level);b(e.releaseLevel);b(e.decayLevel);b(e.sustainSlew);b(e.stage);b(e.cachedCurve);b(e.cachedK);b(e.cachedDenominator);b(e.recurrencePhase);b(e.recurrenceStep);b(e.recurrenceFactor);b(e.recurrenceValue);b(e.recurrenceSamples);};
    for(int j=0;j<notes;++j){
        const auto& c=engine.control[j];const auto& f=engine.finish[j];const auto& v=engine.voice[j];
        b(c.active);b(c.released);b(c.id);b(c.generation);b(c.midi);b(c.onsetRemaining);b(c.velocity);b(c.env);b(c.smoothFc);b(c.timing);arr(c.lastTimes);b(c.frequency);b(c.lfoPhase);b(c.baseRate);b(c.baseLod);
        b(c.tail.active);b(c.tail.start);b(c.tail.curve);b(c.tail.remaining);b(c.tail.step);b(c.tail.update);
        env(c.amp);env(c.filter);
        b(c.cutoffRatio.exponent);b(c.cutoffRatio.ratio);
        b(c.coeff.previousFrequency);b(c.coeff.onePole);b(c.coeff.previousRate);b(c.coeff.g);b(c.coeff.acidG);b(c.coeff.previousMode);b(c.coeff.previousStereo);b(c.coeff.previousContinuous);b(c.coeff.anchorFrequency);b(c.coeff.anchorG);b(c.coeff.anchorOnePole);b(c.coeff.anchorAcidG);b(c.coeff.anglePerHz);
        b(f.remaining);b(f.length);b(f.lastL);b(f.lastR);b(f.tailL);b(f.tailR);
        for(auto& p:v.phase.p)arr(p);
        b(v.state.noise);b(v.state.sub);b(v.state.subPhase);
        arr(v.state.pole);
        for(int ch=0;ch<2;++ch){arr(v.state.svf[ch]);arr(v.state.cascade[ch]);}
        for(const auto& t:v.state.sig.tone){arr(t.low);arr(t.body);arr(t.air);b(t.profile.lower);b(t.profile.upper);b(t.profile.air);b(t.profile.bodyGain);b(t.profile.bassGain);b(t.profile.airLoss);b(t.profile.previousFrequency);b(t.profile.previousPole);}
        arr(v.state.sig.filterBass);arr(v.state.sig.pre.dc);arr(v.state.sig.post.dc);
        for(const auto* p:{&v.state.colour,&v.voltage}){arr(p->memory);arr(p->input);arr(p->output);}
        arr(v.post.bass);arr(v.post.mud);arr(v.post.air);arr(v.post.dcIn);arr(v.post.dcOut);arr(v.post.postDc);b(v.post.rate);b(v.post.low);b(v.post.mid);b(v.post.high);b(v.post.dc);
    }
    b(engine.age);b(engine.count.noteAges);b(engine.count.fullAges);b(engine.count.releasedAges);b(engine.count.retired);b(engine.count.retireFadeAges);b(engine.count.rejected);b(engine.count.noteOns);b(engine.count.noteOffs);
    return h;
}
struct Scenario {
    int host,block,filter,shape,motion,length;
    std::vector<Event> events;
    Scenario(int host,int block,int filter,int shape,int motion):host(host),block(block),filter(filter),shape(shape),motion(motion){
        length=((int(host*2.15)+255)/256)*256;
        // Three chords, 8 notes each, sample offsets deliberately not aligned
        // with callback or internal slice. Offsets 2 and 4 notes staged.
        int note[8]{48,55,60,64,67,72,76,79};
        for(int g=0;g<3;++g){
            const int start=int(host*(.03+.13*g))+3;
            for(int i=0;i<8;++i){const uint32_t id=1+g*8+i;
                events.push_back({start+(i<2?0:i<4?7:19),id,note[i]+g*2,.72f+.03f*i,true});
                events.push_back({int(host*(.17+.13*g))+11+(i%3),id,0,0,false});
            }
        }
        // Later independently staggered note on/off; all old tails have
        // reached the original threshold and 3ms fade, no forced eviction.
        for(int i=0;i<8;++i){events.push_back({int(host*1.64)+i*13,uint32_t(40+i),note[i]+5,.8f,true});
            events.push_back({int(host*1.76)+i*7,uint32_t(40+i),0,0,false});}
        std::stable_sort(events.begin(),events.end(),[](auto a,auto b){return a.offset<b.offset;});
    }
    Params param(uint64_t at)const {
        Params p;
        const double t=double(at)/host;
        p.release=1.05f;
        // The final independently triggered cohort has short release to
        // permit testing fully silent drain in the same fixture.
        if(t>1.61)p.release=.21f;
        p.attack=.065f;p.decay=.18f;p.sustain=.82f;
        if(motion){
            p.scan=float(.5+.46*std::sin(2*pi*5.3*t));
            p.pitchMotion=float(.20+.19*std::sin(2*pi*17*t));
            p.cutoff=float(6500+2300*std::sin(2*pi*1.11*t));
            p.cutoffMotion=.28f;p.panMotion=.30f;p.ampMotion=.07f;
            p.attack=float(.065+.025*std::sin(2*pi*.77*t));
            p.ginDetune=float(.85+.70*std::sin(2*pi*31*t));
            p.ginSpread=float(.80+.16*std::sin(2*pi*2.1*t));
        }
        return p;
    }
};
template<class E> Result runEngine(const Tables& t,const Scenario& s,bool vector,int tile,const gingraft::TableBank& bank,int taps,int sourceMode=2,bool bounded=false){
    Result r;auto engine=std::make_unique<E>(t,s.host,s.filter,s.shape,7,vector,tile,bank,taps,sourceMode,bounded);
    r.pcm.resize(size_t(s.length)*8);
    r.ms.reserve((s.length+s.block-1)/s.block);r.full.reserve(r.ms.capacity());r.stateHashes.reserve(r.ms.capacity());
    std::vector<Params> params(s.block);std::array<Event,80> events{};size_t ei=0;
    alloc::allocs=alloc::deletes=0;r.budget=1000.*s.block/s.host;
    const CpuTimes cpuStart=coreCpuTimes();
    auto hash=[&]<class V>(V v){for(auto x:std::bit_cast<std::array<unsigned char,sizeof(V)>>(v)){r.inputHash^=x;r.inputHash*=1099511628211ULL;}};
    for(int offset=0;offset<s.length;offset+=s.block){
        int n=std::min(s.block,s.length-offset),count=0;
        for(int k=0;k<n;++k)params[k]=s.param(offset+k);
        while(ei<s.events.size()&&s.events[ei].offset<offset+n){auto e=s.events[ei++];e.offset-=offset;events[count++]=e;}
        int nextEvent=0;
        for(int k=0;k<n;++k){
            while(nextEvent<count&&events[nextEvent].offset==k){const auto& e=events[nextEvent++];hash(e.offset+offset);hash(e.id);hash(e.midi);hash(e.velocity);hash(e.on);}
            const auto& p=params[k];for(float v:{p.attack,p.decay,p.sustain,p.release,p.cutoff,p.filterAmount,p.filterA,p.filterD,p.filterS,p.filterR,p.scan,p.pitchMotion,p.cutoffMotion,p.ampMotion,p.panMotion,p.ginDetune,p.ginSpread})hash(v);
        }
        assert(nextEvent==count);
        auto full=engine->count.fullAges;
        const auto start=Clock::now();alloc::watch=true;
        const bool ok=engine->process({params.data(),size_t(n)},{events.data(),size_t(count)},{r.pcm.data()+size_t(offset)*8,size_t(n)*8});
        alloc::watch=false;const auto end=Clock::now();
        if(!ok)std::abort();
        r.ms.push_back(std::chrono::duration<double,std::milli>(end-start).count());r.full.push_back(engine->count.fullAges-full==uint64_t(n)*4&&count==0&&n==s.block);
        r.stateHashes.push_back(hashState(*engine));
        for(int j=0;j<notes;++j)for(int o=0;o<2;++o)for(int t=0;t<taps;++t){const double v=engine->voice[j].phase.p[o][t];if(!std::isfinite(v)||v<0||v>=1)std::abort();r.phases.push_back(v);}
    }
    const CpuTimes cpuEnd=coreCpuTimes();
    r.processMs=cpuEnd.processMs-cpuStart.processMs;r.callerMs=cpuEnd.callerMs-cpuStart.callerMs;
    if(cpuStart.processMs<0||cpuStart.callerMs<0||cpuEnd.processMs<0||cpuEnd.callerMs<0)std::abort();
    r.allocations=alloc::allocs;r.deletions=alloc::deletes;
    r.counts=engine->count;r.silent=true;
    r.sourceValues=engine->sourceValues;r.sourceVector=engine->sourceVectorValues;r.sourceCohort=engine->sourceCohortValues;
    if constexpr(requires{engine->mathValues;}){r.mathValues=engine->mathValues;r.mathFallbacks=engine->mathFallbacks;}
    if constexpr(requires{engine->residentBuilds;}){r.residentBuilds=engine->residentBuilds;r.residentReuses=engine->residentReuses;r.residentFlushes=engine->residentFlushes;}
    for(int j=0;j<notes;++j){r.silent&=!engine->control[j].active&&engine->finish[j].remaining==0;for(int o=0;o<2;++o)for(int t=0;t<taps;++t)if(!std::isfinite(engine->voice[j].phase.p[o][t])||engine->voice[j].phase.p[o][t]<0||engine->voice[j].phase.p[o][t]>=1)std::abort();}
    for(size_t i=r.pcm.size()-std::min(r.pcm.size(),size_t(256));i<r.pcm.size();++i)r.silent&=r.pcm[i]==0;
    return r;
}
struct Stats{double mean=0,p50=0,p95=0,p99=0,p999=0,max=0;size_t count=0,miss=0;};
Stats stats(std::vector<double> v,double budget){
    Stats s;s.count=v.size();if(v.empty())return s;
    s.mean=std::accumulate(v.begin(),v.end(),0.)/v.size();
    for(auto x:v)s.miss+=x>budget;std::sort(v.begin(),v.end());s.max=v.back();
    auto p=[&](double q){return v[std::min(size_t(std::ceil(v.size()*q))-1,v.size()-1)];};
    s.p50=p(.5);s.p95=p(.95);s.p99=p(.99);s.p999=p(.999);return s;
}

int main(int argc,char**argv){
    auto t=std::make_unique<Tables>();
    const int selected=argc>1?std::atoi(argv[1]):-1;
    const int requestedTaps=argc>2?std::atoi(argv[2]):0;
    if(requestedTaps!=0&&requestedTaps!=1&&requestedTaps!=8)return 2;
    std::ofstream traces("gin-traces.csv");
    traces<<"case,taps,pass,mode,callback,full,ms,budget\n";
    std::cout<<"case,rate,block,filter,motion,taps,pass,mode,callbacks,misses,mean,p50,p95,p99,p999,max,full_callbacks,full_misses,full_mean,full_p999,full_max,budget,pcm_exact,state_exact,components,note_ages,vector_ages,scalar_ages,full_ages,peak,peak_released,ons,offs,retired,rejected,fade_ages,new,delete,final_silent,source_values,source_vector,source_cohort,vector_math_values,vector_math_fallbacks,process_cpu_ms,caller_cpu_ms,input_hash,pcm_hash,state_hash,correlation,rms,mono_rms,peak_abs,max_step,ref_relative_db,ref_max_abs,ref_step_error,ref_phase_error,ref_rms_delta_db,ref_mono_delta_db,ref_corr_delta\n";
    int which=0;
    for(int host:{44100,48000,96000}){
        if(selected>=0&&selected/4!=(host==44100?0:host==48000?1:2)){which+=4;continue;}
        auto bank=std::make_unique<gingraft::TableBank>(host*4);
        for(int block:{128,256})for(int filter:{0,4}){
            int cas=which++;if(selected>=0&&cas!=selected)continue;
            Scenario s(host,block,filter,filter==4?30:0,block==128?1:0);
            for(int taps:{1,8}){
                if(requestedTaps&&taps!=requestedTaps)continue;
                Result ref,approx;
                const int sequence[]{1,4,5,5,4,1};
                for(int pass=0;pass<6;++pass){
                    int mode=sequence[pass];
                    auto r=runEngine<ginlive::Engine>(*t,s,true,64,*bank,taps,mode>=4?4:1,mode==5);
                    bool pcm=true,state=true;
                    if(pass==0)ref=r;
                    if(pass==2)approx=r;
                    const auto& exactRef=mode==5?approx:ref;
                    pcm=exactRef.pcm==r.pcm;state=exactRef.stateHashes==r.stateHashes&&exactRef.inputHash==r.inputHash;
                    double errSq=0,refSq=0,maxAbs=0,maxStep=0,phaseErr=0,prevErr[2]{},refMono=0,refLL=0,refRR=0,refLR=0;
                    for(size_t i=0;i<r.pcm.size();++i){double d=double(r.pcm[i])-ref.pcm[i];errSq+=d*d;refSq+=double(ref.pcm[i])*ref.pcm[i];maxAbs=std::max(maxAbs,std::abs(d));maxStep=std::max(maxStep,std::abs(d-prevErr[i%2]));prevErr[i%2]=d;}
                    for(size_t i=0;i<r.pcm.size();i+=2){double l=ref.pcm[i],q=ref.pcm[i+1];refLL+=l*l;refRR+=q*q;refLR+=l*q;refMono+=(l+q)*(l+q)*.25;}
                    for(size_t i=0;i<r.phases.size();++i){double d=std::abs(r.phases[i]-ref.phases[i]);phaseErr=std::max(phaseErr,std::min(d,1-d));}
                    const double rel=errSq==0?-999.:10*std::log10(errSq/refSq);
                    if(!pcm)for(size_t i=0;i<r.pcm.size();++i)if(std::bit_cast<uint32_t>(r.pcm[i])!=std::bit_cast<uint32_t>(ref.pcm[i])){std::cerr<<"first PCM mismatch "<<i<<" "<<r.pcm[i]<<" "<<ref.pcm[i]<<"\n";break;}
                    if(!state)for(size_t i=0;i<r.stateHashes.size();++i)if(r.stateHashes[i]!=ref.stateHashes[i]){std::cerr<<"first state mismatch callback "<<i<<"\n";break;}
                    auto c=r.counts;auto all=stats(r.ms,r.budget);
                    std::vector<double> full;
                    for(size_t i=0;i<r.ms.size();++i){if(r.full[i])full.push_back(r.ms[i]);traces<<cas<<','<<taps<<','<<pass<<','<<mode<<','<<i<<','<<r.full[i]<<','<<std::setprecision(12)<<r.ms[i]<<','<<r.budget<<'\n';}
                    auto f=stats(full,r.budget);
                    bool finite=std::all_of(r.pcm.begin(),r.pcm.end(),[](float x){return std::isfinite(x);});
                    uint64_t pcmHash=1469598103934665603ULL;
                    double ll=0,rr=0,lr=0,mono=0,peak=0,step=0,prev[2]{};
                    for(size_t i=0;i<r.pcm.size();i+=2){
                        const double l=r.pcm[i],q=r.pcm[i+1];
                        ll+=l*l;rr+=q*q;lr+=l*q;mono+=(l+q)*(l+q)*.25;
                        peak=std::max({peak,std::abs(l),std::abs(q)});
                        step=std::max({step,std::abs(l-prev[0]),std::abs(q-prev[1])});
                        prev[0]=l;prev[1]=q;
                    }
                    for(float x:r.pcm)for(auto b:std::bit_cast<std::array<unsigned char,sizeof(float)>>(x)){pcmHash^=b;pcmHash*=1099511628211ULL;}
                    if(cas==0||cas==8){
                        const auto name="gin-raw-case"+std::to_string(cas)+"-taps"+std::to_string(taps)+"-pass"+std::to_string(pass)+".f32";
                        std::ofstream raw(name,std::ios::binary);raw.write(reinterpret_cast<const char*>(r.pcm.data()),std::streamsize(r.pcm.size()*sizeof(float)));
                        if(!raw)std::abort();
                    }
                    std::cout<<cas<<','<<host<<','<<block<<','<<filter<<','<<s.motion<<','<<taps<<','<<pass<<','<<mode<<','<<all.count<<','<<all.miss<<','<<std::setprecision(10)<<all.mean<<','<<all.p50<<','<<all.p95<<','<<all.p99<<','<<all.p999<<','<<all.max<<','<<f.count<<','<<f.miss<<','<<f.mean<<','<<f.p999<<','<<f.max<<','<<r.budget<<','<<pcm<<','<<state<<','<<r.pcm.size()<<','<<c.noteAges<<','<<c.vectorAges<<','<<c.scalarAges<<','<<c.fullAges<<','<<c.peak<<','<<c.peakReleased<<','<<c.noteOns<<','<<c.noteOffs<<','<<c.retired<<','<<c.rejected<<','<<c.retireFadeAges<<','<<r.allocations<<','<<r.deletions<<','<<r.silent<<','<<r.sourceValues<<','<<r.sourceVector<<','<<r.sourceCohort<<','<<r.mathValues<<','<<r.mathFallbacks<<','<<r.processMs<<','<<r.callerMs<<','<<r.inputHash<<','<<pcmHash<<','<<r.stateHashes.back()<<','<<lr/std::sqrt(ll*rr)<<','<<std::sqrt((ll+rr)/r.pcm.size())<<','<<std::sqrt(mono/(r.pcm.size()/2))<<','<<peak<<','<<step<<','<<rel<<','<<maxAbs<<','<<maxStep<<','<<phaseErr<<','<<10*std::log10((ll+rr)/refSq)<<','<<10*std::log10(mono/refMono)<<','<<lr/std::sqrt(ll*rr)-refLR/std::sqrt(refLL*refRR)<<std::endl;
                    if(!pcm||!state||!finite||r.allocations||r.deletions||c.rejected||c.peak!=24||c.peakReleased<16||c.fullAges==0||(mode&&(!c.vectorAges||!r.sourceVector))||((mode>=4)?(r.sourceCohort!=c.vectorAges*2*taps||!r.sourceCohort):r.sourceCohort!=0)||!r.mathValues||(mode==5?r.mathFallbacks>=r.mathValues:r.mathFallbacks!=r.mathValues)||r.sourceValues!=c.noteAges*2*taps||rel>-100||maxAbs>1e-5||maxStep>1e-5||phaseErr>1e-5||!r.silent||c.retired!=32||c.noteOns!=32||c.noteOffs!=32)return 3;
                }
                Scenario re=s;re.block=s.block==128?256:128;
                auto r=runEngine<ginlive::Engine>(*t,re,true,23,*bank,taps,4,true);
                if(approx.pcm!=r.pcm||approx.stateHashes.back()!=r.stateHashes.back()||approx.inputHash!=r.inputHash){std::cerr<<"reblock mismatch "<<cas<<" taps "<<taps<<" PCM "<<(approx.pcm==r.pcm)<<" state "<<(approx.stateHashes.back()==r.stateHashes.back())<<" input "<<(ref.inputHash==r.inputHash)<<"\n";return 4;}
                std::cerr<<"case "<<cas<<" taps "<<taps<<" exact reblock PCM and explicit final state\n";
            }
        }
    }
}

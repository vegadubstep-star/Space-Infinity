from pathlib import Path
base=Path(__file__).resolve().parent
s=(base.parent/'live/native-hot-resident-test.cpp').read_text()
s=s[:s.index('int main(int argc,char**argv)')]
s=s.replace('#include "ResidentEngine.h"','#include "ResidentEngine.h"\n#include "GinCoreEngine.h"')
s=s.replace('uint64_t allocations=0,deletions=0;','uint64_t allocations=0,deletions=0,sourceValues=0,sourceVector=0;double maxPhase=0;')
s=s.replace('float(.065+.025*std::sin(2*pi*.77*t));','float(.065+.025*std::sin(2*pi*.77*t));\n            p.ginDetune=float(.85+.70*std::sin(2*pi*31*t));\n            p.ginSpread=float(.80+.16*std::sin(2*pi*2.1*t));')
s=s.replace('template<class E> Result runEngine(const Tables& t,const Scenario& s,bool vector,int tile){','template<class E> Result runEngine(const Tables& t,const Scenario& s,bool vector,int tile,const gingraft::TableBank& bank,int taps){')
s=s.replace('s.shape,7,vector,tile);','s.shape,7,vector,tile,bank,taps);')
s=s.replace('p.panMotion})hash(v);','p.panMotion,p.ginDetune,p.ginSpread})hash(v);')
# Canonical absolute sample order hashes. Callback boundaries cannot affect
# the input identity (the previous research hash grouped events by callback).
s=s.replace("for(int k=0;k<n;++k){\n            const auto& p=params[k];", "int nextEvent=0;\n        for(int k=0;k<n;++k){\n            while(nextEvent<count&&events[nextEvent].offset==k){const auto& e=events[nextEvent++];hash(e.offset+offset);hash(e.id);hash(e.midi);hash(e.velocity);hash(e.on);}\n            const auto& p=params[k];")
s=s.replace("        for(int k=0;k<count;++k){const auto& e=events[k];hash(e.offset+offset);hash(e.id);hash(e.midi);hash(e.velocity);hash(e.on);}", "        assert(nextEvent==count);")

s=s.replace('r.counts=engine->count;r.silent=true;','r.counts=engine->count;r.silent=true;\n    r.sourceValues=engine->sourceValues;r.sourceVector=engine->sourceVectorValues;')
s=s.replace('for(int j=0;j<notes;++j)r.silent&=!engine->control[j].active&&engine->finish[j].remaining==0;','for(int j=0;j<notes;++j){r.silent&=!engine->control[j].active&&engine->finish[j].remaining==0;for(int o=0;o<2;++o)for(int t=0;t<taps;++t)if(!std::isfinite(engine->voice[j].phase.p[o][t])||engine->voice[j].phase.p[o][t]<0||engine->voice[j].phase.p[o][t]>=1)std::abort();}')
s+='''
int main(int argc,char**argv){
    auto t=std::make_unique<Tables>();
    const int selected=argc>1?std::atoi(argv[1]):-1;
    const int requestedTaps=argc>2?std::atoi(argv[2]):0;
    if(requestedTaps!=0&&requestedTaps!=1&&requestedTaps!=8)return 2;
    std::ofstream traces("gin-traces.csv");
    traces<<"case,taps,pass,mode,callback,full,ms,budget\\n";
    std::cout<<"case,rate,block,filter,motion,taps,pass,mode,callbacks,misses,mean,p50,p95,p99,p999,max,full_callbacks,full_misses,full_mean,full_p999,full_max,budget,pcm_exact,state_exact,components,note_ages,vector_ages,scalar_ages,full_ages,peak,peak_released,ons,offs,retired,rejected,fade_ages,new,delete,final_silent,source_values,source_vector,process_cpu_ms,caller_cpu_ms,input_hash,pcm_hash,state_hash,correlation,rms,mono_rms,peak_abs,max_step\\n";
    int which=0;
    for(int host:{44100,48000,96000}){
        if(selected>=0&&selected/4!=(host==44100?0:host==48000?1:2)){which+=4;continue;}
        auto bank=std::make_unique<gingraft::TableBank>(host*4);
        for(int block:{128,256})for(int filter:{0,4}){
            int cas=which++;if(selected>=0&&cas!=selected)continue;
            Scenario s(host,block,filter,filter==4?30:0,block==128?1:0);
            for(int taps:{1,8}){
                if(requestedTaps&&taps!=requestedTaps)continue;
                Result ref;
                const int sequence[]{0,1,1,0};
                for(int pass=0;pass<4;++pass){
                    int mode=sequence[pass];
                    auto r=runEngine<ginlive::Engine>(*t,s,mode!=0,64,*bank,taps);
                    bool pcm=true,state=true;
                    if(pass==0){ref.pcm=r.pcm;ref.stateHashes=r.stateHashes;ref.inputHash=r.inputHash;}
                    else{pcm=ref.pcm==r.pcm;state=ref.stateHashes==r.stateHashes&&ref.inputHash==r.inputHash;}
                    if(!pcm)for(size_t i=0;i<r.pcm.size();++i)if(std::bit_cast<uint32_t>(r.pcm[i])!=std::bit_cast<uint32_t>(ref.pcm[i])){std::cerr<<"first PCM mismatch "<<i<<" "<<r.pcm[i]<<" "<<ref.pcm[i]<<"\\n";break;}
                    if(!state)for(size_t i=0;i<r.stateHashes.size();++i)if(r.stateHashes[i]!=ref.stateHashes[i]){std::cerr<<"first state mismatch callback "<<i<<"\\n";break;}
                    auto c=r.counts;auto all=stats(r.ms,r.budget);
                    std::vector<double> full;
                    for(size_t i=0;i<r.ms.size();++i){if(r.full[i])full.push_back(r.ms[i]);traces<<cas<<','<<taps<<','<<pass<<','<<mode<<','<<i<<','<<r.full[i]<<','<<std::setprecision(12)<<r.ms[i]<<','<<r.budget<<'\\n';}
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
                    std::cout<<cas<<','<<host<<','<<block<<','<<filter<<','<<s.motion<<','<<taps<<','<<pass<<','<<mode<<','<<all.count<<','<<all.miss<<','<<std::setprecision(10)<<all.mean<<','<<all.p50<<','<<all.p95<<','<<all.p99<<','<<all.p999<<','<<all.max<<','<<f.count<<','<<f.miss<<','<<f.mean<<','<<f.p999<<','<<f.max<<','<<r.budget<<','<<pcm<<','<<state<<','<<r.pcm.size()<<','<<c.noteAges<<','<<c.vectorAges<<','<<c.scalarAges<<','<<c.fullAges<<','<<c.peak<<','<<c.peakReleased<<','<<c.noteOns<<','<<c.noteOffs<<','<<c.retired<<','<<c.rejected<<','<<c.retireFadeAges<<','<<r.allocations<<','<<r.deletions<<','<<r.silent<<','<<r.sourceValues<<','<<r.sourceVector<<','<<r.processMs<<','<<r.callerMs<<','<<r.inputHash<<','<<pcmHash<<','<<r.stateHashes.back()<<','<<lr/std::sqrt(ll*rr)<<','<<std::sqrt((ll+rr)/r.pcm.size())<<','<<std::sqrt(mono/(r.pcm.size()/2))<<','<<peak<<','<<step<<std::endl;
                    if(!pcm||!state||!finite||r.allocations||r.deletions||c.rejected||c.peak!=24||c.peakReleased<16||c.fullAges==0||(mode&&(!c.vectorAges||!r.sourceVector))||(!mode&&r.sourceVector)||r.sourceValues!=c.noteAges*2*taps||!r.silent||c.retired!=32||c.noteOns!=32||c.noteOffs!=32)return 3;
                }
                Scenario re=s;re.block=s.block==128?256:128;
                auto r=runEngine<ginlive::Engine>(*t,re,true,23,*bank,taps);
                if(ref.pcm!=r.pcm||ref.stateHashes.back()!=r.stateHashes.back()||ref.inputHash!=r.inputHash){std::cerr<<"reblock mismatch "<<cas<<" taps "<<taps<<" PCM "<<(ref.pcm==r.pcm)<<" state "<<(ref.stateHashes.back()==r.stateHashes.back())<<" input "<<(ref.inputHash==r.inputHash)<<"\\n";return 4;}
                std::cerr<<"case "<<cas<<" taps "<<taps<<" exact reblock PCM and explicit final state\\n";
            }
        }
    }
}
'''
(base/'gin-core-test.cpp').write_text(s)

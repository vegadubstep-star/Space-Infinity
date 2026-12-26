#pragma once
#include "CoreCohort.h"
#include "PreparedNoteKinetics.h"
#include "MusicalTail.h"
#include "ExactExp2Cache.h"
#include "VoiceOnsetFade.h"
#include <span>
#include <limits>

namespace livecore {
// Independent dry synth core, no plug-in/state serialization, effects or host-rate
// decimation. One tap per independent oscillator, 4x internal rate always. This
// is a new research runtime, not an alternate Space Infinity preset/quality mode.
struct Params {
    float attack=.16f,decay=.42f,sustain=.83f,release=1.2f,cutoff=6800,filterAmount=.60f;
    float filterA=.09f,filterD=.35f,filterS=.52f,filterR=.65f;
    float scan=.35f,pitchMotion=0,cutoffMotion=0,ampMotion=0,panMotion=0;
    float ginDetune=.6f,ginSpread=.85f; // Only the separate Gin dry-core research uses these.
};
struct Event {int offset;uint32_t id;int midi;float velocity;bool on;};
struct Control {
    bool active=false,released=false;
    uint32_t id=0;uint64_t generation=0;
    int midi=-1,onsetRemaining=0;
    float velocity=0,env=0,smoothFc=0,timing=1;
    std::array<float,6> lastTimes{-1,-1,-1,-1,-1,-1};
    double frequency=0,lfoPhase=0,baseRate=0,baseLod=0;
    infinity::MusicalTail tail;
    AnalogueEnvelope amp,filter;
    VoiceCalibration calibration;
    infinity::ExactExp2Cache cutoffRatio;
    infinity::PreparedNoteKinetics kinetics;
    infinity::VoiceFilterCoefficients coeff;
};
struct Finish {
    int remaining=0,length=1;
    float lastL=0,lastR=0,tailL=0,tailR=0;
};
struct Counts {
    uint64_t noteAges=0,releasedAges=0,fullAges=0,vectorAges=0,scalarAges=0,
        noteOns=0,noteOffs=0,retired=0,retireFadeAges=0,rejected=0;
    int peak=0,peakReleased=0;
};
inline uint32_t rand32(uint32_t& r) noexcept{r^=r<<13;r^=r>>17;r^=r<<5;return r;}
class Engine {
public:
    CoreFormat format;
    par::Context context;
    std::array<Control,notes> control{};
    std::array<par::Voice,notes> voice{};
    std::array<Finish,notes> finish{};
    Counts count{};
    uint64_t age=0;
    const int fade;
    const int slice;
    const bool vector;
    // All storage bound to instance lifetime: no callback allocation, no shared
    // mutable scratch, no workers. Caller supplies prevalidated event list and
    // a complete host-sample parameter ramp for this callback.
    Engine(const Tables& tables,int host,int filter,int a,int b,bool simd,int tile=64)
        :format(host,filter),context(format,tables,a,b,a==30?.24f:.045f),
        fade(std::max(1,int(format.rate*.003))),slice(tile),vector(simd){
        assert(tile>0&&tile<=par::maxFrames);
        for(int i=0;i<notes;++i)control[i].calibration=VoiceCalibration::forVoice(i);
    }
    Engine(const Engine&)=delete;
    Engine& operator=(const Engine&)=delete;
    // Output is exactly 4x internal samples, interleaved L/R. Host output
    // anti-alias decimation deliberately outside this dry-engine experiment.
    // Event offsets and Params are in host samples. No event is read ahead of
    // its offset. Amplitude/filter release is never shortened for CPU.
    bool process(std::span<const Params> params,std::span<const Event> events,std::span<float> out) noexcept{
        if(params.empty()||out.size()!=params.size()*8)return false;
        int prior=-1;for(auto& e:events){if(e.offset<prior||e.offset<0||size_t(e.offset)>=params.size())return false;prior=e.offset;}
        size_t ev=0;
        int offset=0,total=int(params.size()*4);
        while(offset<total){
            while(ev<events.size()&&events[ev].offset*4==offset)apply(events[ev++]);
            const int boundary=ev<events.size()?events[ev].offset*4:total;
            const int n=std::min(slice,boundary-offset);
            if(n<=0)return false;
            render(params,offset,n,out.data()+offset*2);
            offset+=n;
        }
        return true;
    }
private:
    std::array<par::Frame,par::maxFrames> tape{};
    par::Input in{};
    par::Output result{};
    alignas(32) float mix[par::maxFrames][2]{};
    void apply(const Event& e) noexcept {
        if(!e.on){
            for(auto& c:control)if(c.active&&c.id==e.id&&!c.released){c.released=true;++count.noteOffs;return;}
            ++count.rejected;return;
        }
        // No hidden stealing. Full 24-note capacity is kept until the
        // existing original musical tail and 3ms retirement fade complete.
        if(e.velocity<=0||e.midi<0||e.midi>127){++count.rejected;return;}
        for(auto& c:control)if(c.active&&c.id==e.id){++count.rejected;return;}
        for(int i=0;i<notes;++i){auto& c=control[i];auto& f=finish[i];
            if(c.active||f.remaining>0)continue;
            auto generation=c.generation+1;auto cal=c.calibration;
            c=Control{};c.generation=generation;c.calibration=cal;c.active=true;c.id=e.id;c.midi=e.midi;
            c.velocity=e.velocity;c.frequency=440*std::exp2((e.midi-69)/12.);c.baseRate=c.frequency/format.rate;c.baseLod=std::log2(c.baseRate*1024.);c.onsetRemaining=fade;
            c.lfoPhase=.17*i;c.timing=std::exp2(c.calibration.timing*.08f);
            f=Finish{};
            auto& v=voice[i];v=par::Voice{};
            infinity::postsoa::Bank bank;bank.prepare(format.rate);
            v.post.rate=bank.rate;v.post.low=bank.low;v.post.mid=bank.mid;v.post.high=bank.high;v.post.dc=bank.dc;
            uint32_t seed=0x63c321u+e.id*9171u+uint32_t(generation)*79u;
            for(int o=0;o<2;++o)for(auto& phase:v.phase.p[o])phase=double(rand32(seed))/4294967296.;
            v.state.noise=rand32(seed)|1;v.state.subPhase=double(rand32(seed))/4294967296.;
            ++count.noteOns;return;
        }
        ++count.rejected;
    }
    // Kinetics and local amp/filter controls advance exactly once per age.
    // As in the actual source, local cutoff reads current filter envelope,
    // pitch/level work uses the prior amplitude for envelope modulation, then
    // updates current amp for audio. No downstream audio-state dependencies.
    void prepare(std::span<const Params> params,int offset,int n,std::array<bool,3>& all,std::array<bool,3>& any) noexcept {
        all.fill(true);any.fill(false);
        const double sr=format.rate;
        for(int k=0;k<n;++k){
            const auto& p=params[size_t((offset+k)/4)];auto& fr=tape[k];fr.scan=std::clamp(p.scan,0.f,1.f);
            int live=0,rels=0;
            for(int j=0;j<notes;++j){
                auto& c=control[j];auto& q=fr.local[j];q.active=false;q.retire=false;q.onset=false;
                if(!c.active){all[j/8]=false;continue;}
                // Exact model of time-changing controls at the caller's
                // provided sample; no arbitrary lower update rate.
                const std::array<float,6> times{p.attack,p.decay,p.release,p.filterA,p.filterD,p.filterR};
                if(times!=c.lastTimes){
                    const float attack=std::max(.001f,p.attack),release=std::max(.006f,p.release);
                    const float decayStep=float(1/(double(std::max(.005f,p.decay))*sr));
                    c.kinetics=infinity::PreparedNoteKinetics::make(sr,c.timing,attack,release,60.f,decayStep,0,true,60.f,p.filterA,p.filterD,p.filterR,0);
                    c.lastTimes=times;
                }
                const float fe=c.filter.nextPrepared(c.released,sr,p.filterS,.08f,-.02f,.10f,c.kinetics.filter);
                c.lfoPhase+=2*pi*3.7/sr;if(c.lfoPhase>=2*pi)c.lfoPhase-=2*pi;
                const float lfo=float(std::sin(c.lfoPhase));
                const float priorEnv=c.env;
                const float cutoffOctaves=p.filterAmount*fe+.12f*c.calibration.cutoff+p.cutoffMotion*lfo+.03f*priorEnv;
                const float fc=std::clamp(p.cutoff*c.cutoffRatio.get(cutoffOctaves),20.f,float(sr*.4));
                if(c.smoothFc<=0)c.smoothFc=fc;else c.smoothFc+=.006f*(fc-c.smoothFc);
                q.fc=c.smoothFc;c.coeff.update(q.fc,sr,format.mode,true,true);
                q.alpha=c.coeff.onePole;q.res=.18f+.10f*lfo;
                if(format.mode==4){q.filter.prepare(c.coeff.g,1.4142f-q.res*1.34f);q.second.prepare(c.coeff.g,1.4142f);}
                const double pitchSemitones=double(p.pitchMotion*lfo);
                q.rate=pitchSemitones==0?c.baseRate:c.frequency*std::exp2(pitchSemitones/12.)/sr;
                q.base=pitchSemitones==0?c.baseLod:std::log2(q.rate*1024.);
                q.gain[0]=.58f*(1+.06f*lfo);q.gain[1]=.36f*(1-.06f*lfo);
                q.width[0]=.85f;q.width[1]=.85f;q.centre=std::clamp(1.f-std::abs(p.panMotion*lfo),0.f,1.f);
                const float sustain=std::clamp(p.sustain+p.ampMotion*lfo,0.f,1.f);
                c.env=c.released?c.tail.next(c.env,c.kinetics.tailRelease[1],sr,.10f):c.amp.nextPrepared(false,sr,sustain,.08f,-.02f,.10f,c.kinetics.amp[1]);
                if(c.released&&c.env<.0003f){
                    c.active=false;q.retire=true;all[j/8]=false;++count.retired;continue;
                }
                q.env=c.env*(.65f+.35f*c.velocity);q.active=true;any[j/8]=true;
                if(c.onsetRemaining>0){q.onset=true;q.onsetGain=infinity::VoiceOnsetFade::gain(c.onsetRemaining,fade);--c.onsetRemaining;}
                ++live;rels+=c.released;++count.noteAges;count.releasedAges+=c.released;
            }
            count.peak=std::max(count.peak,live);count.peakReleased=std::max(count.peakReleased,rels);
            if(live==24&&rels>=16)++count.fullAges;
        }
    }
    void render(std::span<const Params> params,int offset,int n,float* dest) noexcept{
        std::array<bool,3> all{},any{};prepare(params,offset,n,all,any);
        for(int k=0;k<n;++k)mix[k][0]=mix[k][1]=0;
        in.ctx=&context;in.frames=tape.data();in.count=n;
        for(int group=0;group<3;++group){
            const int first=group*8;in.first=first;
            if(any[group]){
                for(int j=0;j<8;++j)in.states[j]=voice[first+j];
                if(vector&&all[group]){co::stage::render<false>(in,result);count.vectorAges+=uint64_t(n)*8;}
                else{par::render(in,result);for(int k=0;k<n;++k)for(int j=0;j<8;++j)count.scalarAges+=tape[k].local[first+j].active;}
                for(int j=0;j<8;++j)voice[first+j]=result.states[j];
            }
            // Commit in ascending note-slot order, not completion order.
            for(int j=0;j<8;++j){
                const int id=first+j;auto& f=finish[id];
                for(int k=0;k<n;++k){
                    const auto& q=tape[k].local[id];
                    if(q.active){
                        f.lastL=result.pcm[j][k][0];f.lastR=result.pcm[j][k][1];
                    }else if(q.retire){
                        f.tailL=f.lastL;f.tailR=f.lastR;f.remaining=f.length=fade;
                    }else if(f.remaining>0){
                        const float t=float(f.remaining)/f.length;
                        const float weight=.5f-.5f*std::cos(float(pi)*t);
                        f.lastL=f.tailL*weight;f.lastR=f.tailR*weight;
                        --f.remaining;++count.retireFadeAges;
                    }else continue;
                    mix[k][0]+=(f.lastL+f.lastR)*.5f;
                    mix[k][1]+=(f.lastL-f.lastR)*.5f;
                }
            }
        }
        for(int k=0;k<n;++k){dest[2*k]=mix[k][0]+mix[k][1];dest[2*k+1]=mix[k][0]-mix[k][1];}
        age+=n;
    }
};
}


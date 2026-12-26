#pragma once
#include <bit>
#include "LiveCore.h"
#include "ExactAttackKinetics.h"
#include "GroupMajorCohort.h"
#include "GinDownstreamReference.h"
#include "GinDownstream.h"
namespace ginlive {
using namespace livecore;
class Engine {
public:
    CoreFormat format;
    par::Context context;
    struct PackedControl: Control {PreparedAnalogueSvf primary,secondary;};
    std::array<PackedControl,notes> control{};
    std::array<par::Voice,notes> voice{};
    std::array<Finish,notes> finish{};
    Counts count{};uint64_t mathValues=0,mathFallbacks=0;
    uint64_t age=0;
    const int fade;
    const int slice;
    const bool vector;
    const int sourceMode;
    const bool bounded;
    const int taps;
    const gingraft::TableBank& bank;
    uint64_t sourceValues=0,sourceVectorValues=0,sourceCohortValues=0;
    // All storage bound to instance lifetime: no callback allocation, no shared
    // mutable scratch, no workers. Caller supplies prevalidated event list and
    // a complete host-sample parameter ramp for this callback.
    Engine(const Tables& tables,int host,int filter,int a,int b,bool simd,int tile,const gingraft::TableBank& sourceBank,int tapCount,int sourceMode_=1,bool bounded_=false)
        :format(host,filter),context(format,tables,a,b,a==30?.24f:.045f),
        fade(std::max(1,int(format.rate*.003))),slice(tile),vector(simd),sourceMode(sourceMode_),bounded(bounded_),taps(tapCount),bank(sourceBank){
        #ifdef CORE_GIN_BOUNDED
        // Explicit odr-use during off-callback construction, even on a
        // compiler which defers dynamic initialization of inline objects.
        if(bounded){const volatile float* ready=ginmath::table.tanh.data();const float end=ready[ginmath::size];assert(end>.99f);}
#endif
        assert(taps>=1&&taps<=gingraft::tapsMax&&bank.rate==format.rate);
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
        #ifdef CORE_GIN_BOUNDED
        ginmath::Scope scope(bounded);
#endif
        if(params.empty()||out.size()!=params.size()*8)return false;
        for(const auto& p:params)if(!std::isfinite(p.pitchMotion)||std::abs(p.pitchMotion)>1.f||
            !std::isfinite(p.ginDetune)||p.ginDetune<0||p.ginDetune>2.f||
            !std::isfinite(p.ginSpread)||p.ginSpread<0||p.ginSpread>1.f)return false;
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
    std::array<groupmajorcore::Frame,par::maxFrames> tape{};
    groupmajorcore::Input in{};
    gingraft::SourceTile source{};
    std::array<gingraft::Detune,par::maxFrames> detune{};
    gingraft::Detune lastDetune{};
    alignas(32) float leftWeight[par::maxFrames][8]{},rightWeight[par::maxFrames][8]{};
    alignas(32) float lastLeft[8]{},lastRight[8]{};
    float lastRange=-1,lastSpread=-1;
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
            c=PackedControl{};c.generation=generation;c.calibration=cal;c.active=true;c.id=e.id;c.midi=e.midi;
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
    void prepareLane(int j,const Params& p,par::Frame::Local& q) noexcept {
        const double sr=format.rate;auto& c=control[j];
        q.active=false;q.retire=false;q.onset=false;
        if(!c.active)return;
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
                const float lfo=float(
#ifdef CORE_GIN_BOUNDED
                    bounded?ginmath::sinPoly(c.lfoPhase):
#endif
                    std::sin(c.lfoPhase));
                const float priorEnv=c.env;
                const float cutoffOctaves=p.filterAmount*fe+.12f*c.calibration.cutoff+p.cutoffMotion*lfo+.03f*priorEnv;
                float ratio;
#ifdef CORE_GIN_BOUNDED
                if(bounded){
                    if(cutoffOctaves==0)ratio=1;
                    else {if(cutoffOctaves!=c.cutoffRatio.exponent){c.cutoffRatio.exponent=cutoffOctaves;c.cutoffRatio.ratio=ginmath::exp2f(cutoffOctaves);}ratio=c.cutoffRatio.ratio;}
                }else
#endif
                ratio=c.cutoffRatio.get(cutoffOctaves);
                const float fc=std::clamp(p.cutoff*ratio,20.f,float(sr*.4));
                if(c.smoothFc<=0)c.smoothFc=fc;else c.smoothFc+=.006f*(fc-c.smoothFc);
                q.fc=c.smoothFc;c.coeff.update(q.fc,sr,format.mode,true,true);
                q.alpha=c.coeff.onePole;q.res=.18f+.10f*lfo;
                if(format.mode==4){c.primary.prepare(c.coeff.g,1.4142f-q.res*1.34f);c.secondary.prepare(c.coeff.g,1.4142f);q.filter=c.primary;q.second=c.secondary;}
                const double pitchSemitones=double(p.pitchMotion*lfo);
                q.rate=pitchSemitones==0?c.baseRate:c.frequency*(
#ifdef CORE_GIN_BOUNDED
                    bounded?ginmath::pitchExp(pitchSemitones/12.):
#endif
                    std::exp2(pitchSemitones/12.))/sr;
                q.base=0;
                q.gain[0]=.58f*(1+.06f*lfo);q.gain[1]=.36f*(1-.06f*lfo);
                q.width[0]=.85f;q.width[1]=.85f;q.centre=std::clamp(1.f-std::abs(p.panMotion*lfo),0.f,1.f);
                const float sustain=std::clamp(p.sustain+p.ampMotion*lfo,0.f,1.f);
                c.env=c.released?c.tail.next(c.env,c.kinetics.tailRelease[1],sr,.10f):c.amp.nextPrepared(false,sr,sustain,.08f,-.02f,.10f,c.kinetics.amp[1]);
                if(c.released&&c.env<.0003f){
                    c.active=false;q.retire=true;++count.retired;return;
                }
                q.env=c.env*(.65f+.35f*c.velocity);q.active=true;
                if(c.onsetRemaining>0){q.onset=true;q.onsetGain=infinity::VoiceOnsetFade::gain(c.onsetRemaining,fade);--c.onsetRemaining;}
    }
    // Dependency-specific kinetics. Only attack steps depend on the attack
    // duration. Other duration changes still take the complete original path.
    void preparePrefix(Control& c,const Params& p,float& fe) noexcept {
        const double sr=format.rate;
        const std::array<float,6> times{p.attack,p.decay,p.release,p.filterA,p.filterD,p.filterR};
        if(times!=c.lastTimes){
            const float attack=std::max(.001f,p.attack);
            bool attackOnly=c.lastTimes[0]>=0;
            for(int i=1;i<6;++i)attackOnly&=times[i]==c.lastTimes[i];
            if(attackOnly){
                hotcore::updateAttack(c.kinetics,attack,c.timing,sr);
            }else{
                const float release=std::max(.006f,p.release);
                const float decayStep=float(1/(double(std::max(.005f,p.decay))*sr));
                c.kinetics=infinity::PreparedNoteKinetics::make(sr,c.timing,attack,release,60.f,decayStep,0,true,60.f,p.filterA,p.filterD,p.filterR,0);
            }
            c.lastTimes=times;
        }
        fe=c.filter.nextPrepared(c.released,sr,p.filterS,.08f,-.02f,.10f,c.kinetics.filter);
    }
    void prepareSuffix(int j,const Params& p,par::Frame::Local& q,float lfo,float ratio) noexcept {
        auto& c=control[j];const double sr=format.rate;
                const float fc=std::clamp(p.cutoff*ratio,20.f,float(sr*.4));
                if(c.smoothFc<=0)c.smoothFc=fc;else c.smoothFc+=.006f*(fc-c.smoothFc);
                q.fc=c.smoothFc;c.coeff.update(q.fc,sr,format.mode,true,true);
                q.alpha=c.coeff.onePole;q.res=.18f+.10f*lfo;
                if(format.mode==4){c.primary.prepare(c.coeff.g,1.4142f-q.res*1.34f);c.secondary.prepare(c.coeff.g,1.4142f);q.filter=c.primary;q.second=c.secondary;}
                const double pitchSemitones=double(p.pitchMotion*lfo);
                q.rate=pitchSemitones==0?c.baseRate:c.frequency*(
#ifdef CORE_GIN_BOUNDED
                    bounded?ginmath::pitchExp(pitchSemitones/12.):
#endif
                    std::exp2(pitchSemitones/12.))/sr;
                q.base=0;
                q.gain[0]=.58f*(1+.06f*lfo);q.gain[1]=.36f*(1-.06f*lfo);
                q.width[0]=.85f;q.width[1]=.85f;q.centre=std::clamp(1.f-std::abs(p.panMotion*lfo),0.f,1.f);
                const float sustain=std::clamp(p.sustain+p.ampMotion*lfo,0.f,1.f);
                c.env=c.released?c.tail.next(c.env,c.kinetics.tailRelease[1],sr,.10f):c.amp.nextPrepared(false,sr,sustain,.08f,-.02f,.10f,c.kinetics.amp[1]);
                if(c.released&&c.env<.0003f){
                    c.active=false;q.retire=true;++count.retired;return;
                }
                q.env=c.env*(.65f+.35f*c.velocity);q.active=true;
                if(c.onsetRemaining>0){q.onset=true;q.onsetGain=infinity::VoiceOnsetFade::gain(c.onsetRemaining,fade);--c.onsetRemaining;}
    }
    // Store current-age controls directly in the compact cohort tape.
    // The original per-lane envelope and phase/cache recurrence remain
    // chronological. All pure float mixing/control operations vectorised
    // across independent notes, no future output or lower control rate.
    void prepareGroupPacked(int first,const Params& p,groupmajorcore::Group& q) noexcept {
        using namespace cohort;
        alignas(32) double phases[8];
        alignas(32) float lfo[8],filterEnv[8],exponent[8],ratios[8],eval[8],priorEnv[8],cal[8],smooth[8],sustain[8];
        const double sr=format.rate;
        for(int j=0;j<8;++j){
            auto& c=control[first+j];assert(c.active);
            preparePrefix(c,p,filterEnv[j]);
            c.lfoPhase+=2*pi*3.7/sr;if(c.lfoPhase>=2*pi)c.lfoPhase-=2*pi;phases[j]=c.lfoPhase;
            priorEnv[j]=c.env;cal[j]=c.calibration.cutoff;smooth[j]=c.smoothFc;
        }
        mathFallbacks+=fastcoremath::sine8(phases,lfo);mathValues+=8;
        auto L=_mm256_load_ps(lfo);
        auto cut=add(add(add(mul(s(p.filterAmount),_mm256_load_ps(filterEnv)),mul(s(.12f),_mm256_load_ps(cal))),mul(s(p.cutoffMotion),L)),mul(s(.03f),_mm256_load_ps(priorEnv)));
        _mm256_store_ps(exponent,cut);
        bool changed=false;
        for(int j=0;j<8;++j){auto& c=control[first+j];const float v=exponent[j];
            if(v==0.f)ratios[j]=1.f;
            else if(v==c.cutoffRatio.exponent)ratios[j]=c.cutoffRatio.ratio;
            else changed=true;
        }
        if(changed){
            mathFallbacks+=fastcoremath::exp2eight(exponent,eval);mathValues+=8;
            for(int j=0;j<8;++j){auto& c=control[first+j];const float v=exponent[j];
                if(v!=0.f&&v!=c.cutoffRatio.exponent){c.cutoffRatio.exponent=v;c.cutoffRatio.ratio=ratios[j]=eval[j];}
            }
        }
        auto limit=[](V x,float lo,float hi){return _mm256_max_ps(s(lo),_mm256_min_ps(s(hi),x));};
        auto fc=limit(mul(s(p.cutoff),_mm256_load_ps(ratios)),20.f,float(sr*.4));
        auto old=_mm256_load_ps(smooth);
        auto sm=_mm256_blendv_ps(add(old,mul(s(.006f),sub(fc,old))),fc,_mm256_cmp_ps(old,s(0),_CMP_LE_OQ));
        _mm256_store_ps(q.fc.v,sm);
        _mm256_store_ps(q.res.v,add(s(.18f),mul(s(.10f),L)));
        _mm256_store_ps(q.gain[0].v,mul(s(.58f),add(s(1),mul(s(.06f),L))));
        _mm256_store_ps(q.gain[1].v,mul(s(.36f),sub(s(1),mul(s(.06f),L))));
        _mm256_store_ps(q.width[0].v,s(.85f));_mm256_store_ps(q.width[1].v,s(.85f));
        _mm256_store_ps(q.centre.v,limit(sub(s(1),_mm256_andnot_ps(s(-0.f),mul(s(p.panMotion),L))),0,1));
        _mm256_store_ps(sustain,limit(add(s(p.sustain),mul(s(p.ampMotion),L)),0,1));
        q.active=255;q.retire=q.onset=0;
#ifdef CORE_GIN_BOUNDED
        if(bounded){
            alignas(32) double frequency[8],base[8];
            for(int j=0;j<8;++j){frequency[j]=control[first+j].frequency;base[j]=control[first+j].baseRate;}
            ginmath::pitchRates(lfo,p.pitchMotion,frequency,base,sr,q.pitch.rate);
        }
#endif
        for(int j=0;j<8;++j){auto& c=control[first+j];const unsigned bit=1<<j;
            c.smoothFc=q.fc.v[j];c.coeff.update(c.smoothFc,sr,format.mode,true,true);
            q.alpha.v[j]=c.coeff.onePole;
            if(format.mode==4){c.primary.prepare(c.coeff.g,1.4142f-q.res.v[j]*1.34f);c.secondary.prepare(c.coeff.g,1.4142f);
                q.g[0].v[j]=c.primary.g;q.damping[0].v[j]=c.primary.damping;q.reciprocal[0].v[j]=c.primary.reciprocal;
                q.g[1].v[j]=c.secondary.g;q.damping[1].v[j]=c.secondary.damping;q.reciprocal[1].v[j]=c.secondary.reciprocal;}
            const double pitchSemitones=double(p.pitchMotion*lfo[j]);
            #ifdef CORE_GIN_BOUNDED
            if(!bounded)
#endif
            q.pitch.rate[j]=pitchSemitones==0?c.baseRate:c.frequency*(
#ifdef CORE_GIN_BOUNDED
                    bounded?ginmath::pitchExp(pitchSemitones/12.):
#endif
                    std::exp2(pitchSemitones/12.))/sr;
            q.pitch.base[j]=0;
            c.env=c.released?c.tail.next(c.env,c.kinetics.tailRelease[1],sr,.10f):c.amp.nextPrepared(false,sr,sustain[j],.08f,-.02f,.10f,c.kinetics.amp[1]);
            if(c.released&&c.env<.0003f){c.active=false;q.active=uint8_t(q.active&~bit);q.retire=uint8_t(q.retire|bit);++count.retired;continue;}
            q.env.v[j]=c.env*(.65f+.35f*c.velocity);q.onsetGain.v[j]=1;
            if(c.onsetRemaining>0){q.onset=uint8_t(q.onset|bit);q.onsetGain.v[j]=infinity::VoiceOnsetFade::gain(c.onsetRemaining,fade);--c.onsetRemaining;}
        }
    }
    // Independent cohort control generation and synthesis, with one reused
    // compact chronological tape. No cohort reads another cohort's state.
    // All events delimit the tile before this function. Occupancy accounting
    // is accumulated per-age then committed after ascending-slot output mix.
    void render(std::span<const Params> params,int offset,int n,float* dest) noexcept{
        uint8_t live[par::maxFrames]{},released[par::maxFrames]{};
        for(int k=0;k<n;++k)mix[k][0]=mix[k][1]=0;
        in.ctx=&context;in.packed=tape.data();in.count=n;
        for(int k=0;k<n;++k){
            const auto& p=params[size_t((offset+k)/4)];
            if(p.ginDetune!=lastRange||p.ginSpread!=lastSpread){
                lastRange=p.ginDetune;lastSpread=p.ginSpread;
                lastDetune=gingraft::Detune::make(taps,lastRange,lastSpread);
                if(bounded&&taps==8){
                    const auto pan=_mm256_loadu_ps(lastDetune.pan.data());
                    const auto norm=_mm256_set1_ps(lastDetune.gain),one=_mm256_set1_ps(1);
                    _mm256_store_ps(lastLeft,_mm256_div_ps(_mm256_sub_ps(one,pan),norm));
                    _mm256_store_ps(lastRight,_mm256_div_ps(_mm256_add_ps(one,pan),norm));
                }
            }
            detune[k]=lastDetune;
            if(bounded&&taps==8){_mm256_store_ps(leftWeight[k],_mm256_load_ps(lastLeft));_mm256_store_ps(rightWeight[k],_mm256_load_ps(lastRight));}
        }
        for(int group=0;group<3;++group){
            const int first=group*8;in.first=first;
            bool all=true,any=false;
            unsigned initialActive=0;
            for(int j=0;j<8;++j)initialActive|=unsigned(control[first+j].active)<<j;
            if(initialActive){
                for(int k=0;k<n;++k){
                    const auto& p=params[size_t((offset+k)/4)];auto& fr=tape[k];fr.scan=std::clamp(p.scan,0.f,1.f);
                    bool cohort=true;for(int j=0;j<8;++j)cohort&=control[first+j].active;
                    if(cohort)prepareGroupPacked(first,p,fr.group);
                    else for(int j=0;j<8;++j){par::Frame::Local q{};prepareLane(first+j,p,q);fr.group.set(j,q,format.mode);}
                    for(int j=0;j<8;++j){
                        if(fr.group.active&(1<<j)){any=true;++live[k];released[k]+=control[first+j].released;++count.noteAges;count.releasedAges+=control[first+j].released;}
                        else all=false;
                    }
                }
            }else{
                all=false;
                for(int k=0;k<n;++k)tape[k].group.active=tape[k].group.retire=tape[k].group.onset=0;
            }
            if(any){
                for(int j=0;j<8;++j)in.states[j]=voice[first+j];
                int midi[8];for(int j=0;j<8;++j)midi[j]=control[first+j].midi;
                source.evaluated=source.vectorEvaluated=0;
                if(vector&&all&&sourceMode==4){
                    gingraft::CohortSource stream(bank,in,midi,taps);
                    faststage::mathCalls=faststage::mathFalls=0;
                    gingraft::render(in,result,source,taps,true,&stream,detune.data(),
                                     bounded&&taps==8?leftWeight:nullptr,bounded&&taps==8?rightWeight:nullptr);
                    sourceValues+=uint64_t(n)*8*taps*2;sourceVectorValues+=uint64_t(n)*8*taps*2;sourceCohortValues+=uint64_t(n)*8*taps*2;
                    mathValues+=faststage::mathCalls;mathFallbacks+=faststage::mathFalls;
                    count.vectorAges+=uint64_t(n)*8;
                }else{
                    if(vector&&sourceMode>=2&&taps==8)source.prepareTapLanes(bank,in,detune.data(),midi,bounded?leftWeight:nullptr,bounded?rightWeight:nullptr);
                    else if(vector)source.prepare<true>(bank,in,detune.data(),midi,taps);
                    else source.prepare<false>(bank,in,detune.data(),midi,taps);
                    sourceValues+=source.evaluated;sourceVectorValues+=source.vectorEvaluated;
                    if(vector&&all){faststage::mathCalls=faststage::mathFalls=0;gingraft::render(in,result,source,taps,sourceMode>=2);mathValues+=faststage::mathCalls;mathFallbacks+=faststage::mathFalls;count.vectorAges+=uint64_t(n)*8;}
                    else{gingraft::renderReference(in,result,source,taps);for(int k=0;k<n;++k)count.scalarAges+=std::popcount(tape[k].group.active);}
                }
                for(int j=0;j<8;++j)voice[first+j]=result.states[j];
            }
            for(int j=0;j<8;++j){
                const int id=first+j;auto& f=finish[id];
                for(int k=0;k<n;++k){
                    const auto& q=tape[k].group;const int bit=1<<j;
                    if(q.active&bit){
                        f.lastL=result.pcm[j][k][0];f.lastR=result.pcm[j][k][1];
                    }else if(q.retire&bit){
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
        for(int k=0;k<n;++k){
            count.peak=std::max(count.peak,int(live[k]));count.peakReleased=std::max(count.peakReleased,int(released[k]));
            if(live[k]==24&&released[k]>=16)++count.fullAges;
            dest[2*k]=mix[k][0]+mix[k][1];dest[2*k+1]=mix[k][0]-mix[k][1];
        }
        age+=n;
    }
};
}


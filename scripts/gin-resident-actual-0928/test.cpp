#include "GinResidentControl0928.h"
#include "GinResidentBridge0928.h"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <random>
#include <limits>
#include <algorithm>
using namespace infinity;
using namespace infinity::gin0928;
using namespace infinity::gin0928::resident;
struct Lane {
    AnalogueEnvelope filter,amp;
    MusicalTail tail;
    VoiceFilterCoefficients coeff;
    AnalogueDrift drift;
    ExactExp2Cache exact;
    PreparedNoteKinetics kin;
    VoiceCalibration calibration;
    float env=0,smooth=0,velocity=.8f,sub=0;
    double life=0,noteSeconds=0,pitch=60,note=60,glide=1,start=60,exponent=1.e99,ratio=1,rateA=0,rateB=0;
};
struct Frame {
    cutoff::Inputs c;
    float fa[3]{.1f,-.1f,.11f},aa[3]{.2f,.17f,-.15f};
    float sustain=.62f,filterS=.48f;
    float motion,static25,motion25,pitchOffset[8],motionLanes[8],motion25Lanes[8],sustainLanes[8],filterSLanes[8];
    DriftControls drift;
    std::array<float,2> board;
    double sr,glideSeconds=.05,glideStep,tuneA=1,tuneB=1.003,concert=440.,bend=1.;
    float slew=.0001f,signature=.72f;
    int interval=127,mode=0;
    unsigned released=0,hasSub=0;
    bool stereo=true,cont=true;
};
static void prepare(Lane&v,double sr,int i,int change=0){
    const float timing=std::exp2(v.calibration.timing*.1f);
    const float a=.0075f+.021f*(i%3)+.00008f*change,release=.11f+.012f*(i%5);
    const float d=.05f+.06f*(i%4);
    v.kin=PreparedNoteKinetics::make(sr,timing,a,release,12.f,float(1/(d*sr)),i%3==0?.014f:0,true,12,.015f+.004f*i,.12f,.2f,.01f);
}
static void init(Lane&v,double sr,int n,int generation){
    v={};v.calibration=VoiceCalibration::forVoice(n);v.drift.reset(997u+n+1031u*generation);
    v.note=double(39+n*2);v.pitch=v.start=v.note-2.5;v.glide=0;
    v.velocity=.57f+.019f*n;v.life=.31*(n%5);prepare(v,sr,n);
}
static void importLane(Core8&b,const Lane&v,int i){
    b.filter.put(i,v.filter);b.amp.put(i,v.amp);b.tail.put(i,v.tail);b.coeff.put(i,v.coeff);b.exactCutoff[i]=v.exact;
    b.filter.setTimes(i,v.kin.filter);b.amp.setTimes(i,v.kin.amp[0]);b.tailSeconds[0][i]=v.kin.tailRelease[0];b.tailSeconds[1][i]=v.kin.tailRelease[1];
    b.env[i]=v.env;b.smooth[i]=v.smooth;b.cal[i]=v.calibration.cutoff;b.velocity[i]=v.velocity;b.life[i]=v.life;b.noteSeconds[i]=v.noteSeconds;
    b.pitch[i]=v.pitch;b.note[i]=v.note;b.glide[i]=v.glide;b.glideStart[i]=v.start;b.cachedExponent[i]=v.exponent;b.cachedPitch[i]=v.ratio;b.rateA[i]=v.rateA;b.rateB[i]=v.rateB;
    b.drift[i]=v.drift;b.tuneA[i]=v.calibration.tuneA;b.tuneB[i]=v.calibration.tuneB;b.sub[i]=v.sub;
}
static void exportLane(const Core8&b,Lane&v,int i){
    v.filter=b.filter.get(i);v.amp=b.amp.get(i);v.tail=b.tail.get(i);v.coeff=b.coeff.get(i);v.exact=b.exactCutoff[i];v.env=b.env[i];v.smooth=b.smooth[i];v.life=b.life[i];v.noteSeconds=b.noteSeconds[i];
    v.pitch=b.pitch[i];v.glide=b.glide[i];v.exponent=b.cachedExponent[i];v.ratio=b.cachedPitch[i];v.drift=b.drift[i];v.rateA=b.rateA[i];v.rateB=b.rateB[i];v.sub=b.sub[i];
}
static void scalar(Lane&v,const Frame&f,int i,bool bounded){
    bool rel=(f.released>>i)&1u,sub=(f.hasSub>>i)&1u;
    float e=v.filter.nextPrepared(rel,f.sr,f.filterSLanes[i],f.fa[0],f.fa[1],f.fa[2],v.kin.filter);
    v.life+=1.7/f.sr;if(v.life>6.283185307179586476925286766559)v.life-=6.283185307179586476925286766559;
    const auto&c=f.c;
    const float key=filterKeyOctaves(v.pitch,c.keyTrack);
    if(bounded){
        cutoff::Lane a{v.life,v.calibration.cutoff,f.motionLanes[i],e,v.velocity,key,v.smooth};
        v.smooth=cutoff::scalar(c,a).smooth;
    }else{
        float oct=(c.soundLife==0?0.f:c.soundLife*.07f*float(std::sin(v.life+v.calibration.cutoff*3)+v.calibration.cutoff))+f.motionLanes[i]*2+e*c.filterAmount+(v.velocity-c.velocityCentre)*c.filterVelocity+(c.upgraded?v.calibration.cutoff*c.character*.09f:0)+v.calibration.cutoff*c.spread*c.spreadScale;
        if(c.keyTrack>0)oct+=key;
        const float target=std::clamp(c.fc*v.exact.get(oct),20.f,c.upper);
        if(v.smooth<=0)v.smooth=target;else v.smooth+=c.smoothing*(target-v.smooth);
    }
    v.coeff.update(v.smooth,f.sr,f.mode,f.stereo,f.cont);
    v.noteSeconds+=1/f.sr;
    v.env=rel?v.tail.next(v.env,v.kin.tailRelease[sub],f.sr,f.aa[2]):v.amp.nextPrepared(false,f.sr,f.sustainLanes[i],f.aa[0],f.aa[1],f.aa[2],v.kin.amp[sub]);
    if(f.glideSeconds<=0||v.glide>=1){v.pitch=v.note;v.glide=1;}
    else{v.glide=std::min(1.,v.glide+f.glideStep);const double t=v.glide;v.pitch=v.start+(v.note-v.start)*(t*t*(3-2*t));}
    const auto dr=v.drift.next(f.slew,f.interval);
    const auto drRatio=f.drift.ratios(dr,f.board,v.calibration,f.signature,f.drift.signatureOnly());
    const auto exp=(v.pitch+f.pitchOffset[i]+4*(f.static25+f.motion25Lanes[i])-69.)/12.;
    if(exp!=v.exponent){v.exponent=exp;v.ratio=std::pow(2.0,exp);}
    const double freq=f.concert*f.bend*v.ratio;
    v.rateA=freq*f.tuneA*drRatio[0]/f.sr;v.rateB=freq*f.tuneB*drRatio[1]/f.sr;
    const float subTarget=sub?.24f:0.f;v.sub+=.0025f*(subTarget-v.sub);if(subTarget==0&&v.sub<1.e-6f)v.sub=0;
}
static void packed(Core8&b,const Frame&f){
    b.filter.step(255u,f.released,f.sr,f.filterS,f.fa,f.filterSLanes);
    b.cutoff(f.c,f.sr,f.motion,f.motionLanes);
    b.coeff.step(b.smooth,f.sr,f.mode,f.stereo,f.cont);
    b.amp.step(255u^f.released,0,f.sr,f.sustain,f.aa,f.sustainLanes);
    for(int k=0;k<8;k+=4){ // exact mask select; preserve released VCA value
        const unsigned a=(f.released>>k)&15u;
        if(a==0)st(b.env+k,lf(b.amp.level+k));
        else if(a!=15)for(int j=k;j<k+4;j++)if(!(f.released&(1u<<j)))b.env[j]=b.amp.level[j];
    }
    if(f.released){
        for(int i=0;i<8;i++)b.seconds[i]=b.tailSeconds[(f.hasSub>>i)&1u][i];
        b.tail.step(f.released,f.sr,b.seconds,f.aa[2],b.env);
    }
    b.pitchAndDrift(f.sr,f.glideSeconds,f.glideStep,f.slew,f.interval,f.drift,f.board,f.signature,f.concert,f.bend,f.motion25,f.static25,f.pitchOffset,f.tuneA,f.tuneB,f.motion25Lanes);
    // Independent original sub-envelope smoothing and exact zero threshold.
    auto mask=_mm256_castsi256_ps(_mm256_cmpgt_epi32(_mm256_and_si256(_mm256_set1_epi32(int(f.hasSub)),_mm256_setr_epi32(1,2,4,8,16,32,64,128)),_mm256_setzero_si256()));
    auto target=_mm256_blendv_ps(_mm256_setzero_ps(),_mm256_set1_ps(.24f),mask);
    auto old=_mm256_load_ps(b.sub);
    auto n=ad(old,mu(::infinity::gin0928::resident::f(.0025f),su(target,old)));
    auto tiny=_mm256_cmp_ps(n,::infinity::gin0928::resident::f(1.e-6f),_CMP_LT_OQ);
    n=_mm256_blendv_ps(n,_mm256_setzero_ps(),_mm256_andnot_ps(mask,tiny));
    _mm256_store_ps(b.sub,n);
}
static uint64_t states=0;
template<class T> static void same(T a,T b,const char*field,int age,int lane){
    if(a==b)return;
    std::cerr<<std::setprecision(17)<<"mismatch "<<field<<" age "<<age<<" lane "<<lane<<" "<<a<<" vs "<<b<<"\n";std::abort();
}
static void compare(const Lane&a,const Lane&b,int age,int lane){
#define S(x) same(a.x,b.x,#x,age,lane)
    S(env);S(smooth);S(velocity);S(life);S(noteSeconds);S(pitch);S(glide);S(exponent);S(ratio);S(rateA);S(rateB);S(sub);
    auto chk=[&](const AnalogueEnvelope&a,const AnalogueEnvelope&b){
        S(phase);S(sustainRate);S(level);S(releaseLevel);S(decayLevel);S(sustainSlew);S(stage);S(cachedCurve);S(cachedK);S(cachedDenominator);S(recurrencePhase);S(recurrenceStep);S(recurrenceFactor);S(recurrenceValue);S(recurrenceSamples);
    };
    chk(a.filter,b.filter);chk(a.amp,b.amp);
    S(tail.active);S(tail.start);S(tail.curve);S(tail.remaining);S(tail.step);S(tail.update);
    S(coeff.previousFrequency);S(coeff.previousRate);S(coeff.previousMode);S(coeff.previousStereo);S(coeff.previousContinuous);S(coeff.anchorFrequency);S(coeff.anchorG);S(coeff.anchorAcidG);S(coeff.anchorOnePole);S(coeff.onePole);S(coeff.g);S(coeff.acidG);S(coeff.anglePerHz);
    assert(std::memcmp(&a.exact,&b.exact,sizeof(ExactExp2Cache))==0);
    auto da=a.drift,db=b.drift;for(int i=0;i<2;i++){auto va=da.next(.001f,127),vb=db.next(.001f,127);same(va[0],vb[0],"drift a",age,lane);same(va[1],vb[1],"drift b",age,lane);}
    ++states;
#undef S
}
static Frame frame(double sr,int k,int scenario,int group){
    Frame f;f.sr=sr;f.glideStep=1/(.05*sr);f.interval=127+scenario;
    const float m=float(std::sin(k*.0009+scenario*.17));
    f.c={1200.f+850.f*m,float(sr*.4),.004f,.14f,.8f,.12f,1.f,.3f,.14f,.72f,.28f,true};
    f.motion=.21f*m;f.motion25=scenario%4==1?.07f*m:0;f.static25=.001f*(scenario%3);
    f.mode=scenario%4==0?0:scenario%4==1?4:scenario%4==2?5:6; // includes original cold non-tile route
    f.stereo=scenario%5!=2;f.cont=scenario%7!=3;
    f.sustain=.62f+.13f*m;f.filterS=.48f+.17f*m;
    f.board={.002f*m,.041f*m};f.drift={.01f,.03f,.14f,.08f,.11f,.03f,.07f,.59f,.68f,.71f,true};
    if(scenario%8==7)f.drift={};
    f.signature=scenario%9==8?0.f:.72f;
    f.slew=.0001f+.00001f*m;
    f.released=k%32768>17000?255u:0u;
    if(scenario%4==1)f.released=k%32768>14000?0xAAu:0u;
    if(scenario%4==2)f.released=k%32768>13000?15u:0u;
    if(group==2)f.released=k%32768>18000?255u:0u;
    f.hasSub=(k/314+group)%2?0xFFu:0x55u;
    if(scenario%5==4)f.fa[0]=.18f+.07f*m; // cold reanchors
    if(scenario%6==5)f.aa[0]=-.5f; // original linear special case
    if(scenario%3==0)for(int j=0;j<8;j++)f.pitchOffset[j]=0;
    else for(int j=0;j<8;j++)f.pitchOffset[j]=.03f*m*j;
    for(int j=0;j<8;j++){
        const float local=(scenario%3==0?0.f:float(std::sin(k*.00131+j*.47+group*.19)));
        f.motionLanes[j]=f.motion+.037f*local;
        f.motion25Lanes[j]=f.motion25+.012f*local;
        f.sustainLanes[j]=f.sustain+.045f*local;
        f.filterSLanes[j]=f.filterS+.045f*local;
    }
    return f;
}
static void bridgeDifferential(){
    namespace rb=infinity::gin0928::resident_bridge;
    uint64_t checked=0,tileChecks=0;
    for(double sr:{176400.,192000.,384000.})for(int scenario=0;scenario<12;++scenario){
        std::array<Lane,24> ref{},candidate{};
        for(int k=0;k<24;++k){init(ref[k],sr,k,0);candidate[k]=ref[k];}
        for(int k=0;k<16384;k+=32){
            for(int j=0;j<24;++j)if(k%4096==0){prepare(ref[j],sr,j,k/4096);candidate[j].kin=ref[j].kin;}
            for(int g=0;g<3;++g){
                rb::Workspace workspace;rb::Lane b[8];
                for(int j=0;j<8;++j){auto& v=candidate[g*8+j];auto& x=b[j];
                    x.filter=v.filter;x.amp=v.amp;x.tail=v.tail;x.coeff=v.coeff;x.drift=v.drift;x.cutoffCache=v.exact;
                    x.env=v.env;x.smooth=v.smooth;x.cal=v.calibration.cutoff;x.velocity=v.velocity;x.tuneA=v.calibration.tuneA;x.tuneB=v.calibration.tuneB;
                    x.life=v.life;x.noteSeconds=v.noteSeconds;x.pitch=v.pitch;x.note=v.note;x.glide=v.glide;x.glideStart=v.start;
                    x.exponent=v.exponent;x.pitchRatio=v.ratio;x.rateA=v.rateA;x.rateB=v.rateB;
                }
                rb::begin(workspace,b);
                for(int a=k;a<k+32;++a){
                    auto f=frame(sr,a+8192,scenario,g);f.cont=true;f.signature=.72f;f.mode=scenario%5;
                    rb::Frame q{};q.c=f.c;q.sr=sr;q.glideSeconds=f.glideSeconds;q.glideStep=f.glideStep;q.concertPitch=f.concert;
                    q.bendRatio=f.bend;q.tune1=f.tuneA;q.tune2=f.tuneB;q.drift=f.drift;q.board=f.board;q.signature=f.signature;
                    q.filterS=f.filterS;q.driftSlew=f.slew;q.driftInterval=f.interval;q.mode=f.mode;q.stereo=f.stereo;q.static25=f.static25;q.released=f.released;
                    for(int j=0;j<3;++j){q.ampCurves[j]=f.aa[j];q.filterCurves[j]=f.fa[j];}
                    for(int j=0;j<8;++j){auto& v=ref[g*8+j];bool sub=(f.hasSub>>j)&1u;
                        f.filterSLanes[j]=f.filterS;q.filterTimes[j]=v.kin.filter;q.ampTimes[j]=v.kin.amp[sub];
                        q.tailSeconds[j]=v.kin.tailRelease[sub];q.sustain[j]=f.sustainLanes[j];q.motion[j]=f.motionLanes[j];q.motion25[j]=f.motion25Lanes[j];q.pitchOffset[j]=f.pitchOffset[j];
                        scalar(v,f,j,true);
                    }
                    rb::Output out[8];rb::step(workspace,q,out);
                    for(int j=0;j<8;++j){auto& v=ref[g*8+j];const auto& o=out[j];
                        same(o.env,v.env,"bridge env",a,j);same(o.fc,v.smooth,"bridge cutoff",a,j);same(o.g,v.coeff.g,"bridge G",a,j);
                        same(o.pole,v.coeff.onePole,"bridge pole",a,j);same(o.filterEnv,v.filter.level,"bridge filter",a,j);
                        same(o.noteSeconds,v.noteSeconds,"bridge age",a,j);same(o.rateA,v.rateA,"bridge rateA",a,j);same(o.rateB,v.rateB,"bridge rateB",a,j);
                        same(o.freq,f.concert*f.bend*v.ratio,"bridge frequency",a,j);
                        same(o.ampStage,v.amp.stage,"bridge amp stage",a,j);same(o.tailActive,v.tail.active,"bridge tail active",a,j);
                        ++checked;
                    }
                }
                rb::finish(workspace,b);
                for(int j=0;j<8;++j){auto& v=candidate[g*8+j];const auto& x=b[j];const auto& r=ref[g*8+j];
                    v.filter=x.filter;v.amp=x.amp;v.tail=x.tail;v.coeff=x.coeff;v.drift=x.drift;v.exact=x.cutoffCache;
                    v.env=x.env;v.smooth=x.smooth;v.life=x.life;v.noteSeconds=x.noteSeconds;v.pitch=x.pitch;v.glide=x.glide;
                    v.exponent=x.exponent;v.ratio=x.pitchRatio;v.rateA=x.rateA;v.rateB=x.rateB;
                    v.sub=r.sub; // sub is deliberately canonical outside bridge
                    compare(r,v,k+32,j);++tileChecks;
                }
            }
        }
    }
    std::cout<<"bridge chronological outputs "<<checked<<" canonical tile flush lanes "<<tileChecks<<std::endl;
}

int main(){
    bridgeDifferential();
    states=0;
    std::cout<<std::setprecision(12);
    uint64_t ages=0,envPacked=0,envCold=0,tailPacked=0,tailCold=0,coeffPacked=0,coeffCold=0,cutPacked=0,cutCold=0;
    double maxHz=0,maxRel=0,maxPole=0,maxG=0;
    for(double sr:{176400.,192000.,384000.})for(int scenario=0;scenario<12;scenario++){
        std::array<Lane,24> a{},b{},original{};
        Core8 bank[3];
        for(int k=0;k<65536;k++){
            // Bounded tile ownership: export and re-import at every 32 ages.
            // Independent generations and current time changes on MIDI/tile
            // boundaries only. Cold route uses the scalar original boundary.
            if(k%32==0){
                if(k)for(int j=0;j<24;j++)exportLane(bank[j/8],b[j],j%8);
                if(k%32768==0)for(int j=0;j<24;j++){init(a[j],sr,j,k/32768);b[j]=original[j]=a[j];}
                if(k%4096==0)for(int j=0;j<24;j++){prepare(a[j],sr,j,k/4096);b[j].kin=original[j].kin=a[j].kin;}
                for(int j=0;j<24;j++)importLane(bank[j/8],b[j],j%8);
            }
            for(int g=0;g<3;g++){
                auto f=frame(sr,k,scenario,g);
                for(int j=0;j<8;j++){scalar(a[g*8+j],f,j,true);scalar(original[g*8+j],f,j,false);}
                packed(bank[g],f);
                for(int j=0;j<8;j++){
                    auto tmp=b[g*8+j];exportLane(bank[g],tmp,j);
                    compare(a[g*8+j],tmp,k,j);
                    const auto&ref=original[g*8+j];
                    double err=std::abs(double(ref.smooth)-tmp.smooth);
                    maxHz=std::max(maxHz,err);maxRel=std::max(maxRel,err/std::max(20.,double(ref.smooth)));
                    maxPole=std::max(maxPole,std::abs(double(ref.coeff.onePole)-tmp.coeff.onePole));maxG=std::max(maxG,std::abs(ref.coeff.g-tmp.coeff.g));
                }
                ages+=8;
            }
        }
        for(auto&b:bank){envPacked+=b.filter.packed+b.amp.packed;envCold+=b.filter.cold+b.amp.cold;tailPacked+=b.tail.packed;tailCold+=b.tail.cold;coeffPacked+=b.coeff.packed;coeffCold+=b.coeff.cold;cutPacked+=b.cutoffPacked;cutCold+=b.cutoffCold;}
    }
    std::cout<<"ages "<<ages<<" exact bounded state comparisons "<<states<<" env packed/cold "<<envPacked<<"/"<<envCold<<" tail "<<tailPacked<<"/"<<tailCold<<" coeff "<<coeffPacked<<"/"<<coeffCold<<" cutoff "<<cutPacked<<"/"<<cutCold<<" max Hz/relative "<<maxHz<<"/"<<maxRel<<" onePole "<<maxPole<<" G "<<maxG<<std::endl;
    assert(maxRel<2.e-5&&envPacked>0&&envCold>0&&tailPacked>0&&tailCold>0&&coeffPacked>0&&coeffCold>0);
    // Same chronological frames, realistic tile import/export included; no
    // comparison/printing in timed body. Source/FX not yet integrated.
    const int count=65536;std::vector<std::array<Frame,3>> frames(count);
    for(int k=0;k<count;k++)for(int g=0;g<3;g++)frames[k][g]=frame(192000.,k,0,g);
    for(int arm:{0,1,2,2,1,0,0,1,2,2,1,0}){
        std::array<Lane,24> a{};Core8 b[3];
        auto start=std::chrono::steady_clock::now();double sum=0;
        for(int k=0;k<count;k++){
            if(k%32==0){
                if(k&&arm==2)for(int j=0;j<24;j++)exportLane(b[j/8],a[j],j%8);
                if(k%32768==0)for(int j=0;j<24;j++)init(a[j],192000.,j,k/32768);
                if(k%4096==0)for(int j=0;j<24;j++)prepare(a[j],192000.,j,k/4096);
                if(arm==2)for(int j=0;j<24;j++)importLane(b[j/8],a[j],j%8);
            }
            for(int g=0;g<3;g++)if(arm==2){packed(b[g],frames[k][g]);for(int j=0;j<8;j++)sum+=b[g].env[j]+b[g].rateA[j]+b[g].smooth[j];}
            else for(int j=0;j<8;j++){auto& v=a[g*8+j];scalar(v,frames[k][g],j,arm==1);sum+=v.env+v.rateA+v.smooth;}
        }
        std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" sum "<<sum<<std::endl;
    }
}


#include "VoiceState.h"
#include "PhaseMajor25.h"
#include "PositiveSaw.h"
#include "TemporalSaw.h"
#include "GroupSaw.h"
#include "TransposeTime20.h"
#include "AdjacentTable16.h"
#include "TableTime21.h"
#include "RenderTile22.h"
#include "PositivePair23.h"
#include "FrameTile24.h"
#include "OscPost23.h"
#include "NoteFilterBank16.h"
#include "PostVoiceSoA.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include <random>
#include <algorithm>
#include <numeric>
constexpr int capacity=24;
struct Fixture{
 std::array<double,16> r[2],logs[2];
 std::array<float,16> w[2],stereo[2];
 std::array<float,2*9*512> frames[2];
 infinity::phase25::Frame packed[2][2];infinity::phase25::Pair pairs[2];infinity::phase25::CompactPair compactPairs[2];
 infinity::SignatureCoefficients sig;
 double sr;int tableMask;float frameMix;int octaves; bool fallbackStress=false;
 double maxRatio[2]{};
 Fixture(double rate,int mask=3,float morph=.37f,int octave=0):sr(rate),tableMask(mask),frameMix(morph),octaves(octave){sig.prepare(sr);infinity::UnisonSettings s;s.amount=.75f;s.range=36;
   for(int osc=0;osc<2;++osc){
    for(int i=0;i<16;++i){const auto t=infinity::EnsembleUnison::tapForSlot(i,16);r[osc][i]=infinity::EnsembleUnison::ratio(s,t,16,0,osc);logs[osc][i]=std::log2(r[osc][i]);w[osc][i]=infinity::EnsembleUnison::weight(t,16,.75f);stereo[osc][i]=infinity::EnsembleUnison::stereo(t,16,osc);maxRatio[osc]=std::max(maxRatio[osc],r[osc][i]);}
    for(int k=0;k<2;++k)for(int mip=0;mip<9;++mip)for(int i=0;i<512;++i){double val=0,phi=2*3.141592653589793*i/512.;for(int h=1;h<=std::max(1,64>>mip);++h)val+=std::sin(phi*h+osc*.17+k*.08)/(h+.1);frames[osc][(k*9+mip)*512+i]=float(val*.45);}
    for(int k=0;k<2;++k)packed[osc][k].prepare(frames[osc].data()+k*9*512);
    pairs[osc].prepare(frames[osc].data(),frames[osc].data()+9*512);compactPairs[osc].prepare(frames[osc].data(),frames[osc].data()+9*512);
   }
 }
};
using Voice=infinity::InfinityHotVoice;
using Context=infinity::tile23::PreparedPositivePair;
struct State{
 std::array<Voice,capacity> voices;
 infinity::filterbank::State filter;
 infinity::postsoa::Bank post;
 uint32_t rng=7654321; float freeMem=0,previous=0; double lfo=0;
 uint64_t retireCount=0,tailCount=0,activeFrames=0,releaseFrames=0;
};
void activate(State& s,int slot,int event,const Fixture& f){
 auto& v=s.voices[slot];const auto a=v.phaseA,b=v.phaseB;const float l=v.lastL,r=v.lastR;
 v={};s.post.resetNote(slot);for(int k=2*slot;k<2*slot+2;++k){
 s.filter.preDc[k]=s.filter.bass[k]=s.filter.onePole[k]=0.f;
 s.filter.z1[k]=s.filter.z2[k]=s.filter.z3[k]=s.filter.z4[k]=0.;
 }v.calibration=VoiceCalibration::forVoice(slot);v.active=true;v.velocity=.8f;v.note=45+f.octaves*12+(slot*3+event)%24;v.pitch=v.note;v.cachedPitchRatio=std::exp2((v.note-69.)/12.);
 v.cachedTimingRatio=.95f+.004f*slot;v.drift.reset(1+event*731);v.voicing.prepare(f.sr);v.tailL=l;v.tailR=r;v.declickLength=v.declickRemaining=int(f.sr*.0015);v.phaseA=a;v.phaseB=b;
 if(event==0||event%2==0)for(int k=0;k<128;++k){v.phaseA.lanes[k]=.5+.5*v.drift.random();v.phaseB.lanes[k]=.5+.5*v.drift.random();}
}
bool prepare(Voice& v,Context& c,const Fixture& f,int slot,int t){
 if(!v.active)return false;
 const auto sr=f.sr;
 c={};c.slot=slot;
 const float filterEnv=v.curvedFilter.next(v.released,sr,.08f*v.cachedTimingRatio,.5f*v.cachedTimingRatio,.8f,.7f*v.cachedTimingRatio);
 v.env=v.released?v.musicalTail.next(v.env,(slot%7==0?.014f:1.8f)*v.cachedTimingRatio,sr,-.15f):v.curvedAmp.next(false,sr,.12f*v.cachedTimingRatio,.3f*v.cachedTimingRatio,.82f,1.8f*v.cachedTimingRatio);
 if(v.released&&v.env<.0001f)return false;
 c.post.envelope=v.env;c.post.voiceFc=4000+4000*filterEnv;
 v.filterCoefficients.update(c.post.voiceFc,f.sr,1,true,true);
 c.post.voiceG=v.filterCoefficients.g;c.post.voiceOnePole=v.filterCoefficients.onePole;
 const auto d=v.drift.next(.00003f,8000);c.freq=440*v.cachedPitchRatio;
 c.rate[0]=c.freq*(1.+.0004*d[0])/sr;c.rate[1]=c.freq*(1.+.0004*d[1])/sr;
 for(int i=0;i<2;++i) if(f.tableMask&(1<<i)){
  c.top[i]=c.rate[i]<1./(1024.*f.maxRatio[i]);
  if(!c.top[i]){if(c.rate[i]!=v.cachedLodRate[i]){v.cachedLodRate[i]=c.rate[i];v.cachedBaseLod[i]=std::log2(std::max(1.e-30,c.rate[i]*1024));}c.lod[i]=v.cachedBaseLod[i];}
 }
 const float m=.45f+.1f*float(t%1021)/1021.f;
 auto mix=infinity::bodyMixer(m,1.f,.92f,.4f);c.stackLevel[0]=mix.a*.75f;c.stackLevel[1]=mix.b*.75f;
 if(f.fallbackStress&&(t+slot*13)%113==0)c.stackLevel[slot%2]=0.f;
 c.width[0]=.73f+.1f*float(t%499)/499.f;c.width[1]=.82f+.1f*float(t%799)/799.f;
 return true;
}
struct PanFixture {void apply(float&,float&)const noexcept{}};
void afterA(Voice& v,Context& c,const Fixture& f){
 infinity::tile23::finishA(v,c.post.raw,c.post.rawSide,c.post.bypass,c.post.bypassSide,0.f,0.f,
  .8f,c.stackLevel[0],c.width[0],c.freq,true,{16,16,96,1.f/96,.12f,.08f,.8f,1.},PanFixture{},f.sig);
}
void afterB(Voice& v,Context& c,const Fixture& f,float before,float beforeSide){
 infinity::tile23::finishB(v,c.post.raw,c.post.rawSide,c.post.bypass,c.post.bypassSide,before,beforeSide,
  .8f,c.stackLevel[1],c.width[1],c.freq,{16,16,96,1.f/96,.09f,.07f,.8f,1.},PanFixture{},f.sig);
}
template<bool direct=false> void oscillate(Voice& v,Context& c,const Fixture& f){
 for(int i=0;i<2;++i){
  const float a=c.post.raw,b=c.post.rawSide;
  if(c.stackLevel[i]==0.f){
    auto& p=i?v.phaseB.main():v.phaseA.main();
    p+=c.rate[i]*f.r[i][0];if(p<0.||p>=1.)p-=std::floor(p);
  }else if(f.tableMask&(1<<i)){
   const infinity::BuiltinFrameRead frame{f.frames[i].data(),f.frames[i].data()+9*512,f.frameMix};
   if constexpr(direct)infinity::renderDirectTable16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.logs[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],c.lod[i],c.top[i],frame,c.stackLevel[i],c.width[i],c.post.raw,c.post.rawSide);
   else infinity::renderAdjacentTable16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.logs[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],c.lod[i],c.top[i],frame,c.stackLevel[i],c.width[i],c.post.raw,c.post.rawSide);
  }else infinity::renderPositiveSaw16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],1.f,c.stackLevel[i],c.width[i],c.post.raw,c.post.rawSide);
  if(i==0)afterA(v,c,f);else afterB(v,c,f,a,b);
 }
}
using infinity::tile22::Work;
struct Global { float noise,amp,signature; };
Global capture(State& s,const Fixture& f,int t){
 s.rng^=s.rng<<13;s.rng^=s.rng>>17;s.rng^=s.rng<<5;
 const float x=float(s.rng>>8)*(2.f/16777215.f)-1.f;
 s.freeMem+=.001f*(x-s.freeMem);s.lfo+=2.1/f.sr;if(s.lfo>=1)s.lfo-=1;
 return {s.freeMem, .87f+.1f*float(t%523)/523.f,.8f};
}
void eventAt(State& s,const Fixture& f,int n,int t,bool events){
 if(events&&t%257==0){const int slot=(t/257)%n;activate(s,slot,t+1,f);}
 if(events&&t%1807==0)for(int i=0;i<n;++i)if(s.voices[i].active)s.voices[i].released=(i>=n/3&&t/1807%3!=0);
}
int nextEvent(int t,bool events){return !events?2147483647:std::min((t/257+1)*257,(t/1807+1)*1807);}
void retire(State& s,Voice& v,const Fixture& f){v.active=false;v.tailL=v.lastL;v.tailR=v.lastR;v.retireLength=v.retireRemaining=std::max(1,int(f.sr*.003));++s.retireCount;}
void tail(State& s,Voice& v){
 if(v.retireRemaining<=0)return;
 const float t=float(v.retireRemaining)/v.retireLength,fade=.5f-.5f*std::cos(float(3.14159265358979323846)*t);
 v.lastL=v.tailL*fade;v.lastR=v.tailR*fade;--v.retireRemaining;++s.tailCount;
}
void stageFilter(State& state,const Context& c,int slot,const Fixture& f,const Global& global,infinity::filterbank::Frame& frame){
 auto& v=state.voices[slot];
 // Actual C17 filter bank, no coefficient reduction or filter simplification
 // relative to this fixture's one-note reference. State cache only.
 v.svf.prepare(c.post.voiceG,1.4142f-.2f*1.34f);
 frame.mask|=1u<<slot;const int j=2*slot;
 frame.audio[j]=c.post.raw+global.noise*.01f;frame.audio[j+1]=c.post.rawSide;
 for(int k=0;k<2;++k){int i=j+k;
   frame.amount[i]=global.signature;frame.onePole[i]=c.post.voiceOnePole;frame.res[i]=.2f;frame.cutoff[i]=c.post.voiceFc;
   frame.g[i]=v.svf.g;frame.damp[i]=v.svf.damping;frame.recip[i]=v.svf.reciprocal;frame.cascadeRecip[i]=v.svfCascade.reciprocal;
 }
}
struct VcaInput {float env,bypass,bypassSide;};
void replayPacked(State& s,const Fixture& f,const Global& global,const Work* work,infinity::filterbank::Frame& filter,const VcaInput* input,float& outL,float& outR){
 infinity::postsoa::Frame post;
 uint32_t retireMask=0;
 for(int i=0;i<capacity;++i){
   auto& v=s.voices[i];
   switch(work[i]){
    case Work::sound:++s.activeFrames;if(v.released)++s.releaseFrames;break;
    case Work::retire: retire(s,v,f);retireMask|=1u<<i;break;
    case Work::tail: if(v.retireRemaining>0){tail(s,v);retireMask|=1u<<i;}break;
    default: break;
   }
 }
 if(filter.mask){
   infinity::filterbank::vector(s.filter,filter,1,f.sig);
   for(int i=0;i<capacity;++i)if(filter.mask&(1u<<i)){
     const auto& c=input[i];const auto j=2*i;
     const float m=filter.audio[j],side=filter.audio[j+1];
     const float level=c.env*.14f*global.amp;
     post.audio[j]=(m+c.bypass+side+c.bypassSide)*level;
     post.audio[j+1]=(m+c.bypass-side-c.bypassSide)*level;
     post.centreWeight[i]=1;post.mask|=1u<<i;
   }
   infinity::postsoa::vectorBank(s.post,post,infinity::postsoa::Controls(global.signature,.4f),f.sig);
 }
 float mid=0,side=0;
 for(int i=0;i<capacity;++i){
   auto& v=s.voices[i];const auto bit=1u<<i;
   if(post.mask&bit){
     const int j=i*2;float l=post.audio[j],r=post.audio[j+1];
     if(v.declickRemaining>0){const float t=1-float(v.declickRemaining--)/v.declickLength;l=l*t+v.tailL*(1-t);r=r*t+v.tailR*(1-t);}
     v.lastL=l;v.lastR=r;
   }else if(!(retireMask&bit))continue;
   mid+=(v.lastL+v.lastR)*.5f;side+=(v.lastL-v.lastR)*.5f;
 }
 // Fixture shared serial output stage deliberately depends on preceding
 // sum. Can't be advanced by frame capture; runs once per committed frame.
 const float mix=mid+side,other=mid-side;
 s.previous+=.002f*(mid-s.previous);
 outL=std::tanh(mix+.002f*s.previous);outR=std::tanh(other+.002f*s.previous);
}
template<class Access>
void replay(State& s,const Fixture& f,const Global& global,const Work* work,Access get,float& outL,float& outR){
 infinity::filterbank::Frame filter;
 VcaInput input[capacity];
 for(int i=0;i<capacity;++i)if(work[i]==Work::sound){
    const auto& c=get(i);stageFilter(s,c,i,f,global,filter);input[i]={c.post.envelope,c.post.bypass,c.post.bypassSide};
 }
 replayPacked(s,f,global,work,filter,input,outL,outR);
}
void reference(State& s,const Fixture& f,int n,int first,int len,bool events,float* l,float* r){
 for(int t=first;t<first+len;++t){
   eventAt(s,f,n,t,events);auto g=capture(s,f,t);
   Context c[capacity];Work work[capacity]{};
   for(int i=0;i<capacity;++i){
     auto& v=s.voices[i];
     if(v.retireRemaining>0){work[i]=Work::tail;continue;}
     if(!v.active)continue;
     if(!prepare(v,c[i],f,i,t)){work[i]=Work::retire;continue;}
     oscillate(v,c[i],f);work[i]=Work::sound;
   }
   replay(s,f,g,work,[&](int slot)->const Context&{return c[slot];},l[t-first],r[t-first]);
 }
}
template<bool group,bool shared=false,int mode=0>
void oscillatorTile(Voice& v,int count,const Fixture& f,Context* c){
 if constexpr(shared&&mode==0){
   std::array<infinity::tile23::PositiveStackView,2> bank{};
   for(int osc=0;osc<2;++osc)bank[osc]={f.r[osc].data(),f.logs[osc].data(),f.w[osc].data(),f.stereo[osc].data(),
      {f.frames[osc].data(),f.frames[osc].data()+9*512,f.frameMix},(f.tableMask&(1<<osc))==0};
   infinity::tile23::renderPreparedPair(v,count,bank,c,[&](size_t osc,int,Context& frame,float before,float beforeSide){
       if(osc==0)afterA(v,frame,f);else afterB(v,frame,f,before,beforeSide);
   });
   return;
 }
 if constexpr(group)if(count==8){
   float mid[8]{},side[8]{},before[8],beforeSide[8],gain[8],width[8];double pitch[8],lod[8];bool top[8];
   for(int osc=0;osc<2;++osc){
    for(int k=0;k<8;++k){gain[k]=c[k].stackLevel[osc];width[k]=c[k].width[osc];pitch[k]=c[k].rate[osc];lod[k]=c[k].lod[osc];top[k]=c[k].top[osc];mid[k]=c[k].post.raw;side[k]=c[k].post.rawSide;before[k]=mid[k];beforeSide[k]=side[k];}
    if(f.tableMask&(1<<osc)){
      const infinity::BuiltinFrameRead frame{f.frames[osc].data(),f.frames[osc].data()+9*512,f.frameMix};
      if constexpr(mode==0)infinity::tableTime8<false>(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.logs[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,lod,top,frame,gain,width,mid,side);
      else infinity::phase25::table8<mode>(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.logs[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,lod,top,frame,&f.packed[osc][0],&f.packed[osc][1],&f.pairs[osc],&f.compactPairs[osc],gain,width,mid,side);
    }else infinity::temporal::transposeGroupSaw8<8>(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,1.f,gain,width,mid,side);
    for(int k=0;k<8;++k){c[k].post.raw=mid[k];c[k].post.rawSide=side[k];if(osc==0)afterA(v,c[k],f);else afterB(v,c[k],f,before[k],beforeSide[k]);}
   }
   return;
 }
 if constexpr(mode!=0){oscillatorTile<group,true,0>(v,count,f,c);return;}
 for(int k=0;k<count;++k)oscillate(v,c[k],f);
}
using Scratch=infinity::tile22::Scratch<Global,Context>;
template<bool group>
void tiled(State& s,Scratch& scratch,const Fixture& f,int n,int first,int len,bool events,float* l,float* r){
 scratch.process(first,first+len,[&](int t){eventAt(s,f,n,t,events);},
   [&](int t){return nextEvent(t,events);},[&](int t,Global& g){g=capture(s,f,t);},
   [&](int i){auto& v=s.voices[i];return v.retireRemaining>0?Work::tail:v.active?Work::sound:Work::none;},
   [&](int i,int t,const Global&,Context& c){return prepare(s.voices[i],c,f,i,t);},
   [&](int i,int count,const Global*,Context* c){oscillatorTile<group>(s.voices[i],count,f,c);},
   [&](int t,const Global& g,const Work* work,const auto& c,int k){replay(s,f,g,work,[&](int slot)->const Context&{return c[slot][k];},l[t-first],r[t-first]);});
}
struct Compact {
 infinity::tile22::CompactScratch<Global,Context> scratch;
 std::array<infinity::filterbank::Frame,8> filter;
 std::array<std::array<VcaInput,capacity>,8> input;
};
template<bool shared=false>
void compact(State& s,Compact& scratch,const Fixture& f,int n,int first,int len,bool events,float* l,float* r){
 scratch.scratch.process(first,first+len,[&](int t){eventAt(s,f,n,t,events);},
   [&](int t){return nextEvent(t,events);},[&](int t,int k,Global& g){g=capture(s,f,t);scratch.filter[k].mask=0;},
   [&](int i){auto& v=s.voices[i];return v.retireRemaining>0?Work::tail:v.active?Work::sound:Work::none;},
   [&](int i,int t,const Global&,Context& c){return prepare(s.voices[i],c,f,i,t);},
   [&](int i,int count,const Global*,Context* c){oscillatorTile<true,shared>(s.voices[i],count,f,c);},
   [&](int i,int k,const Global& g,const Context& c){
       stageFilter(s,c,i,f,g,scratch.filter[k]);scratch.input[k][i]={c.post.envelope,c.post.bypass,c.post.bypassSide};
   },
   [&](int t,int k,const Global& g,const Work* work){replayPacked(s,f,g,work,scratch.filter[k],scratch.input[k].data(),l[t-first],r[t-first]);});
}
using Tile24=infinity::tile24::Tile<Context>;
using TileWork=infinity::tile24::Work;
struct Scratch24 {
 Tile24 tile;
 std::array<Global,8> capture;
 uint64_t tiles=0,full=0,shorts=0,retireStops=0,fallbacks=0,zeroGainFallbacks=0,run8=0,runShort=0,immediate=0;
};
template<int mode=0>
void frameMajor(State& s,Scratch24& scratch,const Fixture& f,int n,int first,int len,bool events,float* l,float* r){
 const auto render=[&](size_t slot,int count,Context* data,int){
   if(count==8)++scratch.run8;else ++scratch.runShort;
   oscillatorTile<true,true,mode>(s.voices[slot],count,f,data);
 };
 const auto single=[&](int t){
   ++scratch.immediate;reference(s,f,n,t,1,events,l+t-first,r+t-first);
 };
 for(int t=first;t<first+len;){
   // Same source contract: do not cross a MIDI offset, expired tail or
   // callback-end boundary. No phase work is deferred across a MIDI event.
   const bool due=events&&(t%257==0||t%1807==0);
   bool shortTail=false;
   for(const auto& v:s.voices)if(v.retireRemaining>0&&v.retireRemaining<8){shortTail=true;break;}
   if(due||shortTail||n<8||first+len-t<8||nextEvent(t,events)<t+8){single(t++);continue;}
   scratch.tile.reset();int count=0;
   for(;count<8;){
     const int k=count,frame=t+k;
     scratch.capture[k]=capture(s,f,frame);
     for(int i=0;i<capacity;++i){
       auto& v=s.voices[i];auto& item=scratch.tile.notes[i][k];
       if(v.retireRemaining>0){scratch.tile.mark(i,k,TileWork::tail);continue;}
       if(!v.active)continue;
       if(!prepare(v,item,f,i,frame)){scratch.tile.mark(i,k,TileWork::retire);continue;}
       const bool zero=item.stackLevel[0]==0.f||item.stackLevel[1]==0.f;
       const bool forced=f.fallbackStress&&((frame+11*i)%97==0);
       if(zero||forced){
         ++scratch.fallbacks;if(zero)++scratch.zeroGainFallbacks;
         scratch.tile.flush(i,k,render);oscillate(v,item,f);scratch.tile.mark(i,k,TileWork::ready);
       }else scratch.tile.mark(i,k,TileWork::pendingPair);
     }
     ++count;if(scratch.tile.stop){++scratch.retireStops;break;}
   }
   ++scratch.tiles;if(count==8)++scratch.full;else ++scratch.shorts;
   scratch.tile.flushAll(count,render);
   for(int k=0;k<count;++k){
     Work work[capacity]{};
     for(int i=0;i<capacity;++i)switch(scratch.tile.work[i][k]){
       case TileWork::ready:work[i]=Work::sound;break;
       case TileWork::retire:work[i]=Work::retire;break;
       case TileWork::tail:work[i]=Work::tail;break;
       case TileWork::pendingPair:std::abort();
       default:break;
     }
     replay(s,f,scratch.capture[k],work,[&](int slot)->const Context&{return scratch.tile.notes[slot][k];},l[t+k-first],r[t+k-first]);
   }
   t+=count;
 }
}
template<class T> bool eq(const T& a,const T& b){return std::memcmp(&a,&b,sizeof(T))==0;}
void init(State& s,const Fixture& f,int n){s.post.prepare(f.sr);for(int i=0;i<n;++i)activate(s,i,0,f);}
void check(const State& a,const State& b){
 if(!eq(a.rng,b.rng)||!eq(a.freeMem,b.freeMem)||!eq(a.lfo,b.lfo)||!eq(a.previous,b.previous)||
    !eq(a.retireCount,b.retireCount)||!eq(a.tailCount,b.tailCount)||!eq(a.activeFrames,b.activeFrames)||!eq(a.releaseFrames,b.releaseFrames))std::abort();
 if(!eq(a.filter.preDc,b.filter.preDc)||!eq(a.filter.bass,b.filter.bass)||!eq(a.filter.z1,b.filter.z1)||!eq(a.filter.z2,b.filter.z2)||!eq(a.post.bass,b.post.bass)||!eq(a.post.mud,b.post.mud)||!eq(a.post.air,b.post.air)||!eq(a.post.dcIn,b.post.dcIn)||!eq(a.post.dcOut,b.post.dcOut)||!eq(a.post.postDc,b.post.postDc))std::abort();
 for(int i=0;i<capacity;++i){const auto& x=a.voices[i];const auto& y=b.voices[i];
   if(!eq(x.signature,y.signature)||!eq(x.unisonFades,y.unisonFades)||
      !eq(x.filterCoefficients.g,y.filterCoefficients.g)||!eq(x.filterCoefficients.onePole,y.filterCoefficients.onePole)||
      !eq(x.filterCoefficients.anchorFrequency,y.filterCoefficients.anchorFrequency))std::abort();
   if(!eq(x.phaseA.lanes,y.phaseA.lanes)||!eq(x.phaseB.lanes,y.phaseB.lanes)||!eq(x.lastL,y.lastL)||!eq(x.lastR,y.lastR)||!eq(x.env,y.env)||!eq(x.active,y.active)||!eq(x.released,y.released)||!eq(x.retireRemaining,y.retireRemaining)||!eq(x.tailL,y.tailL)||!eq(x.tailR,y.tailR)||!eq(x.cachedBaseLod,y.cachedBaseLod)||!eq(x.cachedLodRate,y.cachedLodRate))std::abort();
 }
}
volatile float sink22=0.f;
int main(int argc,char** argv){
 if(argc<2)return 2;
 std::string mode(argv[1]);auto scratch=std::make_unique<Scratch>();auto packed=std::make_unique<Compact>();
 auto fm=std::make_unique<Scratch24>();
 if(mode=="parity"){
 const int variant=argc>2?atoi(argv[2]):1;
   uint64_t total=0,retired=0,tails=0,active=0,released=0;
   for(double rate:{44100.,48000.,96000.})for(int n:{4,8,24})for(int mask:{0,1,3})for(int oct:{0,2})for(bool events:{false,true})for(bool stress:{false,true}){
     Fixture f(rate*4,mask,.37f,oct);f.fallbackStress=stress;
     auto ref=std::make_unique<State>(),candidate=std::make_unique<State>();init(*ref,f,n);init(*candidate,f,n);
     for(int first=0;first<16384;){const int len=std::min(16384-first,1+(first*31%521));float l[522],r[522],ll[522],rr[522];
       reference(*ref,f,n,first,len,events,l,r);if(variant==1)frameMajor<1>(*candidate,*fm,f,n,first,len,events,ll,rr);else if(variant==2)frameMajor<2>(*candidate,*fm,f,n,first,len,events,ll,rr);else if(variant==3)frameMajor<3>(*candidate,*fm,f,n,first,len,events,ll,rr);else if(variant==4)frameMajor<4>(*candidate,*fm,f,n,first,len,events,ll,rr);else frameMajor<5>(*candidate,*fm,f,n,first,len,events,ll,rr);
       if(std::memcmp(l,ll,len*4)||std::memcmp(r,rr,len*4)){fprintf(stderr,"frameMAJOR mismatch rate=%.0f n=%d mask=%d oct=%d events=%d stress=%d first=%d\n",rate,n,mask,oct,events,stress,first);return 6;}
       check(*ref,*candidate);total+=len;first+=len;
     }
     retired+=ref->retireCount;tails+=ref->tailCount;active+=ref->activeFrames;released+=ref->releaseFrames;
   }
   fprintf(stderr,"exact stereo frames=%llu active note frames=%llu released=%llu retire events=%llu retirement fade frames=%llu scratch bytes=%zu\n",(unsigned long long)total,(unsigned long long)active,(unsigned long long)released,(unsigned long long)retired,(unsigned long long)tails,sizeof(Scratch24));
   fprintf(stderr,"tiles=%llu full=%llu short=%llu retireStops=%llu fallback=%llu zeroGain=%llu runs8=%llu runsShort=%llu immediate=%llu\n",
     (unsigned long long)fm->tiles,(unsigned long long)fm->full,(unsigned long long)fm->shorts,(unsigned long long)fm->retireStops,(unsigned long long)fm->fallbacks,(unsigned long long)fm->zeroGainFallbacks,(unsigned long long)fm->run8,(unsigned long long)fm->runShort,(unsigned long long)fm->immediate);
   return 0;
 }
 printf("rate,notes,table_mask,buffer,events,pair,method,mean_ms,p50_ms,p95_ms,p99_ms,p999_ms,max_ms,misses,blocks,active_note_frames,release_note_frames,retirements,tail_frames\n");
 const int blocks=argc>2?atoi(argv[2]):300;const int compare=argc>3?atoi(argv[3]):2;
 FILE* raw=(mode=="deep"||mode=="new"||mode=="new-matrix")?std::fopen("packet-raw.csv","w"):nullptr;
 if(raw)std::fprintf(raw,"rate,notes,table_mask,buffer,events,pair,method,block,ms,active_frames,released_frames,retirements,tail_frames\n");
 for(double rate:{44100.,48000.,96000.})for(int n:{8,24})for(int mask:{0,3})for(int buffer:{64,128,256,512})for(bool events:{false,true})for(int pair=0;pair<4;++pair)for(int j=0;j<2;++j){
   if(mode=="deep"&&(n!=24||!events||buffer!=128||rate==44100.))continue;
   if(mode=="matrix"&&(n!=24||!events))continue;
   if(mode=="layout"&&(n!=24||buffer!=128||rate==44100.))continue;
   if(mode=="new"&&(n!=24||buffer!=128||rate==44100.||mask!=3||!events))continue;
   if(mode=="new-matrix"&&(n!=24||!events||mask!=3))continue;
   const int method=(pair%2==0?j:1-j)?compare:(mode=="layout"?2:mode=="new"||mode=="new-matrix"?4:0);Fixture f(rate*4,mask,.37f,2);auto s=std::make_unique<State>();init(*s,f,n);
   std::array<float,2048> l{},r{};
   std::vector<double> times;times.reserve(blocks);
   for(int b=0;b<blocks+16;++b){
     const auto activeBefore=s->activeFrames,releaseBefore=s->releaseFrames,retireBefore=s->retireCount,tailBefore=s->tailCount;
     auto t=std::chrono::steady_clock::now();
     if(method==9)frameMajor<5>(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==7)frameMajor<3>(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==8)frameMajor<4>(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==5)frameMajor<1>(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==6)frameMajor<2>(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==4)frameMajor(*s,*fm,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==3)compact<true>(*s,*packed,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==2)compact(*s,*packed,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else if(method==1) tiled<true>(*s,*scratch,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     else reference(*s,f,n,b*buffer*4,buffer*4,events,l.data(),r.data());
     auto dt=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
     sink22=l[b%buffer]+r[b%buffer];if(b>=16){times.push_back(dt);
       if(raw)std::fprintf(raw,"%.0f,%d,%d,%d,%d,%d,%d,%d,%.9f,%llu,%llu,%llu,%llu\n",rate,n,mask,buffer,events,pair,method,b-16,dt,(unsigned long long)(s->activeFrames-activeBefore),(unsigned long long)(s->releaseFrames-releaseBefore),(unsigned long long)(s->retireCount-retireBefore),(unsigned long long)(s->tailCount-tailBefore));
     }
   }
   std::sort(times.begin(),times.end());auto q=[&](double p){return times[std::min(times.size()-1,size_t(std::ceil(p*times.size())-1))];};
   auto miss=std::count_if(times.begin(),times.end(),[&](double x){return x>1000.*buffer/rate;});
   printf("%.0f,%d,%d,%d,%d,%d,%d,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f,%zu,%d,%llu,%llu,%llu,%llu\n",rate,n,mask,buffer,events,pair,method,std::accumulate(times.begin(),times.end(),0.)/times.size(),q(.5),q(.95),q(.99),q(.999),times.back(),size_t(miss),blocks,(unsigned long long)s->activeFrames,(unsigned long long)s->releaseFrames,(unsigned long long)s->retireCount,(unsigned long long)s->tailCount);fflush(stdout);
 }
}

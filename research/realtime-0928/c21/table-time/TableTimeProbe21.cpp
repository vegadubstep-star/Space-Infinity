#include "VoiceState.h"
#include "PositiveSaw.h"
#include "TemporalSaw.h"
#include "GroupSaw.h"
#include "TransposeTime20.h"
#include "AdjacentTable16.h"
#include "TableTime21.h"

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
 infinity::SignatureCoefficients sig;
 double sr;int tableMask;float frameMix;int octaves;
 double maxRatio[2]{};
 Fixture(double rate,int mask=3,float morph=.37f,int octave=0):sr(rate),tableMask(mask),frameMix(morph),octaves(octave){sig.prepare(sr);infinity::UnisonSettings s;s.amount=.75f;s.range=36;
   for(int osc=0;osc<2;++osc){
    for(int i=0;i<16;++i){const auto t=infinity::EnsembleUnison::tapForSlot(i,16);r[osc][i]=infinity::EnsembleUnison::ratio(s,t,16,0,osc);logs[osc][i]=std::log2(r[osc][i]);w[osc][i]=infinity::EnsembleUnison::weight(t,16,.75f);stereo[osc][i]=infinity::EnsembleUnison::stereo(t,16,osc);maxRatio[osc]=std::max(maxRatio[osc],r[osc][i]);}
    for(int k=0;k<2;++k)for(int mip=0;mip<9;++mip)for(int i=0;i<512;++i){double val=0,phi=2*3.141592653589793*i/512.;for(int h=1;h<=std::max(1,64>>mip);++h)val+=std::sin(phi*h+osc*.17+k*.08)/(h+.1);frames[osc][(k*9+mip)*512+i]=float(val*.45);}
   }
 }
};
using Voice=infinity::InfinityHotVoice;
struct Context {
 int slot=0;double rate[2]{},lod[2]{},freq=0;bool top[2]{};
 float gain[2]{},width[2]{},filterEnv=0,fc=0,env=0,mid=0,side=0,bypass=0,bypassSide=0;
};
struct State{std::array<Voice,capacity> voices;};
void activate(State& s,int slot,int event,const Fixture& f){
 auto& v=s.voices[slot];const auto a=v.phaseA,b=v.phaseB;const float l=v.lastL,r=v.lastR;
 v={};v.calibration=VoiceCalibration::forVoice(slot);v.active=true;v.velocity=.8f;v.note=45+f.octaves*12+(slot*3+event)%24;v.pitch=v.note;v.cachedPitchRatio=std::exp2((v.note-69.)/12.);
 v.cachedTimingRatio=.95f+.004f*slot;v.drift.reset(1+event*731);v.voicing.prepare(f.sr);v.tailL=l;v.tailR=r;v.declickLength=v.declickRemaining=int(f.sr*.0015);v.phaseA=a;v.phaseB=b;
 if(event==0||event%2==0)for(int k=0;k<128;++k){v.phaseA.lanes[k]=.5+.5*v.drift.random();v.phaseB.lanes[k]=.5+.5*v.drift.random();}
}
bool prepare(Voice& v,Context& c,const Fixture& f,int slot,int t){
 if(!v.active)return false;
 const auto sr=f.sr;
 c={};c.slot=slot;
 c.filterEnv=v.curvedFilter.next(v.released,sr,.08f*v.cachedTimingRatio,.5f*v.cachedTimingRatio,.8f,.7f*v.cachedTimingRatio);
 v.env=v.released?v.musicalTail.next(v.env,1.8f*v.cachedTimingRatio,sr,-.15f):v.curvedAmp.next(false,sr,.12f*v.cachedTimingRatio,.3f*v.cachedTimingRatio,.82f,1.8f*v.cachedTimingRatio);
 if(v.released&&v.env<.0001f){v.active=false;return false;}
 c.env=v.env;c.fc=4000+4000*c.filterEnv;
 const auto d=v.drift.next(.00003f,8000);c.freq=440*v.cachedPitchRatio;
 c.rate[0]=c.freq*(1.+.0004*d[0])/sr;c.rate[1]=c.freq*(1.+.0004*d[1])/sr;
 for(int i=0;i<2;++i) if(f.tableMask&(1<<i)){
  c.top[i]=c.rate[i]<1./(1024.*f.maxRatio[i]);
  if(!c.top[i]){if(c.rate[i]!=v.cachedLodRate[i]){v.cachedLodRate[i]=c.rate[i];v.cachedBaseLod[i]=std::log2(std::max(1.e-30,c.rate[i]*1024));}c.lod[i]=v.cachedBaseLod[i];}
 }
 const float m=.45f+.1f*float(t%1021)/1021.f;
 auto mix=infinity::bodyMixer(m,1.f,.92f,.4f);c.gain[0]=mix.a*.75f;c.gain[1]=mix.b*.75f;
 c.width[0]=.73f+.1f*float(t%499)/499.f;c.width[1]=.82f+.1f*float(t%799)/799.f;
 return true;
}
void afterA(Voice& v,Context& c,const Fixture& f){v.signature.oscillator(0,c.mid,c.side,.8f,16,true,f.sig,c.freq);v.unisonFades[0].apply(16,0,0,c.mid,c.side,96,1.f/96);c.bypass+=c.mid*.2f;c.bypassSide+=c.side*.2f;c.mid*=.8f;c.side*=.8f;}
void afterB(Voice& v,Context& c,const Fixture& f,float before,float beforeSide){float m=c.mid-before,s=c.side-beforeSide;v.signature.oscillator(1,m,s,.8f,16,true,f.sig,c.freq);c.mid=before+m;c.side=beforeSide+s;v.unisonFades[1].apply(16,before,beforeSide,c.mid,c.side,96,1.f/96);c.bypass+=(c.mid-before)*.2f;c.bypassSide+=(c.side-beforeSide)*.2f;c.mid=before+(c.mid-before)*.8f;c.side=beforeSide+(c.side-beforeSide)*.8f;}
template<bool direct=false> void oscillate(Voice& v,Context& c,const Fixture& f){
 for(int i=0;i<2;++i){
  const float a=c.mid,b=c.side;
  if(f.tableMask&(1<<i)){
   const infinity::BuiltinFrameRead frame{f.frames[i].data(),f.frames[i].data()+9*512,f.frameMix};
   if constexpr(direct)infinity::renderDirectTable16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.logs[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],c.lod[i],c.top[i],frame,c.gain[i],c.width[i],c.mid,c.side);
   else infinity::renderAdjacentTable16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.logs[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],c.lod[i],c.top[i],frame,c.gain[i],c.width[i],c.mid,c.side);
  }else infinity::renderPositiveSaw16(i?v.phaseB.data():v.phaseA.data(),f.r[i].data(),f.w[i].data(),f.stereo[i].data(),c.rate[i],1.f,c.gain[i],c.width[i],c.mid,c.side);
  if(i==0)afterA(v,c,f);else afterB(v,c,f,a,b);
 }
}
std::array<float,2> finish(Voice& v,Context& c,const Fixture& f){
 v.signature.preFilter(c.mid,c.side,.8f,f.sig);
 v.filterCoefficients.update(c.fc,f.sr,1,true,true);v.svf.prepare(v.filterCoefficients.g,1.4142f-.2f*1.34f);
 float m=v.svf.process(c.mid,v.filterState)[0],s=v.svf.process(c.side,v.filterSideState)[0];v.signature.resonanceBody(m,s,.8f,1,.2f,c.fc,f.sig);
 float l=(m+c.bypass+s+c.bypassSide)*c.env*.14f,r=(m+c.bypass-s-c.bypassSide)*c.env*.14f;
 l=v.voicing.process(l,0,.8f,.4f);r=v.voicing.process(r,1,.8f,.4f);v.signature.postVca(l,r,.8f,f.sig);
 if(v.declickRemaining){const float t=1-float(v.declickRemaining--)/v.declickLength;l=l*t+v.tailL*(1-t);r=r*t+v.tailR*(1-t);}
 v.lastL=l;v.lastR=r;return {l,r};
}

// Reference sample-major order (events at their exact internal sample).
void eventAt(State& s,const Fixture& f,int n,int t,bool events){
 if(events&&t%257==0){const int slot=(t/257)%n;activate(s,slot,t+1,f);}
 if(events&&t%1807==0)for(int i=0;i<n;++i)s.voices[i].released=(i>=n/3&&t/1807%3!=0);
}
template<bool direct=false> void reference(State& s,const Fixture& f,int n,int t,int len,bool events,float* outL,float* outR){
 for(int frame=0;frame<len;++frame){
  eventAt(s,f,n,t+frame,events);
  outL[frame]=outR[frame]=0.f;
  for(int i=0;i<n;++i){Context c;if(!prepare(s.voices[i],c,f,i,t+frame))continue;
    oscillate<direct>(s.voices[i],c,f);auto o=finish(s.voices[i],c,f);outL[frame]+=o[0];outR[frame]+=o[1];}
 }
}
// Tile is cut at all event boundaries and max tile length. All per-note DSP
// advanced at every internal sample, preserving each sample's ordered sum.
// This fixture's prepare is independent from the previous sample's finish
// under the no-FM/no-warp/no-sample restrictions, including release/steal.
template<int size,int vectorTime,bool direct>
void tiled(State& s,const Fixture& f,int n,int t,int len,bool events,float* outL,float* outR){
 for(int first=0;first<len;){
   eventAt(s,f,n,t+first,events);
   int count=std::min(size,len-first);
   if(events)for(int j=1;j<count;++j)if((t+first+j)%257==0||(t+first+j)%1807==0){count=j;break;}
   for(int j=0;j<count;++j)outL[first+j]=outR[first+j]=0.f;
   for(int i=0;i<n;++i){
     auto& v=s.voices[i];
     int j=0;
     if constexpr(vectorTime){
       for(;j+8<=count && v.active;){
         // Preparation under potentially retiring note: preserve all active
         // frames and finish partial spans in original order.
         Context c[8];int active=0;
         for(;active<8;++active)if(!prepare(v,c[active],f,i,t+first+j+active))break;
         if(active==8){
           float mid[8]{},side[8]{},before[8],beforeSide[8],gain[8],width[8];double pitch[8],lod[8];bool top[8];
           for(int osc=0;osc<2;++osc){
             for(int k=0;k<8;++k){gain[k]=c[k].gain[osc];width[k]=c[k].width[osc];pitch[k]=c[k].rate[osc];lod[k]=c[k].lod[osc];top[k]=c[k].top[osc];mid[k]=c[k].mid;side[k]=c[k].side;before[k]=mid[k];beforeSide[k]=side[k];}
             if(f.tableMask&(1<<osc)){
                const infinity::BuiltinFrameRead frame{f.frames[osc].data(),f.frames[osc].data()+9*512,f.frameMix};
                infinity::tableTime8<direct>(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.logs[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,lod,top,frame,gain,width,mid,side);
             }else if constexpr(vectorTime==1) infinity::temporal::groupSaw8(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,1.f,gain,width,mid,side);
             else infinity::temporal::transposeGroupSaw8<vectorTime>(osc?v.phaseB.data():v.phaseA.data(),f.r[osc].data(),f.w[osc].data(),f.stereo[osc].data(),pitch,1.f,gain,width,mid,side);
             for(int k=0;k<8;++k){c[k].mid=mid[k];c[k].side=side[k];if(osc==0)afterA(v,c[k],f);else afterB(v,c[k],f,before[k],beforeSide[k]);}
           }
         }else for(int k=0;k<active;++k)oscillate<direct>(v,c[k],f);
         for(int k=0;k<active;++k){auto o=finish(v,c[k],f);outL[first+j+k]+=o[0];outR[first+j+k]+=o[1];}
         j+=8;
       }
     }
     for(;j<count;++j){
       Context c;if(!prepare(v,c,f,i,t+first+j))continue;
       oscillate<direct>(v,c,f);auto o=finish(v,c,f);outL[first+j]+=o[0];outR[first+j]+=o[1];
     }
   }
   first+=count;
 }
}

template<int method> void run(State& s,const Fixture& f,int n,int t,int len,bool events,float* l,float* r){
 if constexpr(method==0)reference<false>(s,f,n,t,len,events,l,r);
 else if constexpr(method==1)reference<true>(s,f,n,t,len,events,l,r);
 else if constexpr(method==2)tiled<32,8,false>(s,f,n,t,len,events,l,r);
 else if constexpr(method==3)tiled<32,8,true>(s,f,n,t,len,events,l,r);
}
void parity(){
 uint64_t n=0;
 for(double rate:{44100.*4,48000.*4,96000.*4})for(int notes:{4,8,24})for(int mask:{1,3})for(int octave:{0,2})for(float mix:{0.f,.37f}){
  Fixture f(rate,mask,mix,octave);std::array<std::unique_ptr<State>,4> states;
  for(auto& s:states){s=std::make_unique<State>();for(int i=0;i<notes;++i)activate(*s,i,0,f);}
  for(int t=0;t<4096;t+=64){
    float l[4][64],r[4][64];
    run<0>(*states[0],f,notes,t,64,true,l[0],r[0]);
    run<1>(*states[1],f,notes,t,64,true,l[1],r[1]);
    run<2>(*states[2],f,notes,t,64,true,l[2],r[2]);
    run<3>(*states[3],f,notes,t,64,true,l[3],r[3]);
    for(int k:{1,2,3}){
      if(memcmp(l[0],l[k],sizeof(l[0]))||memcmp(r[0],r[k],sizeof(r[0]))){printf("PCM difference tile %d rate %g notes %d frame %d\n",k,rate,notes,t);for(int j=0;j<64;++j)if(l[0][j]!=l[k][j]||r[0][j]!=r[k][j]){printf("first %d %.9g %.9g %.9g %.9g\n",t+j,l[0][j],l[k][j],r[0][j],r[k][j]);break;}std::abort();}
      for(int i=0;i<notes;++i){const auto& u=states[0]->voices[i];const auto& v=states[k]->voices[i];if(u.phaseA.lanes!=v.phaseA.lanes||u.phaseB.lanes!=v.phaseB.lanes||u.env!=v.env||u.active!=v.active||u.released!=v.released||u.lastL!=v.lastL||u.lastR!=v.lastR||memcmp(&u.signature,&v.signature,sizeof(u.signature))){printf("state difference %d %g %d %d\n",k,rate,notes,t);std::abort();}}
    }n+=64;
  }
 }
 printf("exact %llu internal stereo frames, 3 rates, 4/8/24 notes, one/two table stacks, low/high pitch, two morphs; scalar-load and two transpose variants; all compared phases/signature/env/voice states matched\n",(unsigned long long)n);fflush(stdout);
}
static volatile float sink;
struct Stats{double mean,p50,p95,p99,max;};
template<int method> Stats trial(int notes,int bs,double rate,bool events,int mask,float mix,int octave){
 Fixture f(rate,mask,mix,octave);auto s=std::make_unique<State>();for(int i=0;i<notes;++i)activate(*s,i,0,f);
 std::vector<double> times;const int blocks=160;times.reserve(blocks);float l[2048],r[2048];
 for(int b=0;b<blocks;++b){const auto start=std::chrono::steady_clock::now();run<method>(*s,f,notes,b*bs*4,bs*4,events,l,r);
 times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());sink=l[(b*11)%(bs*4)]+r[(b*11)%(bs*4)];}
 double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();std::sort(times.begin(),times.end());return {mean,times[79],times[151],times[158],times.back()};
}
int main(){
 parity();
 printf("notes,rate,buffer,events,mask,morph,octave,pair,method,mean,p50,p95,p99,max\n");fflush(stdout);
 for(int notes:{8,24})for(double rate:{48000.*4,96000.*4})for(int mask:{1,3})for(float mix:{0.f,.37f})for(int octave:{0,2}){
  const int bs=128;bool events=notes==24;
  for(int q=0;q<2;++q)for(int k=0;k<4;++k){
   const int i=q%2?3-k:k;Stats a;
   switch(i){case 0:a=trial<0>(notes,bs,rate,events,mask,mix,octave);break;case 1:a=trial<1>(notes,bs,rate,events,mask,mix,octave);break;case 2:a=trial<2>(notes,bs,rate,events,mask,mix,octave);break;default:a=trial<3>(notes,bs,rate,events,mask,mix,octave);break;}
   printf("%d,%g,%d,%d,%d,%.2f,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f\n",notes,rate/4,bs,events,mask,mix,octave,q,i,a.mean,a.p50,a.p95,a.p99,a.max);
  }fflush(stdout);
 }
}

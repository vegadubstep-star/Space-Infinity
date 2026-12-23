#include "KineticsDependencies19.h"
#include "PreparedNoteKinetics.h"
#include "SettledRenderFrame.h"
#include "MusicalTail.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>
using namespace infinity;
struct Route{size_t target;};
struct Note {AnalogueEnvelope a,f;MusicalTail t;float gain=.8f,timingExponent=std::numeric_limits<float>::infinity(),timingRatio=1.f;};
struct Config {double sr;int n,kind;};
constexpr float attack=.12f,release=1.8f,ampScale=8.f,filterScale=8.f,filterA=.09f,filterD=.5f,filterR=1.5f,ampHold=.05f,filterHold=.03f;
static volatile float sink;
bool dependency(int kind){
 std::array<std::array<Route,3>,4> routes{};std::array<size_t,4> counts{};std::array<bool,3> enabled{true,true,false};
 if(kind==1){routes[0][0]={2};routes[3][0]={16};counts[0]=counts[3]=1;}
 if(kind==2){routes[2][0]={4};counts[2]=1;} // disabled source
 if(kind==3){routes[1][0]={9};counts[1]=1;}
 if(kind==4){routes[3][0]={15};counts[3]=1;}
 return !c19::durationModulates(routes,counts,enabled);
}
template<bool candidate> void run(const Config& cfg,std::array<Note,24>& notes,int block,int size,float* out){
 const auto sr=cfg.sr;const float decayStep=float(1./(.25*sr));
 const bool derivedFixed=cfg.kind!=5;
 const bool prepared=candidate&&derivedFixed&&dependency(cfg.kind)&&cfg.n>=4;
 const bool dynamicAmp=!dependency(cfg.kind);
 std::array<PreparedNoteKinetics,24> kinetics;
 if(prepared)for(int i=0;i<cfg.n;++i){
  const float timing=std::exp2((.1f*.3f+.4f*.45f)*(.01f*i-.1f));
  kinetics[i]=PreparedNoteKinetics::make(sr,timing,attack,release,ampScale,decayStep,ampHold,true,filterScale,filterA,filterD,filterR,filterHold);
 }
 RenderScalarFrame frame;frame.character=.3f;frame.range=1.f;frame.detail[3]=.4f;bool derived=false;
 for(int j=0;j<size;++j){
  const int t=block*size+j;
  frame.detune=.02f+.01f*float((t%500)/500.);
  frame.live[0]=1.f-.3f*float((t%611)/611.);
  frame.scanned[0]=float((t%317)/317.);
  if(!derivedFixed)frame.character=.3f+.01f*float(t%41);
  if(!candidate||!derived||!derivedFixed){frame.derive(true);derived=true;}
  bool rel=(t%120000)>60000;float sum=0;
  if(t%120000==0)for(int i=0;i<cfg.n;++i)notes[i]=Note{};
  for(int i=0;i<cfg.n;++i){
   auto& x=notes[i];const bool sub=((t/101+i)%2)!=0;
   const float exponent=frame.commonTiming*(.01f*i-.1f);
   if(!prepared&&exponent!=x.timingExponent){x.timingExponent=exponent;x.timingRatio=std::exp2(exponent);}
   const float timing=prepared?kinetics[i].timing:x.timingRatio;
   const float a=attack,rr=dynamicAmp&&cfg.kind==3?release*std::exp2(.1f*float(t%32)):release;
   const float d=dynamicAmp&&cfg.kind==4?decayStep/std::exp2(.02f*float(t%32)):decayStep;
   const float vrel=std::max(sub?.006f:.0015f,std::clamp(rr,0.f,ampScale));
   const float sustain=.8f+.05f*float(t%71)/71.f; // always evaluated at full rate
   const float f=prepared?x.f.nextPrepared(rel,sr,.65f,0,.08f,-.13f,kinetics[i].filter):
     x.f.next(rel,sr,std::min(filterScale,filterA*timing),filterD*timing,.65f,std::min(filterScale,filterR*timing),filterHold*timing,0,.08f,-.13f);
   const float env=rel?x.t.next(x.gain,prepared?kinetics[i].tailRelease[sub]:std::max(sub?.006f:.0015f,std::min(ampScale,vrel*timing)),sr,-.2f):
    prepared?x.a.nextPrepared(false,sr,sustain,0,.05f,-.2f,kinetics[i].amp[sub]):
     x.a.next(false,sr,std::min(ampScale,a*timing),std::clamp(float(1./(d*sr))*timing,.005f,8.f),sustain,std::min(ampScale,vrel*timing),ampHold*timing,0,.05f,-.2f);
   x.gain=env;
   sum+=env*(f+frame.detune)*frame.live[0]*(1+frame.wanderScale*.01f)+frame.scanned[0]*.1f;
  }
  out[j]=sum;
 }
}
template<bool cand> std::array<double,3> trial(Config c,int blocks,int size){
 std::array<Note,24> notes{};std::vector<float> out(size);std::vector<double> time;
 for(int b=0;b<blocks;++b){auto start=std::chrono::steady_clock::now();run<cand>(c,notes,b,size,out.data());time.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());sink=out[b%size];}
 std::sort(time.begin(),time.end());return {time[blocks/2],time[blocks*99/100],time.back()};
}
int main(){
 uint64_t frames=0;constexpr int size=512;
 for(double sr:{176400.,192000.,384000.})for(int n:{4,8,24})for(int kind=0;kind<6;++kind){
  Config c{sr,n,kind};std::array<Note,24>a{},b{};float x[size],y[size];
  for(int block=0;block<260;++block){run<false>(c,a,block,size,x);run<true>(c,b,block,size,y);
   if(memcmp(x,y,sizeof(x))){for(int k=0;k<size;++k)if(x[k]!=y[k]){fprintf(stderr,"mismatch rate %g n %d kind %d block %d sample %d %.9g %.9g\n",sr,n,kind,block,k,x[k],y[k]);break;}return 1;}
   for(int i=0;i<n;++i)if(a[i].a.stage!=b[i].a.stage||a[i].a.phase!=b[i].a.phase||a[i].f.phase!=b[i].f.phase||a[i].gain!=b[i].gain)return 2;
   frames+=size;
  }
 }
 fprintf(stderr,"exact %llu aggregate internal frames, 54 configurations, route/disable/moving-derived fallbacks, note state matched\n",(unsigned long long)frames);
 printf("rate,notes,kind,pair,method,p50_us,p99_us,max_us\n");
 for(double sr:{192000.,384000.})for(int n:{8,24})for(int kind:{0,1,2,3,4,5}){
  Config c{sr,n,kind};
  for(int pair=0;pair<4;++pair)for(int k=0;k<2;++k){bool cand=(pair%2)?k==0:k==1;auto v=cand?trial<true>(c,160,size):trial<false>(c,160,size);
   printf("%.0f,%d,%d,%d,%d,%.7g,%.7g,%.7g\n",sr/4,n,kind,pair,cand,v[0],v[1],v[2]);}
  fflush(stdout);
 }
}

#include "PhysicalWaveBank.h"
#include "VectorWarp16.h"
#include "LegacyBasicProbe.h"
#include <chrono>
#include <iostream>
#include <random>
#include <cstring>
#include <iomanip>
using namespace infinity;
constexpr int N=16,Notes=48,Frames=768;
struct alignas(32) State{double p[N];};
struct Mix{float m,s;};
struct In{double rate,off;float scan,amount,mod,level,width;int mode,kind,wave;};
struct Geometry{double rate[N],spread[N];float weight[N],stereo[N];Geometry(){for(int i=0;i<N;++i){spread[i]=(i-7.5)/7.5;rate[i]=std::exp2(.08*spread[i]);weight[i]=float(.32-.11*std::abs(spread[i]));stereo[i]=float(spread[i]);}}};
struct Bank{
 const std::array<std::array<float,512>,26>& old=legacyBasicTablesForPadProbe();
 std::array<std::shared_ptr<const CustomTableQuality>,3> qual;
 std::array<std::unique_ptr<Wavetable>,3> raw;
 Bank(){for(int k=0;k<3;++k){raw[k]=std::make_unique<Wavetable>();auto& w=*raw[k];w.count=k==0?1:k==1?7:17;for(int f=0;f<w.count;f++)for(int n=0;n<512;n++){double p=double(n)/512; w.frames[f][n]=float(.7*std::sin(2*pi*p)+.16*std::sin((12+f)*2*pi*p)+.08*std::cos((100+f)*2*pi*p));}qual[k]=CustomTableQuality::build(w);}}
 // exact scalar expressions, same immutable floats in the candidate
 __attribute__((noinline)) float sample(const In& in,double p,double q) const noexcept {
  p-=std::floor(p);double x=p*512;int i=int(x)&511,j=(i+1)&511;float f=float(x-std::floor(x));
  auto read=[&](const float* t){return t[i]+f*(t[j]-t[i]);};
  if(in.kind==0){const auto& t=old[in.wave-4];return t[i]+(t[j]-t[i])*f;}
  const int k=in.kind==1?2:in.kind==2?1:in.kind==3?0:2;
  const auto& w=*raw[k];float pos=in.scan*float(w.count-1);int a=(in.kind==1||in.kind==4)?std::min(15,int(pos)):int(pos),b=std::min(a+1,w.count-1);float mix=pos-a;
  if(in.kind==4){if(q>=.5)return 0;const float lod=std::clamp(float(std::log2(std::max(1.,q*1024))),0.f,8.f);const BuiltinFrameRead fr{qual[k]->frameRead(float(a)/16).first,qual[k]->frameRead(float(b)/16).first,mix};return fr.sampleWrapped(p,lod);}
  const auto av=read(w.frames[a].data());if(in.kind==1&&mix==0.f)return av;
  return av+(read(w.frames[b].data())-av)*mix;
 }
 WarpedFrameRead frame(const In& in)const {
  if(in.kind==0){const auto* p=old[in.wave-4].data();return {{nullptr,nullptr,0},p,p};}
  const int k=in.kind==1?2:in.kind==2?1:in.kind==3?0:2;const auto& w=*raw[k];
  float pos=in.scan*float(w.count-1);int a=(in.kind==1||in.kind==4)?std::min(15,int(pos)):int(pos),b=std::min(a+1,w.count-1);
  if(in.kind==4){auto f=BuiltinFrameRead{qual[k]->frameRead(float(a)/16).first,qual[k]->frameRead(float(b)/16).first,pos-a};return {f,w.frames[a].data(),w.frames[b].data()};}
  return {{nullptr,nullptr,pos-a},w.frames[a].data(),w.frames[b].data()};
 }
};
__attribute__((noinline)) Mix reference(const Bank& b,State& state,const Geometry& g,const In& in){
 float m=.03f,s=-.07f;
 for(int i=0;i<N;++i){const double inc=in.rate*g.rate[i]*(1.+in.off*g.spread[i]);auto& pos=state.p[i];pos+=inc;if(pos<0||pos>=1)pos-=std::floor(pos);
  double p=pos;float gain=in.level*g.weight[i];if(in.mode==1||in.mode==4)p+=in.mod*in.amount*1.5;else if(in.mode==2){double t=p-std::floor(p);p=t+((1-std::abs(t*2-1))-t)*in.amount;}else if(in.mode==3){double t=p-std::floor(p),split=.5+.45*in.amount;p=t<split?.5*t/split:.5+.5*(t-split)/(1-split);}
  const float x=b.sample(in,p,std::abs(inc))*gain;m+=x;s+=x*in.width*g.stereo[i];
 }
 return {m,s};
}
__attribute__((noinline)) Mix candidate(const Bank& b,State& state,const Geometry& g,const In& in){
 float m=.03f,s=-.07f;const auto frame=b.frame(in);
 renderLegacyTable16(state.p,g.rate,g.spread,g.weight,g.stereo,in.rate,in.off,in.mode,in.amount,in.mod,frame,in.kind!=4,in.kind==2||in.kind==3,in.level,in.width,m,s);return {m,s};
}
int main(){
 Bank bank;Geometry g;std::mt19937_64 rng(436);std::uniform_real_distribution<double> u(0,1);
 std::array<State,Notes> init;for(auto& s:init)for(auto& p:s.p)p=u(rng);
 std::cout<<"rate,kind,warp,pitch,phase_comparisons,mix_comparisons,ref_ms,vec_ms,gain\n";
 for(int rate:{44100,48000,96000})for(int kind:{0,1,2,3,4})for(int mode:{0,1,2,3,4})for(int pitch:{48,84}){
  std::vector<In> inputs;for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n){double t=double(f)/(4*rate);
   float scan=kind==0?0.f:float(.5+.4999*std::sin(t*439+n*.2));if(f%96==0)scan=0;if(kind&&f%97==0)scan=1;
   inputs.push_back({440*std::exp2((pitch+n%12-69)/12.)/(4*rate),.2*std::sin(t*317+n*.17),scan,float(.5+.5*std::sin(t*257)),float(.4*std::sin(t*913+n*.15)),.51f,.95f,mode,kind,4+n%26});
  }
  auto ref=init,vec=init;for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n){const auto& in=inputs[f*Notes+n];auto a=reference(bank,ref[n],g,in),b=candidate(bank,vec[n],g,in);if(std::memcmp(&a,&b,sizeof a)||std::memcmp(&ref[n],&vec[n],sizeof(State))){std::cerr<<"failure "<<rate<<' '<<kind<<' '<<mode<<' '<<pitch<<' '<<f<<' '<<n<<' '<<std::setprecision(12)<<a.m<<' '<<b.m<<' '<<a.s<<' '<<b.s<<'\n';return 1;}}
  std::vector<double> times[2];volatile float sink=0;
  for(int p:{0,1,1,0,1,0,0,1}){auto st=init;auto start=std::chrono::steady_clock::now();float total=0;for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n){const auto& in=inputs[f*Notes+n];auto x=p?candidate(bank,st[n],g,in):reference(bank,st[n],g,in);total+=x.m+x.s;}sink=total;times[p].push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());}
  for(auto& x:times)std::sort(x.begin(),x.end());double x=.5*(times[0][1]+times[0][2]),y=.5*(times[1][1]+times[1][2]);
  std::cout<<rate<<','<<kind<<','<<mode<<','<<pitch<<','<<size_t(Notes)*Frames*N<<','<<size_t(Notes)*Frames*2<<','<<x<<','<<y<<','<<100*(x-y)/x<<std::endl;
 }
}

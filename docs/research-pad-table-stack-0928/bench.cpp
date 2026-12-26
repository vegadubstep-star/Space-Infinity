#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include "VectorWarp16.h"
#include "DynamicBuiltinStack.h"
#include <chrono>
#include <random>
#include <iostream>
#include <cstring>
#include <iomanip>
#include <limits>
using namespace infinity;
constexpr int N=16,Notes=24,Frames=1024;
struct Input { double rate,offset,baseLod;float scan,amount,mod,prevAmt,prevMod,level,width;int wave,warp;bool reuse,top;};
struct alignas(32) State { double p[N]; };
struct Mix{float m,s;};
struct Bank {
 std::unique_ptr<const PhysicalWaveBank> physical=PhysicalWaveBank::build();
 std::array<std::shared_ptr<const CustomTableQuality>,3> custom;
 Bank(){for(int j=0;j<3;++j){auto raw=std::make_unique<Wavetable>();raw->count=j==0?1:j==1?7:17;for(int f=0;f<raw->count;f++)for(int k=0;k<512;k++){const double p=double(k)/512;const double m=double(f)/std::max(1,raw->count-1);raw->frames[f][k]=float(.4*std::sin(2*pi*p)+.2*std::cos((2+j)*2*pi*p+m)+.14*std::sin(21*2*pi*p)*m+.06*std::sin(131*2*pi*p));}custom[j]=CustomTableQuality::build(*raw);}}
 __attribute__((noinline)) float sample(int w,double p,float s,double q,float lod)const noexcept {return w<=9?physical->sample(p,w,s,q,lod):custom[w-30]->sample(p,s,q,lod);}
 CustomTableQuality::FrameRead view(int w,float s)const noexcept{return w<=9?physical->frameRead(w,s):custom[w-30]->frameRead(s);}
};
struct Geometry{double rates[N],spreads[N],logs[N];float weights[N],stereo[N];Geometry(){for(int i=0;i<N;i++){spreads[i]=(i-7.5)/7.5;rates[i]=std::exp2(.09*spreads[i]);logs[i]=std::log2(rates[i]);weights[i]=.24f+.08f*float(1.-std::abs(spreads[i]));stereo[i]=float(spreads[i]);}}};
__attribute__((noinline)) Mix reference(const Bank& bank,State& v,const Geometry& g,const Input& in,float m,float s){
 for(int i=0;i<N;i++){double increment=in.rate*g.rates[i]*(1.+in.offset*g.spreads[i]);auto& p=v.p[i];p+=increment;if(p<0||p>=1)p-=std::floor(p);float gain=in.level*g.weights[i];if(gain==0||std::abs(increment)>=.5)continue;
  double q=std::abs(increment),phase=p;
  if(in.warp){if(in.warp==1||in.warp==4){q=std::abs(increment+1.5*(double(in.amount)*in.mod-double(in.prevAmt)*in.prevMod));phase+=in.mod*in.amount*1.5;}else if(in.warp==2){q*=1.+in.amount;double t=p-std::floor(p);phase=t<.5?t*(1+in.amount):.5*(1+in.amount)+(t-.5)*(1-in.amount);}else if(in.warp==3){q*=.5/(.5-.45*in.amount);double t=p-std::floor(p),split=.5+.45*in.amount;phase=t<split?.5*t/split:.5+.5*(t-split)/(1-split);}q=std::min(.499,q);}
  float lod=in.reuse?(in.top?0.f:std::clamp(float(in.baseLod+g.logs[i]),0.f,8.f)):-1.f;
  float a=bank.sample(in.wave,phase,in.scan,q,lod)*gain;m+=a;if(in.width>0)s+=a*in.width*g.stereo[i];
 }return{m,s};}
__attribute__((noinline)) Mix candidate(const Bank& bank,State& v,const Geometry& g,const Input& in,float m,float s,bool vectorize){
 const auto f=bank.view(in.wave,in.scan);BuiltinFrameRead b{f.first,f.second,f.blend};WarpedFrameRead r{b,f.first,f.second};
 if(in.reuse){if(vectorize)renderAdjacentTable16(v.p,g.rates,g.logs,g.weights,g.stereo,in.rate,in.baseLod,in.top,b,in.level,in.width,m,s);
 else for(int i=0;i<N;i++){const auto step=in.rate*g.rates[i];auto& p=v.p[i];p+=step;if(p<0||p>=1)p-=std::floor(p);const float gain=in.level*g.weights[i];if(gain==0||std::abs(step)>=.5)continue;const float lod=in.top?0.f:std::clamp(float(in.baseLod+g.logs[i]),0.f,8.f);float a=f.sampleWrapped(p,lod)*gain;m+=a;if(in.width>0)s+=a*in.width*g.stereo[i];}}
 else if(vectorize)renderVectorWarp16(v.p,g.rates,g.spreads,g.weights,g.stereo,in.rate,in.offset,in.warp,in.amount,in.mod,true,in.prevAmt,in.prevMod,r,in.level,in.width,m,s);
 else if(in.warp)renderWarpedBuiltinStack(v.p,g.rates,g.spreads,g.weights,g.stereo,N,in.rate,in.offset,in.warp,in.amount,in.mod,true,in.prevAmt,in.prevMod,r,in.level,in.width,m,s);
 else renderDynamicBuiltinStack(v.p,g.rates,g.spreads,g.weights,g.stereo,N,in.rate,in.offset,r,in.level,in.width,m,s);
 return {m,s};
}
Input inp(int sr,int w,int mode,int note,int frame,const Geometry& g,int pitch) {
 double t=double(frame)/(4*sr);Input i{};i.rate=std::exp2((note%12+pitch-69)/12.)*440/(4*sr); // 48 notes incl 2 oscillators
 i.wave=w;i.warp=mode>=2?mode-1:0;i.scan=mode==0?.375f:float(.5+.49*std::sin(t*331+note*.21));i.offset=mode==0?0:.2*std::sin(t*451+note*.13);i.reuse=mode==0;i.top=i.rate*g.rates[N-1]*1024<1;i.baseLod=std::log2(std::max(1.e-30,i.rate*1024));i.amount=float(.45+.4*std::sin(t*271+note*.21));i.prevAmt=float(.45+.4*std::sin((t-1./(4*sr))*271+note*.21));i.mod=float(.3*std::sin(t*1045+note*.13));i.prevMod=float(.3*std::sin((t-1./(4*sr))*1045+note*.13));i.level=.62f;i.width=.91f;return i;}
int main(){
 Bank bank;Geometry g; std::mt19937_64 rng(12567);std::uniform_real_distribution<double> u(0,1);
 std::array<State,Notes> init;for(auto& a:init)for(double& p:a.p)p=u(rng);
 std::cout<<"rate,wave,motion,pitch,phase_comparisons,output_comparisons,reference_ms,shared_ms,avx_ms,shared_gain,avx_gain\n";
 for(int sr:{44100,48000,96000})for(int w:{4,5,6,7,8,9,30,31,32})for(int mode:{0,1,2,3,4,5})for(int pitch:{48,84}){
  std::vector<Input> inputs;for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n)inputs.push_back(inp(sr,w,mode,n,f,g,pitch));
  auto ref=init,sc=init,ve=init;size_t phaseCount=0,mixCount=0;
  for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n){auto& in=inputs[f*Notes+n];const float m=.03f,s=-.05f;
   auto a=reference(bank,ref[n],g,in,m,s),b=candidate(bank,sc[n],g,in,m,s,false),c=candidate(bank,ve[n],g,in,m,s,true);
   if(std::memcmp(&a,&b,sizeof a)||std::memcmp(&a,&c,sizeof a)||std::memcmp(ref[n].p,sc[n].p,sizeof(State))||std::memcmp(ref[n].p,ve[n].p,sizeof(State))){std::cerr<<"mismatch "<<sr<<' '<<w<<' '<<mode<<' '<<pitch<<' '<<f<<' '<<n<<' '<<std::setprecision(10)<<a.m<<' '<<b.m<<' '<<c.m<<'\n';return 1;}phaseCount+=16;mixCount+=2;
  }
  std::vector<double> times[3];volatile float sink=0;
  for(int p:{0,1,2,2,1,0,2,1,0,0,1,2}){auto state=init;auto t=std::chrono::steady_clock::now();float a=0;for(int f=0;f<Frames;++f)for(int n=0;n<Notes;++n){auto& in=inputs[f*Notes+n];const Mix x=p==0?reference(bank,state[n],g,in,.03f,-.05f):candidate(bank,state[n],g,in,.03f,-.05f,p==2);a+=x.m+x.s;}sink=a;times[p].push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());}
  const auto med=[&](int p){auto& a=times[p];std::sort(a.begin(),a.end());return .5*(a[1]+a[2]);};const double a=med(0),b=med(1),c=med(2);
  std::cout<<sr<<','<<w<<','<<mode<<','<<pitch<<','<<phaseCount<<','<<mixCount<<','<<a<<','<<b<<','<<c<<','<<100*(a-b)/a<<','<<100*(a-c)/a<<std::endl;
 }
}

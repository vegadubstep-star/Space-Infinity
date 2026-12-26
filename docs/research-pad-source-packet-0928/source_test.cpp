#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>
#include <iostream>
#include <iomanip>
#include <vector>
#include <algorithm>
#include <stdexcept>
constexpr int N=16384, tile=256;
constexpr float h[16]={0.633034777987f,-0.201671938432f,0.110473420963f,-0.068748813062f,0.0443841379334f,-0.0286517655224f,0.0181246322513f,-0.0110798077053f,0.00646904514538f,-0.00356490738337f,0.00182892417774f,-0.000857917087101f,0.000358490102512f,-0.000127790912235f,3.5780950687e-05f,-6.26940563414e-06f};
struct C{std::array<double,16> ratio,logs;infinity::BuiltinFrameRead frame;double pitch,base;float gain,width,initial,initialSide;bool top;};
struct S{float m,s;};
using P=std::array<double,16>;
struct Result{std::vector<S> out;P phase;double ms;int eval;};
Result run(const std::vector<C>& q,const P& start,const std::array<float,16>& weights,const std::array<float,16>& stereo,int mode){
 Result r{std::vector<S>(N),{},0,0};alignas(32) P ph=start;
 std::array<std::array<float,16>,tile> values{};std::array<S,tile> combined{};
 auto t=std::chrono::steady_clock::now();
 for(int off=0;off<N;off+=tile){
  for(int j=0;j<tile;++j){
   const auto& x=q[off+j];auto& y=r.out[off+j];y={x.initial,x.initialSide};
   bool skip=mode>=2&&(j&1)&&j>=31&&j+31<tile;
   if(mode==0){infinity::renderAdjacentTable16(ph.data(),x.ratio.data(),x.logs.data(),weights.data(),stereo.data(),x.pitch,x.base,x.top,x.frame,x.gain,x.width,y.m,y.s);++r.eval;continue;}
   if(skip)infinity::advancePadAdjacent16(ph.data(),x.ratio.data(),x.pitch);
   else if(mode==4){combined[j]={0,0};infinity::renderAdjacentTable16(ph.data(),x.ratio.data(),x.logs.data(),weights.data(),stereo.data(),x.pitch,x.base,x.top,x.frame,x.gain,x.width,combined[j].m,combined[j].s);++r.eval;}
   else{
     infinity::preparePadAdjacent16(ph.data(),x.ratio.data(),x.logs.data(),x.pitch,x.base,x.top,x.frame,values[j].data());++r.eval;
     if(mode==3){combined[j]={0,0};infinity::mixPadAdjacent16(values[j].data(),weights.data(),stereo.data(),x.gain,x.width,combined[j].m,combined[j].s);}
   }
  }
  if(mode==0)continue;
  for(int j=0;j<tile;++j){
    const auto& x=q[off+j];auto& y=r.out[off+j];
    if(mode>=2&&(j&1)&&j>=31&&j+31<tile){
      if(mode==3||mode==4){float m=0,s=0;for(int k=0;k<16;++k){int d=2*k+1;m+=h[k]*(combined[j-d].m+combined[j+d].m);s+=h[k]*(combined[j-d].s+combined[j+d].s);}y.m+=m;y.s+=s;continue;}
      const float *l[16],*r[16];for(int k=0;k<16;++k){int d=2*k+1;l[k]=values[j-d].data();r[k]=values[j+d].data();}
      infinity::reconstructPadAdjacent16(values[j].data(),l,r);
    }
    if(mode==4){y.m+=combined[j].m;y.s+=combined[j].s;}else infinity::mixPadAdjacent16(values[j].data(),weights.data(),stereo.data(),x.gain,x.width,y.m,y.s);
  }
 }
 r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();r.phase=ph;return r;
}
int main(){
 auto bank=infinity::PhysicalWaveBank::build();std::vector<C> q(N);
 std::mt19937_64 rng(872231);std::uniform_real_distribution<double> u(0,1);P ph;for(auto& p:ph)p=u(rng);
 std::array<float,16> w,st;for(int k=0;k<16;++k){w[k]=float((k==0?1.25:.95)/16);st[k]=float((k%2?1:-1)*(.25+.75*(k/2)/7.));}
 std::cout<<std::setprecision(12)<<"rate,wave,midi,motion,mode,ref_eval,eval,ref_ms,ms,relative_db,max_abs,phase_exact,pcm_exact\n";
 for(int rate:{44100,48000,96000})for(int wave:{6,8})for(int midi:{48,60,72})for(int motion:{0,17,101}){
   for(int n=0;n<N;++n){double t=double(n)/(rate*4),o=motion?std::sin(6.283185307179586*motion*t):0;
   auto& x=q[n];float scan=motion?float(.5+.47*std::sin(6.283185307179586*motion*t)):.35f;auto f=bank->frameRead(wave,scan);x.frame={f.first,f.second,f.blend};
   x.pitch=440*std::exp2((midi-69+.1*o)/12.)/(4*rate);x.base=std::log2(x.pitch*1024);x.gain=.58f+.03f*float(o);x.width=.9f+.09f*float(o);
   x.initial=.17f*std::sin(6.2831853*101*t);x.initialSide=.1f*std::cos(6.2831853*33*t);double maxRate=0;
   for(int k=0;k<16;++k){double cents=(30.+17.*o)*(k%2?1:-1)*double((k+1)/2)/8.;x.ratio[k]=std::exp2(cents/1200.);x.logs[k]=std::log2(x.ratio[k]);maxRate=std::max(maxRate,x.ratio[k]);}x.top=x.pitch*maxRate<1./1024.;
   }
   auto ref=run(q,ph,w,st,0);
   for(int mode=1;mode<=4;++mode){auto r=run(q,ph,w,st,mode);bool phase=std::memcmp(ref.phase.data(),r.phase.data(),sizeof(P))==0,pcm=std::memcmp(ref.out.data(),r.out.data(),N*sizeof(S))==0;
     if(!phase||(mode==1&&!pcm))throw std::runtime_error("parity");
     double p=0,e=0,mx=0;for(int j=0;j<N;++j){double dm=double(r.out[j].m)-ref.out[j].m,ds=double(r.out[j].s)-ref.out[j].s;p+=double(ref.out[j].m-q[j].initial)*(ref.out[j].m-q[j].initial)+double(ref.out[j].s-q[j].initialSide)*(ref.out[j].s-q[j].initialSide);e+=dm*dm+ds*ds;mx=std::max({mx,std::abs(dm),std::abs(ds)});}
     std::vector<double> a,b;for(int k=0;k<6;++k){if(k&1){b.push_back(run(q,ph,w,st,mode).ms);a.push_back(run(q,ph,w,st,0).ms);}else{a.push_back(run(q,ph,w,st,0).ms);b.push_back(run(q,ph,w,st,mode).ms);}}
     std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::cout<<rate<<','<<wave<<','<<midi<<','<<motion<<','<<mode<<','<<ref.eval<<','<<r.eval<<','<<(a[2]+a[3])*.5<<','<<(b[2]+b[3])*.5<<','<<10*std::log10(std::max(1.e-300,e/std::max(1.e-300,p)))<<','<<mx<<','<<phase<<','<<pcm<<'\n';
   }
 }
}

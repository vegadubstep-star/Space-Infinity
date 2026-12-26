#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include "NativeTableIsland.h"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <random>
#include <cstring>
#include "coeff.h"

constexpr int N=16384;
struct Stereo {float m=0,s=0;};
struct Ctl {std::array<double,16> ratio,logs; infinity::BuiltinFrameRead frame; double pitch,base;float gain,width;};
using Signal=std::array<Stereo,N>;
using Phase=std::array<double,16>;
struct Result {Signal out{}; Phase phase{}; int evals=0;double ms=0;};
template<size_t H>
Result render(const std::vector<Ctl>& ctl,Phase seed,const std::array<float,16>& weights,const std::array<float,16>& stereo,const std::array<float,H>& h,int tile,bool use) {
 Result r{};alignas(32) Phase ph=seed;
 const auto start=std::chrono::steady_clock::now();
 for(int j=0;j<N;j+=tile){
  const int end=std::min(j+tile,N);
  for(int n=j;n<end;++n){
    auto& t=ctl[n];auto& y=r.out[n];
    const bool skip=use&&(n&1)&&n-(int(2*H)-1)>=j&&n+(int(2*H)-1)<end;
    if(skip)nativeisland::advance(ph.data(),t.ratio.data(),t.pitch);
    else {infinity::renderAdjacentTable16(ph.data(),t.ratio.data(),t.logs.data(),weights.data(),stereo.data(),t.pitch,t.base,false,t.frame,t.gain,t.width,y.m,y.s);++r.evals;}
  }
  if(use)for(int n=j+(int(2*H)-1);n+(int(2*H)-1)<end;n+=2){
    auto& y=r.out[n];
    for(size_t k=0;k<H;++k){int d=int(2*k+1);y.m+=h[k]*(r.out[n-d].m+r.out[n+d].m);y.s+=h[k]*(r.out[n-d].s+r.out[n+d].s);}
  }
 }
 r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();r.phase=ph;return r;
}
double db(double a,double b){return 10*std::log10(std::max(1e-300,a/std::max(b,1e-300)));}
void metric(const Result& ref,const Result& c,int host,int wave,int midi,int motion,int filter,int tile) {
 double e=0,p=0,maxerr=0,bounderr=0,step=0,refstep=0,cbE=0,cbP=0;
 using C=std::complex<double>;
 juce::dsp::FFT fft(14);
 for(int channel=0;channel<2;++channel){
  std::vector<C> a(N),b(N);
  for(int n=0;n<N;++n){
   double v=channel?ref.out[n].s:ref.out[n].m,x=channel?c.out[n].s:c.out[n].m,delta=x-v;
   p+=v*v;e+=delta*delta;maxerr=std::max(maxerr,std::abs(delta));
   if(n%tile<2*filter+1||n%tile>=tile-2*filter-1)bounderr=std::max(bounderr,std::abs(delta));
   if(n){const double vp=channel?ref.out[n-1].s:ref.out[n-1].m,xp=channel?c.out[n-1].s:c.out[n-1].m;step=std::max(step,std::abs(x-xp));refstep=std::max(refstep,std::abs(v-vp));}
   double w=.5-.5*std::cos(2*nativeisland::p*n/(N-1.));a[n]=delta*w;b[n]=v*w;
  }
  fft.transform(a,false);fft.transform(b,false);
  for(int k=0;k<N;++k)if(std::min(k,N-k)<=N/8){cbE+=std::norm(a[k]);cbP+=std::norm(b[k]);}
 }
 if(std::memcmp(ref.phase.data(),c.phase.data(),sizeof(Phase))!=0)throw std::runtime_error("phase mismatch");
 std::cout<<host<<','<<wave<<','<<midi<<','<<motion<<','<<filter<<','<<tile<<','<<ref.evals<<','<<c.evals<<','<<ref.ms<<','<<c.ms<<','<<db(e,p)<<','<<db(cbE,cbP)<<','<<maxerr<<','<<bounderr<<','<<step-refstep<<'\n';
}
int main(){
 auto bank=infinity::PhysicalWaveBank::build();
 std::vector<Ctl> ctl(N);
 alignas(32) Phase ph;
 std::mt19937_64 rng(88312);std::uniform_real_distribution<double> random(0,1);
 for(auto& x:ph)x=random(rng);
 std::array<float,16>w,stereo;
 for(int k=0;k<16;++k){w[k]=float((k==0?1.25:.95)/16);stereo[k]=float((k%2?1:-1)*(.25+.75*(k/2)/7.));}
 std::cout<<"host,wave,midi,motion,half_pairs,tile,reference_evaluations,candidate_evaluations,ref_ms,candidate_ms,raw_rel_db,common_band_rel_db,max_abs,boundary_abs,max_step_delta\n"<<std::setprecision(11);
 for(int host:{44100,48000,96000})for(int wave=4;wave<=9;++wave)for(int midi:{36,48,60,72,84,96})for(int motion:{0,17,101}){
  for(int n=0;n<N;++n){double t=double(n)/(host*4),osc=motion?std::sin(2*nativeisland::p*motion*t):0.;
   auto& q=ctl[n];q.pitch=440*std::exp2((midi-69+.1*osc)/12.)/(4*host);
   float scan=motion?float(.5+.47*std::sin(2*nativeisland::p*motion*t)):.35f;
   auto f=bank->frameRead(wave,scan);q.frame={f.first,f.second,f.blend};
   q.base=std::log2(q.pitch*1024);q.gain=.58f+.03f*float(osc);q.width=.9f+.09f*float(osc);
   for(int k=0;k<16;k++){double cents=(30.+17.*osc)*(k%2?1:-1)*double((k+1)/2)/8.;q.ratio[k]=std::exp2(cents/1200.);q.logs[k]=std::log2(q.ratio[k]);}
  }
  auto ref=render(ctl,ph,w,stereo,h8,512,false);
  for(int tile:{512,1024}){
   auto a=render(ctl,ph,w,stereo,h8,tile,true);metric(ref,a,host,wave,midi,motion,8,tile);
   auto b=render(ctl,ph,w,stereo,h16,tile,true);metric(ref,b,host,wave,midi,motion,16,tile);
   auto c=render(ctl,ph,w,stereo,h24,tile,true);metric(ref,c,host,wave,midi,motion,24,tile);
  }
 }
}

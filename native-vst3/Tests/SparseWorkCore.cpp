#include "SparseOscWork.h"
#include "PositiveSaw.h"
#include "UnisonSawAvx2.h"
#include <iostream>
#include <random>
#include <cmath>
using infinity::experiments::SparseOscWork;
struct Stack{alignas(32) double phase[16];double ratios[16];float weight[16],stereo[16];};
struct Notes{std::array<std::array<Stack,24>,2> v;};
int main(){
#if defined(__x86_64__) || defined(_M_X64)
 if(!infinity::sawAvx2Available())return 0;
 std::mt19937 rng(123487);std::uniform_real_distribution<double> u(0,1);
 Notes a,b;SparseOscWork<24> work;
 for(int o=0;o<2;++o)for(int n=0;n<24;++n)for(int i=0;i<16;++i){
  auto& x=a.v[o][n];x.phase[i]=u(rng);x.ratios[i]=std::exp2(.15*(u(rng)-.5));x.weight[i]=float(.01+.99*u(rng));x.stereo[i]=float(2*u(rng)-1.);
 }
 b=a;
 double err=0,sse=0,energy=0,maxPhase=0,maxDelta=0,previousDiff=0,lastDiff=0;
 size_t hits=0,fallback=0,flushed=0;
 for(int cb=0;cb<4000;++cb){
  const int count=(cb%4==0?64:cb%4==1?128:cb%4==2?256:512)*4;
  std::array<bool,2> pulse{bool((cb/5)%2),bool((cb/7)%2)};
  work.begin(pulse);
  auto phases=[&](size_t o,size_t n){return b.v[o][n].phase;};
  const int active=cb%2?8:24;
  for(int k=0;k<count;++k){
   if(k==count/3||k==count/2){
    work.flushAll(phases,true);++flushed;
    // Sample-accurate note event/reuse: independent phases reset in one note.
    const int n=(cb+k)%24;
    for(int o=0;o<2;++o)for(int i=0;i<16;++i)a.v[o][n].phase[i]=b.v[o][n].phase[i]=u(rng);
   }
   float ref=0,test=0;
   for(int n=0;n<active;++n)for(int o=0;o<2;++o){
    auto& x=a.v[o][n];auto& y=b.v[o][n];
    const double base=(.0003+.0002*n)*(1+.3*o),rate=(k==count/4&&n%2?base*6.:base)*(1+.03*std::sin(.03*k));
    const float level=float(.012+.005*std::sin(.002*k+n)),width=.81f;
    float m=0,s=0,p=0,q=0;
    auto reference=pulse[o]?infinity::renderPositivePulse16:infinity::renderPositiveSaw16;
    reference(x.phase,x.ratios,x.weight,x.stereo,rate,1.f,level,width,m,s);
    const bool eligible=rate<(pulse[o]?.004:.006)&&work.available(o,n);
    if(eligible){work.render(o,n,y.phase,y.ratios,y.weight,y.stereo,rate,1.f,level,width,p,q);++hits;}
    else{work.flushOne(o,n,y.phase,true);reference(y.phase,y.ratios,y.weight,y.stereo,rate,1.f,level,width,p,q);++fallback;}
    err=std::max(err,std::max(std::abs(double(m)-p),std::abs(double(s)-q)));
    sse+=(double(m)-p)*(double(m)-p)+(double(s)-q)*(double(s)-q);energy+=double(m)*m+double(s)*s;
    ref+=m+s;test+=p+q;
   }
   lastDiff=double(ref)-test;maxDelta=std::max(maxDelta,std::abs(lastDiff-previousDiff));previousDiff=lastDiff;
  }
  work.flushAll(phases,false);
  for(int o=0;o<2;++o)for(int n=0;n<24;++n)for(int i=0;i<16;++i){
   auto& x=a.v[o][n];auto& y=b.v[o][n];const double d=std::abs(x.phase[i]-y.phase[i]);
   maxPhase=std::max(maxPhase,std::min(d,1.-d));
   // Test a new static rate table and a new mix distribution next block.
   if(n==cb%24){x.ratios[i]=y.ratios[i]=std::exp2(.15*(u(rng)-.5));x.weight[i]=y.weight[i]=float(.01+.99*u(rng));}
  }
 }
 std::cout<<"hits "<<hits<<" fallback "<<fallback<<" MIDI flushes "<<flushed<<" phase max "<<maxPhase<<" tap RMS null dB "<<10*std::log10(sse/energy)<<" max mixed note error "<<err<<" max first-difference error "<<maxDelta<<"\n";
 return maxPhase>1e-9||err>1e-5||10*std::log10(sse/energy)>-110?1:0;
#else
 std::cout<<"x64 AVX2 reference unavailable on this architecture; native full plugin ON/OFF parity fixture is separate\n";
 return 0;
#endif
}

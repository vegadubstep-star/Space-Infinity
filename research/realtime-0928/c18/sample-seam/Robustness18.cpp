#include "SeamContinuation18.h"
#include <array>
#include <vector>
#include <cstdio>
#include <cstdint>
using namespace infinity::sampleread;
using namespace infinity::sampleread::c18;
int main(){
 FidelityReader::prepare();constexpr double pi=3.14159265358979323846;
 uint64_t frames=0,covered=0,guard=0;
 printf("rate,kind,span_ms,reverse,pitch,frames,covered,mismatch_ratio,peak_ref,peak_new,max_delta,step_ref,step_new,accel_ref,accel_new\n");
 // Adversarial harmonics, transient and deliberate discontinuities. No best
 // fixture-only tuning. Inspect raw internal wave, not a host output render.
 for(int rate:{44100,48000,96000})for(int kind=0;kind<6;++kind)
 for(int ms:{10,80,190})for(bool reverse:{false,true})for(double pitch:{.5,1.,1.5,2.,3.,4.,8.}){
  constexpr int sourceRate=48000;const int n=sourceRate*ms/1000,start=7,end=start+n-1;
  std::vector<float> l(end+1),r(end+1);
  for(int i=0;i<n;++i){const double t=double(i)/sourceRate,p=double(i)/n;
   if(kind==0){l[start+i]=float(.62*std::sin(2*pi*2*p));r[start+i]=float(.55*std::sin(2*pi*2*p+.2));}
   else if(kind==1){l[start+i]=float(.28*std::sin(2*pi*73*t)+.54*(2*p-1));r[start+i]=float(.22*std::sin(2*pi*109*t+.3)-.4*(2*p-1));}
   else if(kind==2){l[start+i]=float(.36*std::sin(2*pi*(173*t+870*t*t))+.19*std::cos(2*pi*53*t)+.23*(2*p-1));r[start+i]=float(.28*std::sin(2*pi*(237*t+410*t*t)+.5)+.22*std::cos(2*pi*91*t)-.2*(2*p-1));}
   else if(kind==3){l[start+i]=float(.65*std::sin(2*pi*1137*t)+.15*std::cos(2*pi*373*t));r[start+i]=float(.55*std::sin(2*pi*1717*t+.4)+.18*std::cos(2*pi*733*t));}
   else if(kind==4){l[start+i]=float(.9*std::exp(-t*53)*std::cos(2*pi*90*t)+.04*std::sin(2*pi*180*t));r[start+i]=float(-.7*std::exp(-t*72)*std::cos(2*pi*180*t)+.1*std::sin(2*pi*220*t));}
   else{l[start+i]=float(p>.99?.88:p<.01?-.85:.35*std::sin(2*pi*437*t));r[start+i]=float(p>.99?-.8:p<.01?.75:.3*std::cos(2*pi*311*t));}
  }
  const double mismatch=seamMismatchRatio(l.data(),r.data(),start,end,sourceRate);
  const double internal=4.*rate,step=pitch*sourceRate/internal,speed=reverse?-step:step,fade=sourceRate*.0015;
  double x=reverse?end:start;FidelityLoop state;
  std::array<float,2> last[2]{},delta[2]{};
  double peak[2]{},maxStep[2]{},accel[2]{},maxDelta=0;
  uint64_t ct=0,modified=0;
  // At least 3 full cycles plus startup, bounded. Analyze after first cycle,
  // so intentional initial transient is not mistaken for a seam.
  int limit=int(internal*(3.2*ms*.001/pitch+.01));
  int held=int(internal*ms*.001/pitch);
  for(int f=0;f<limit;++f){
    auto a=state.read(l.data(),r.data(),start,end,x,fade,reverse,step),b=a;
    const bool changed=seam(state,l.data(),r.data(),start,end,x,sourceRate,internal,step,reverse,Extension::reflectedAdaptive,b);
    if(!changed){if(a!=b)return 3;++guard;}
    if((pitch<=1||ms<70||kind==0)&&changed)return 4;
    if(changed){++modified;++covered;}
    const std::array<float,2> both[]{a,b};
    for(int m=0;m<2;++m)for(int c=0;c<2;++c){
      const float v=both[m][c];if(!std::isfinite(v))return 5;
      const float d=v-last[m][c];
      if(f>held){peak[m]=std::max(peak[m],std::abs(double(v)));maxStep[m]=std::max(maxStep[m],std::abs(double(d)));accel[m]=std::max(accel[m],std::abs(double(d-delta[m][c])));}
      last[m][c]=v;delta[m][c]=d;
    }
    if(f>held)for(int c=0;c<2;++c)maxDelta=std::max(maxDelta,std::abs(double(a[c])-b[c]));
    x+=speed;++frames;++ct;
  }
  printf("%d,%d,%d,%d,%.1f,%llu,%llu,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g\n",rate,kind,ms,reverse,pitch,(unsigned long long)ct,(unsigned long long)modified,mismatch,peak[0],peak[1],maxDelta,maxStep[0],maxStep[1],accel[0],accel[1]);
 }
 fprintf(stderr,"frames=%llu modified=%llu unchanged=%llu\n",(unsigned long long)frames,(unsigned long long)covered,(unsigned long long)guard);
}

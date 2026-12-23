#include "SeamContinuation18.h"
#include <array>
#include <vector>
#include <cstdio>
#include <cstdint>
#include <random>
using namespace infinity::sampleread;
using namespace infinity::sampleread::c18;
int main(){
 FidelityReader::prepare();constexpr double pi=3.14159265358979323846;
 uint64_t frames=0,covered=0,guard=0;
 printf("rate,kind,span_ms,reverse,pitch,frames,covered,mismatch_ratio,peak_ref,peak_new,max_delta,step_ref,step_new,accel_ref,accel_new\n");
 // Adversarial harmonics, transient and deliberate discontinuities. No best
 // fixture-only tuning. Inspect raw internal wave, not a host output render.
 std::mt19937_64 gen(112098);
 auto u=[&]{return std::generate_canonical<double,53>(gen);};
 for(int caseId=0;caseId<180;++caseId){
  const int rate=(caseId%3==0?44100:caseId%3==1?48000:96000);
  const int kind=caseId%3,ms=73+int(120*u());const bool reverse=(caseId%2)==0;
  const double pitch=1.15+6.75*u();
  constexpr int sourceRate=48000;const int n=sourceRate*ms/1000,start=7,end=start+n-1;
  std::vector<float> l(end+1),r(end+1);
  const double f1=25+u()*760,f2=30+u()*900,a1=.03+.33*u(),a2=.02+.27*u();
  const double dc=.04+.55*u(),phi1=2*pi*u(),phi2=2*pi*u(),chirp=400*u();
  for(int i=0;i<n;++i){const double t=double(i)/sourceRate,p=double(i)/n;
   const double ramp=kind==0?2*p-1:kind==1?std::tanh(6*(p-.5)):(p>.7?.8:-.8);
   const double l0=a1*std::sin(2*pi*(f1*t+chirp*t*t)+phi1)+dc*ramp;
   const double r0=a2*std::sin(2*pi*(f2*t+.7*chirp*t*t)+phi2)-dc*ramp*.8;
   l[start+i]=float(l0);r[start+i]=float(r0);}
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
    const bool changed=mismatch>=2.&&seam(state,l.data(),r.data(),start,end,x,sourceRate,internal,step,reverse,Extension::reflectedAdaptive,b);
    if(!changed){if(a!=b)return 3;++guard;}
    if(mismatch<2.&&changed)return 4;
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
  printf("%d,%d,%d,%d,%.7f,%llu,%llu,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g\n",rate,kind,ms,reverse,pitch,(unsigned long long)ct,(unsigned long long)modified,mismatch,peak[0],peak[1],maxDelta,maxStep[0],maxStep[1],accel[0],accel[1]);
 }
 fprintf(stderr,"frames=%llu modified=%llu unchanged=%llu\n",(unsigned long long)frames,(unsigned long long)covered,(unsigned long long)guard);
}

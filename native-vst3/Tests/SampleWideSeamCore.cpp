#include "../Source/SampleWideSeamResearch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
using namespace infinity::sampleread;
int main(){
 FidelityReader::prepare();
 constexpr double pi=3.14159265358979323846;
 uint64_t reads=0,modified=0,guardUnchanged=0,cases=0;
 double maxPeak=0,maxDelta=0;
 for(int rate:{44100,48000,96000})for(int sourceRate:{44100,48000})for(int kind:{0,1,2})
 for(int ms:{10,80,190})for(bool reverse:{false,true})for(double pitch:{.5,1.,2.,4.,8.}){
   const int n=int(sourceRate*ms*.001),start=7,end=start+n-1;
   std::vector<float> l(end+1),r(end+1);
   for(int i=0;i<n;++i){const double t=double(i)/sourceRate,x=double(i)/n;
    if(kind==0){l[start+i]=float(.62*std::sin(2*pi*2*x));r[start+i]=float(.55*std::sin(2*pi*2*x+.2));}
    else if(kind==1){l[start+i]=float(.28*std::sin(2*pi*73*t)+.54*(2*x-1));r[start+i]=float(.22*std::sin(2*pi*109*t+.3)-.4*(2*x-1));}
    else{l[start+i]=float(.36*std::sin(2*pi*(173*t+870*t*t))+.19*std::cos(2*pi*53*t)+.23*(2*x-1));r[start+i]=float(.28*std::sin(2*pi*(237*t+410*t*t)+.5)+.22*std::cos(2*pi*91*t)-.2*(2*x-1));}}
   double a=reverse?end:start,b=a;
   FidelityLoop baseline,variant;const double sr=4.*rate,fade=sourceRate*.0015;
   for(int frame=0;frame<int(sr*.075);++frame){
    // Held source pitch: no cursor changes permitted in either direction.
    const double speed=pitch*sourceRate/sr*(reverse?-1.:1.);
    const auto x=baseline.read(l.data(),r.data(),start,end,a,fade,reverse,std::abs(speed));
    auto y=variant.read(l.data(),r.data(),start,end,b,fade,reverse,std::abs(speed));
    assert(x==y&&a==b&&baseline.smooth==variant.smooth);
    const bool changed=wideSeamResearch(variant,l.data(),r.data(),start,end,b,sourceRate,sr,std::abs(speed),reverse,y);
    assert(a==b);
    if(!changed){assert(x==y);++guardUnchanged;}
    if(kind==0||ms==10||pitch<=1.)assert(!changed);
    if(changed)++modified;
    for(int c=0;c<2;++c){assert(std::isfinite(y[c]));maxPeak=std::max(maxPeak,std::abs(double(y[c])));maxDelta=std::max(maxDelta,std::abs(double(y[c])-x[c]));}
    a+=speed;b+=speed;++reads;
   }
   ++cases;
 }
 printf("wide seam native-source helper: %llu cases, %llu exact matching cursor/read frames, %llu modified seam frames, %llu exact unchanged frames; max peak %.8g, max sample delta %.8g\n",
 (unsigned long long)cases,(unsigned long long)reads,(unsigned long long)modified,(unsigned long long)guardUnchanged,maxPeak,maxDelta);
}

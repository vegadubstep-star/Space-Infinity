#pragma once
#include "SeamCurve20.h"
#include <vector>
#include <array>
#include <limits>
namespace infinity::sampleread::c20 {

// Research only. This object is a source/region decision, not a per-frame
// selector. Source ownership, publication, and trim transition are NOT solved
// by this local evaluator. Never invoke scan() on the audio thread.
constexpr int alternatives=8;
struct Case {double hostRate,pitch,fraction;bool reverse; double modulation=0.;};
struct Region {const float* left;const float* right;int start,end;double sourceRate;};
struct Stats {
 double peak{},maxStep{},maxAccel{},energy{},deltaEnergy{},accelEnergy{};
 double previous{},previousStep{};size_t count{};
 void add(float x){const double z=x,d=z-previous;
  peak=std::max(peak,std::abs(z));energy+=z*z;
  if(count){maxStep=std::max(maxStep,std::abs(d));deltaEnergy+=d*d;}
  if(count>1){const double a=d-previousStep;maxAccel=std::max(maxAccel,std::abs(a));accelEnergy+=a*a;}
  previous=z;previousStep=d;++count;
 }
};
struct Bounds {
 double step=0,accel=0,peak=0,energy=0,highEnergy=0,benefit=0;
 unsigned observations=0,violations=0,improved=0;
};
constexpr double epsilon=1e-9;
inline double db(double v,double b){return 20*std::log10((v+epsilon)/(b+epsilon));}
inline double energyDb(double v,double b){return 10*std::log10((v+epsilon)/(b+epsilon));}
inline void compare(Bounds& b,const Stats& ref,const Stats& x){
 const double step=db(x.maxStep,ref.maxStep),accel=db(x.maxAccel,ref.maxAccel),peak=db(x.peak,ref.peak);
 const double energy=std::abs(energyDb(x.energy,ref.energy)),high=energyDb(x.accelEnergy,ref.accelEnergy);
 b.step=std::max(step,b.step);b.accel=std::max(accel,b.accel);b.peak=std::max(peak,b.peak);b.energy=std::max(energy,b.energy);
 b.highEnergy=std::max(high,b.highEnergy);b.benefit+=accel;++b.observations;
 // Per-channel, per-trajectory criteria; do not hide a failing side by averaging.
 // epsilon is merely numerical protection; allowances defined before holdout.
 const bool fail=step>.10||accel>.10||peak>.10||energy>.35||high>.35;
 b.violations+=fail;b.improved+=accel<-1;
}
inline bool evaluate(const Region& r,const Case& c,std::array<Bounds,alternatives>& bounds){
 if(!(r.sourceRate>0)||r.end-r.start<r.sourceRate*.07||c.pitch<.25||c.pitch>8)return false;
 const double internal=4*c.hostRate,step=c.pitch*r.sourceRate/internal,fade=r.sourceRate*.0015;
 const double dir=c.reverse?-1.:1.,finish=c.reverse?r.start:r.end;
 const double span=double(r.end-r.start)-fade;
 // Start one full broadest possible extension window before seam and continue
 // beyond it. Same normalized cursor for baseline and all candidates.
 const double radius=std::min(span*.45,r.sourceRate*.003)+4*step;
 const int count=int(std::ceil(2*radius/(step*(1-std::abs(c.modulation)))))+1;
 if(count<5||count>50000)return false;
 double pos=finish-dir*(radius+c.fraction*step);
 FidelityLoop loop;
 std::array<std::array<Stats,2>,alternatives+1> stats{};
 for(int i=0;i<count;++i){
  const double actualStep=step*(1+c.modulation*std::sin(double(i)*.00231+c.fraction*6.28));
  const auto ref=loop.read(r.left,r.right,r.start,r.end,pos,fade,c.reverse,actualStep);
  if(loop.smooth)return false;
  for(int ch=0;ch<2;++ch){if(!std::isfinite(ref[ch]))return false;stats[0][ch].add(ref[ch]);}
  double t=0;std::array<float,2>a{},b{};
  const bool changed=inputs(loop,r.left,r.right,r.start,r.end,pos,fade,c.reverse,actualStep,t,a,b);
  for(int m=0;m<alternatives;++m){auto val=ref;
   if(changed){const float g=curve(t,m);for(int ch=0;ch<2;++ch)val[ch]=a[ch]+g*(b[ch]-a[ch]);}
   if(!changed&&val!=ref)return false;
   for(int ch=0;ch<2;++ch){if(!std::isfinite(val[ch]))return false;stats[m+1][ch].add(val[ch]);}
  }
  pos+=dir*actualStep;
 }
 for(int m=0;m<alternatives;++m)for(int ch=0;ch<2;++ch)compare(bounds[m],stats[0][ch],stats[m+1][ch]);
 return true;
}
inline int choose(const std::array<Bounds,alternatives>& scores){
 int best=-1;double benefit=-.10;
 for(int i=0;i<alternatives;++i){const auto& b=scores[i];
  if(!b.observations||b.violations||!b.improved)continue;
  const double mean=b.benefit/b.observations;
  if(mean<benefit){benefit=mean;best=i;}
 }
 return best;
}
inline std::vector<Case> grid(){
 std::vector<Case> v;
 for(double rate:{44100.,48000.,96000.})for(double pitch:{.25,.5,1.,1.25,1.5,2.,3.,4.,6.,8.})
  for(bool reverse:{false,true})for(double phase:{0.,.37})v.push_back({rate,pitch,phase,reverse});
 return v;
}
}

#include "SampleDirectionFade.h"
#include "PreviousSampleDirectionFade.h"
#include <array>
#include <cmath>
#include <iostream>
#include <random>
#include <algorithm>
#include <iomanip>
struct Metric{float maxAcceleration=0,maxStep=0,maxPeak=0;int count=0;};
template<class Fade> Metric test(int rate,double freq,double phase,bool trim,bool repeat){
 Fade fade;Metric m;double cursor=phase;float direction=1.f;
 float prev=0,prior=0;
 const int duration=int(rate*.015),event=rate/200;
 for(int j=0;j<duration;++j){
  if(j==event||(repeat&&j==event+rate/3000)){
   direction=-direction;fade.begin(rate);if(trim)cursor+=.91;
  }
  float a=float(.05+.15*std::sin(cursor)),b=float(-.03+.13*std::sin(cursor*.917+1.));
  cursor+=direction*6.283185307179586*freq/rate;
  float mid=(a+b)*.5f,side=(a-b)*.5f;fade.process(mid,side);
  const float v=mid+side;
  if(j>=event-1&&j<=event+rate/300){
   m.maxAcceleration=std::max(m.maxAcceleration,std::abs(v-2*prev+prior));m.maxStep=std::max(m.maxStep,std::abs(v-prev));m.maxPeak=std::max(m.maxPeak,std::abs(v));++m.count;
  }
  prior=prev;prev=v;
 }
 return m;
}
int main(){
 // Preserve the previous regression's settled-voltage continuity,
 // full bypass, finite monotonic fade and repeated-edit coverage.
 for(double rate:{44100.,48000.,96000.,176400.,192000.,384000.}){
  infinity::SampleDirectionFade f;float m=.47f,s=-.21f;
  f.process(m,s);f.process(m,s);f.begin(rate);
  float prior=m;
  for(int i=0,n=f.length;i<n;++i){
   m=-.31f;s=.52f;f.process(m,s);
   if(i==0&&(m!=.47f||s!=-.21f))return 4;
   if(m>prior+1.e-6f||!std::isfinite(m)||!std::isfinite(s))return 5;
   prior=m;
  }
  f.resetFade();m=-.64f;s=.14f;f.process(m,s);if(m!=-.64f||s!=.14f)return 6;
 }
 // Moving input continuity is tested quantitatively against the actual
 // candidate9 hold fade over multiple rates and reversal/trim histories.

 std::cout<<std::setprecision(9);
 for(int rate:{44100*4,48000*4,96000*4})for(double freq:{110.,330.,880.,2000.,6000.,14000.})for(bool trim:{false,true})for(bool repeat:{false,true}){
  double a=0,b=0,peak=0,step=0,worst=-1e99;
  for(int j=0;j<360;++j){
   double phase=j*.0174532925199433;
   const auto old=test<infinity::PreviousSampleDirectionFade>(rate,freq,phase,trim,repeat),now=test<infinity::SampleDirectionFade>(rate,freq,phase,trim,repeat);
   a+=old.maxAcceleration*old.maxAcceleration;b+=now.maxAcceleration*now.maxAcceleration;
   worst=std::max(worst,20*std::log10(std::max(1.e-12,double(now.maxAcceleration))/std::max(1.e-12,double(old.maxAcceleration))));
   peak=std::max(peak,double(now.maxPeak));step=std::max(step,double(now.maxStep));
   if(!std::isfinite(now.maxPeak)||now.maxPeak>.25f)return 2;
  }
  std::cout<<rate<<","<<freq<<","<<trim<<","<<repeat<<","<<10*std::log10(b/a)<<","<<worst<<","<<peak<<","<<step<<"\n";
 }
 // A genuine constant-slope continuation: first output nearly equals prior
 // linear extrapolation, repeated reversal starts from the actual output.
 infinity::SampleDirectionFade f;
 float mid=0,side=0;
 for(int i=0;i<64;++i){mid=.2f+i*.0005f;side=.02f-i*.0001f;f.process(mid,side);}
 const float prior=mid;f.begin(192000.);mid=-.1f;side=.05f;f.process(mid,side);
 if(std::abs(mid-prior-.0005f)>2.e-5f)return 3;
}

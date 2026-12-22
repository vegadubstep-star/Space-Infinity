#include "SignatureNeonProbe.h"
#include <random>
#include <iostream>
#include <chrono>
using namespace infinity::signatureprobe;
void originalTone(SignatureVoice::Tone& v,float& m,float& s,float amount,float headroom,bool hasWidth,const SignatureCoefficients& c,double fundamental) noexcept{
 v.profile.prepare(c,fundamental);auto& p=v.profile;
 auto run=[&](float x,size_t i){
  v.low[i]+=(i==1?c.lower:p.lower)*(x-v.low[i]);v.body[i]+=p.upper*(x-v.body[i]);v.air[i]+=p.air*(x-v.air[i]);
  return headroom*(x+amount*(p.bodyGain*(v.body[i]-v.low[i])+(i==1?-.475f:p.bassGain)*v.low[i]-p.airLoss*(x-v.air[i])));
 };
 m=run(m,0);if(hasWidth)s=run(s,1);else v.low[1]=v.body[1]=v.air[1]=0;
}
void originalColour(SignatureVoice::Colour& v,float& l,float& r,float amount,const SignatureCoefficients& c,bool post) noexcept{
 const float scale=post?1.f/.14f:1.f,wet=amount*(post?.14f:1.f);
 const float asym=post?.016f:.035f,odd=post?.040f:.095f,makeup=post?.012f:.028f;
 auto run=[&](float& dry,size_t i){const float x=dry*scale,t=std::clamp(x,-4.f,4.f),sq=t*t,delta=sq*(asym-odd*t)/(1+.45f*sq);
 v.dc[i]+=c.dc*(delta-v.dc[i]);dry+=wet*(delta-v.dc[i]+makeup*x);};run(l,0);run(r,1);
}
template<bool Fast> double bench(bool moving,bool colour){
 SignatureCoefficients c;c.prepare(192000.);
 SignatureVoice::Tone tone;SignatureVoice::Colour co;float m=.2f,s=-.1f;volatile float sink=0;
 auto ts=std::chrono::steady_clock::now();
 for(int i=0;i<2000000;++i){
  const float x=.087f*float(i%101-50),y=.071f*float(i%97-48),amount=moving?.001f*(i%1000):.65f; m=x;s=y;
  if(colour){if constexpr(Fast)co.process(m,s,amount,c,i%2);else originalColour(co,m,s,amount,c,i%2);}
  else{const double f=moving?100.+(i%1000)*.2:220.;if constexpr(Fast)tone.process(m,s,amount,.95f,true,c,f);else originalTone(tone,m,s,amount,.95f,true,c,f);}
  sink+=m+s;
 }
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-ts).count();
}
int main(int argc,char**){
 std::mt19937 gen(487443);std::uniform_real_distribution<float> u(0,1);SignatureCoefficients c;c.prepare(192000.);
 SignatureVoice::Tone a,b;SignatureVoice::Colour d,e;
 for(int i=0;i<2000000;++i){
  const float amount=u(gen),headroom=.95f+.05f*u(gen);const bool width=i%7!=0;const double f=i%3?220.:u(gen)*1500.;
  float m=2*u(gen)-1,s=2*u(gen)-1,n=m,t=s;
  originalTone(a,m,s,amount,headroom,width,c,f);b.process(n,t,amount,headroom,width,c,f);
  if(m!=n||s!=t||a.low!=b.low||a.body!=b.body||a.air!=b.air){std::cerr<<"tone mismatch "<<i<<"\n";return 1;}
  m=8*u(gen)-4;s=8*u(gen)-4;n=m;t=s;
  originalColour(d,m,s,amount,c,i%2);e.process(n,t,amount,c,i%2);
  if(m!=n||s!=t||d.dc!=e.dc){std::cerr<<"colour mismatch "<<i<<"\n";return 2;}
 }
 std::cout<<"2M exact stereo signature tone and colour outputs/states\n";
 if(argc>1)for(bool colour:{false,true})for(bool moving:{false,true})for(int trial=0;trial<5;++trial){
  double a,b;if(trial%2){b=bench<true>(moving,colour);a=bench<false>(moving,colour);}else{a=bench<false>(moving,colour);b=bench<true>(moving,colour);}
  std::cout<<colour<<","<<moving<<","<<trial<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
 }
}

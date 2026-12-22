#include "PackedMip0.h"
#include <iostream>
#include <random>
#include <chrono>
#include <array>
#include <cmath>
using namespace infinity;
void original(double* phase,const double* ratios,const float* weight,const float* stereo,double rate,
 const BuiltinFrameRead& frame,float level,float width,float& mid,float& side){
 for(int i=0;i<16;i++){
  double step=rate*ratios[i];phase[i]+=step;if(phase[i]<0||phase[i]>=1)phase[i]-=std::floor(phase[i]);
  const float gain=level*weight[i];if(gain==0||std::abs(step)>=.5)continue;
  const float sample=frame.sampleMip0Wrapped(phase[i]);const float x=sample*gain;mid+=x;if(width>0)side+=x*width*stereo[i];
 }
}
int main(int argc,char**){
 std::mt19937 g(92811);std::uniform_real_distribution<float> u(-1,1);
 std::array<float,512> a,b;for(float& x:a)x=u(g);for(float& x:b)x=u(g);
 PackedMip0Frame p,q;p.prepare(a.data());q.prepare(b.data());
 std::array<double,16> phase,ratios;std::array<float,16> weights,stereo;
 for(int i=0;i<16;i++){ratios[i]=1.+.05*u(g);weights[i]=.01f+.95f*std::abs(u(g));stereo[i]=u(g);}
 for(int i=0;i<1000000;++i){
  for(double& x:phase)x=.5+.4999*u(g);
  if(i%7==0)phase[0]=std::nextafter(1.,0.);
  if(i%9==0)phase[15]=0.;
  double rate=.00001+.0008*std::abs(u(g));float mix=i%3==0?0.f:std::abs(u(g)),level=.01f+std::abs(u(g)),width=.01f+std::abs(u(g));
  auto x=phase,y=phase;float m=.03f,s=-.02f,n=m,t=s;
  original(x.data(),ratios.data(),weights.data(),stereo.data(),rate,{a.data(),b.data(),mix},level,width,m,s);
  renderPackedMip0Positive16(y.data(),ratios.data(),weights.data(),stereo.data(),rate,p,q,mix,level,width,n,t);
  if(x!=y||m!=n||s!=t){std::cerr<<"packed mip zero mismatch "<<i<<"\n";return 1;}
 }
 std::cout<<"1M exact full 16-tap packed mip-zero scalar cases\n";
 if(argc>1)for(double rate:{.0003,.0008})for(float mix:{0.f,.37f})for(int rep=0;rep<7;++rep){
  auto bench=[&](bool fast){auto p0=phase;auto start=std::chrono::steady_clock::now();volatile float guard=0;
    for(int i=0;i<400000;++i){float m=.015f,s=-.02f;
    if(fast)renderPackedMip0Positive16(p0.data(),ratios.data(),weights.data(),stereo.data(),rate,p,q,mix,.2f,.9f,m,s);
    else original(p0.data(),ratios.data(),weights.data(),stereo.data(),rate,{a.data(),b.data(),mix},.2f,.9f,m,s);
    guard+=m+s;}
    return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/400000;};
  double x,y;if(rep%2){y=bench(true);x=bench(false);}else{x=bench(false);y=bench(true);}
  std::cout<<rate<<","<<mix<<","<<rep<<","<<x<<","<<y<<","<<100*(x-y)/x<<"\n";
 }
}

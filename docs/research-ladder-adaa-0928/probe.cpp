#include "AnalogueCircuit.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <array>
#include <algorithm>
#include <chrono>
#include <vector>
#include <cassert>
constexpr double pi=3.14159265358979323846264338;
static double logcosh(double x){double a=std::abs(x);return a+std::log1p(std::exp(-2*a))-std::log(2.);}
struct AA {
 enum Kind {Average,LinearComp};
 std::array<double,4> state{};double zprev=0,previous=0;size_t iterations=0,failures=0;double maxResidual=0;
 struct Transfer {double y,dy;};
 static Transfer transfer(double z,double prev,Kind kind){
    const double d=z-prev;double y,dy;
    if(std::abs(d)<1e-4){
      const double m=.5*(z+prev),t=std::tanh(m),u=1-t*t;
      // local integral average series through d^2; derivative of the same expression.
      y=t-d*d*t*u/12.;
      dy=.5*u -d*t*u/6.-d*d*u*(1-3*t*t)/24.;
    }else{y=(logcosh(z)-logcosh(prev))/d;dy=(std::tanh(z)-y)/d;}
    if(kind==LinearComp){y+=.5*d;dy+=.5;}
    return {y,dy};
 }
 float process(float input,const AnalogueLadder::Coefficients& c,Kind kind){
    const double g=c.g,fb=c.feedback,a=c.a,inv=c.inverseDrive;
    const double h=(1.0-g)*(state[3]+g*(state[2]+g*(state[1]+g*state[0])));
    const double source=input*c.inputScale;
    auto eval=[&](double v){const double z=(source-fb*(a*v+h))/inv;const auto q=transfer(z,zprev,kind);return Transfer{v-inv*q.y,1+fb*a*q.dy};};
    double lower=-inv,upper=inv;
    if(kind==LinearComp){ // monotonic compensated transfer can exceed original tanh bounds.
       for(int i=0;i<20&&eval(lower).y>0;++i)lower*=2;
       for(int i=0;i<20&&eval(upper).y<0;++i)upper*=2;
    }
    assert(eval(lower).y<=1e-11&&eval(upper).y>=-1e-11);
    double x=std::clamp(previous,lower,upper);
    if(fb==0)x=inv*transfer(source/inv,zprev,kind).y;
    else for(int i=0;i<24;++i){++iterations;const auto r=eval(x);if(std::abs(r.y)<1e-12)break;if(r.y>0)upper=x;else lower=x;
         const double n=x-r.y/r.dy;x=n>lower&&n<upper?n:.5*(lower+upper);}
    const double e=std::abs(eval(x).y);maxResidual=std::max(maxResidual,e);if(e>1e-10)++failures;
    zprev=(source-fb*(a*x+h))/inv;previous=x;double output=x;
    for(auto& m:state){const double stage=g*output+(1.0-g)*m;m=2.0*stage-m;output=stage;}
    return float(output);
 }
};
int main(){
 constexpr int base=48000,frames=base;
 std::puts("kind,rate_factor,hz,cutoff,resonance,drive,amplitude,two_tone,mean_ms,iterations,failed,max_residual,peak");
 // Isolated deterministic test signals, no musical composition.
 for(int hz:{881,1759,4999})for(int cutoff:{2500,10000})for(float resonance:{.2f,.85f})for(float drive:{.75f,2.5f})for(bool two:{false,true}){
  for(int kind=0;kind<3;++kind)for(int factor:{1,2,4,8}){
    if(kind!=0&&factor!=1)continue;
    AnalogueLadder original,l;AA ad;const int sr=base*factor;
    const double g0=std::tan(pi*cutoff/sr),g=g0/(1+g0);
    const auto& c=l.prepare(g,resonance,drive,.25f);
    std::vector<float> output(sr);
    const float level=.9f;
    for(int i=-sr/8;i<sr;++i){
      const double t=double(i)/sr;
      const float x=level*float(two?.65*std::sin(2*pi*hz*t)+.35*std::sin(2*pi*(hz+173)*t+.27):std::sin(2*pi*hz*t));
      const float y=kind==0?original.processPrepared(x,c):ad.process(x,c,kind==1?AA::Average:AA::LinearComp);
      if(i>=0)output[i]=y;
      if(!std::isfinite(y))return 2;
    }
    float peak=0;for(float y:output)peak=std::max(peak,std::abs(y));
    char name[256];std::snprintf(name,sizeof name,"raw/%d-%d-%d-%d-%d-%d-%d.bin",kind,factor,hz,cutoff,int(resonance*100+.5),int(drive*100+.5),int(two));
    auto* f=std::fopen(name,"wb");if(!f)return 3;std::fwrite(output.data(),sizeof(float),output.size(),f);std::fclose(f);
    std::printf("%d,%d,%d,%d,%.2f,%.2f,%.2f,%d,-1,%zu,%zu,%.12g,%.9g\n",kind,factor,hz,cutoff,resonance,drive,level,int(two),ad.iterations,ad.failures,ad.maxResidual,peak);
  }
 }
}

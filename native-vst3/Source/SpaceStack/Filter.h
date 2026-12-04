#pragma once
#include "Blend.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
namespace sweep {
constexpr double pi=3.141592653589793;
struct Params {
 int type=0,style=0,steep=1,source=0;
 double hz=1200,res=.18,drive=0,amount=0,rate=.5,mix=1,level=0;
 bool bypass=true;
};
struct SV {
 double s=0,t=0;
 std::array<double,4> run(double x,double g,double q){
 double k=1/q,b=(s+g*(x-t))/(1+g*(g+k)),l=t+g*b;
 s=2*b-s;t=2*l-t;double h=x-l-k*b;
 return {l,h,b/std::sqrt(q),l+h};
 }
};
inline double q1(double r){return .70710678*std::exp(2.65*r*r);}
inline double q2(double r){return 1.30656296*std::exp(2.1*r*r);}
inline double magnitude(int type,bool steep,double hz,double cutoff,double res,double sr){
 using C=std::complex<double>;C z(0,std::tan(pi*hz/(2*sr))/std::tan(pi*cutoff/(2*sr)));
 auto h=[&](double q){C n=type==0?C(1):type==1?z*z:type==2?z/std::sqrt(q):1.+z*z;return n/(1.+z/q+z*z);};
 return std::abs(steep?h(.5411961)*h(q2(res)):h(q1(res)));
}
struct Delay63{
 double v[64]{};int p=0;
 // Both resamplers must advance history even when no full dot product is needed.
 void push(double x){v[p]=x;p=(p+1)&63;}
 double zeroPhase(){double y=.5*v[(p-31)&63];push(0);return y;}
 double tick(double x,const std::array<double,63>& h){
 v[p]=x;double y=.5*v[(p-31)&63];
 for(int k=0;k<31;k+=2)y+=h[k]*(v[(p-k)&63]+v[(p-62+k)&63]);
 p=(p+1)&63;return y;
 }
};
struct Channel {
 Delay63 up,down;SV shallow,first,second[4];double dry[31]{},dc=0;
 double run(double x,double g,double qa,double qb,const double* types,const double* styles,double steep,double gain,double drive,double dcK){
 double a=x*gain,hot=drive?std::tanh(a):0,warm=styles[1]?std::tanh(a*.82+.12)-.1194272985:0;
 double acid=styles[2]?std::tanh(1.6*a+.24*std::abs(a)):0;
 double clean=x+drive*(hot/std::sqrt(gain)-x);
 double in=styles[0]*clean+styles[1]*warm/(.82*std::sqrt(gain))+styles[2]*acid/(1.6*std::sqrt(gain));
 dc+=dcK*(in-dc);in-=dc*(styles[1]+styles[2]);
 auto u=shallow.run(in,g,qa),v=first.run(in,g,.5411961);
 double y=0;for(int i=0;i<4;i++){
 double deep=second[i].run(v[i],g,qb)[i];y+=types[i]*(u[i]+steep*(deep-u[i]));}
 if(styles[0]==1&&styles[1]==0&&styles[2]==0)return y;
 double bite=std::tanh(2.4*y)/1.8;
 return styles[0]*y+styles[1]*std::tanh(.8*y)/.8+styles[2]*bite;
 }
};
struct Filter {
 BlendPower power;
 static constexpr int latency=31;
 Channel c[2];std::array<double,63> taps{};
 double sr=48000,phase=0,env=0,smooth=0,attack=0,release=0,dcK=0,actual=1200;
 double type[4]{},style[3]{},v[9]{};int pos=0;bool first=true;
 void prepare(double rate){
 *this=Filter{};power.prepare(rate);power.perceptual(rate);power.fastTracking(rate);sr=rate;smooth=1-std::exp(-1/(sr*.012));attack=1-std::exp(-1/(sr*.006));release=1-std::exp(-1/(sr*.16));dcK=1-std::exp(-pi*8/sr);
 double sum=0;for(int i=0;i<31;i+=2){int k=i-31;double w=.42-.5*std::cos(2*pi*i/62)+.08*std::cos(4*pi*i/62);
 taps[i]=w*std::sin(pi*k*.5)/(pi*k);sum+=taps[i];}
 for(auto& a:taps)a*=.25/sum;
 }
 void process(float* l,float* r,int n,Params p){
 double target[]={std::log2(p.hz),p.res,p.drive/24,p.amount,p.rate,p.bypass?0:p.mix,p.bypass?1:std::pow(10.,p.level/20),double(p.steep),double(p.source)};
 for(int i=0;i<n;i++){
 double k=first?1:smooth;first=false;
 for(int j=0;j<9;j++)v[j]+=k*(target[j]-v[j]);
 for(int j=0;j<4;j++)type[j]+=k*((j==p.type)-type[j]);
 for(int j=0;j<3;j++)style[j]+=k*((j==p.style)-style[j]);
 double peak=std::max(std::abs(l[i]),std::abs(r[i]));env+=(peak>env?attack:release)*(peak-env);
 phase+=v[4]/sr;phase-=std::floor(phase);
 double mod=(1-v[8])*std::sin(2*pi*phase)+v[8]*std::min(1.,env*2);
 actual=std::clamp(std::exp2(v[0]+5*v[3]*mod),20.,std::min(20000.,.45*sr));
 double g=std::tan(pi*actual/(2*sr)),a=q1(v[1]),b=q2(v[1]),gain=std::pow(10.,1.2*v[2]);
 double original[2],processed[2];
 for(int ch=0;ch<2;ch++){
 auto& z=c[ch];float& x=(ch?r:l)[i];double dry=z.dry[pos];z.dry[pos]=x;double wet=0;
 for(int j=0;j<2;j++){
 double input=j?z.up.zeroPhase():z.up.tick(2*x,taps);
 double y=z.run(input,g,a,b,type,style,v[7],gain,v[2],dcK);
 if(j)z.down.push(y);else wet=z.down.tick(y,taps);
 }
 original[ch]=dry;processed[ch]=wet;
 }
 power.apply(original,processed[0],processed[1],v[5]);l[i]=float(v[6]*original[0]);r[i]=float(v[6]*original[1]);
 pos=(pos+1)%latency;
 }}
};
}

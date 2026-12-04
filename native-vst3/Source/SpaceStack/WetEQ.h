#pragma once
#include <cmath>
#include <atomic>
struct WetTap {
 std::atomic<float> ring[4][8192]{};
 std::atomic<unsigned> head{0};
 std::atomic<int> viewers{0};
 std::atomic<double> rate{48000};
 void push(double a,double b,double l,double r){
  if(!viewers.load(std::memory_order_relaxed))return;
  unsigned h=head.load(std::memory_order_relaxed),i=h%8192;
  ring[0][i].store(float(a),std::memory_order_relaxed);
  ring[1][i].store(float(b),std::memory_order_relaxed);
  ring[2][i].store(float(l),std::memory_order_relaxed);
  ring[3][i].store(float(r),std::memory_order_relaxed);
  head.store(h+1,std::memory_order_release);
 }
};
#include <algorithm>
#include <complex>
// Complementary TPT bands. The residual form is exactly transparent at unity.
// Keep both integrators warm, including while flat. No additional latency.
struct ReturnEQ {
 double k[4]{},z[2][4]{},gain[3]{},target[3]{},last[3]{},slew=0;
 bool first=true;
 double rate=48000,hz[6]{},goal[6]{},coeff[6]{},amount[2]{},enabled[2]{};
 struct Stage{double a=0,b=0;
  double run(double x,double g,double q,bool hp){
   double mid=(a+g*(x-b))/(1+g*(g+q)),low=b+g*mid;
   a=2*mid-a;b=2*low-b;return hp?x-q*mid-low:low;
  }
 }filter[2][2][2]{};
 static double warp(double f,double sr){return std::tan(3.141592653589793*std::min(.475,f/sr));}
 // Zero means follow the original splits, preserving older sessions.
 static double centre(double lo,double hi,double overrideHz){
  return overrideHz>0?std::max(20.,overrideHz):std::sqrt(lo*hi);
 }
 double previous[5]{},midLo=0,midHi=0;
 void shape(double lo,double hi,double hp,double lp,double bass=0,double mid=0,double top=0){
  if(lo<=0)lo=220;if(hi<=0)hi=3200;
  if(previous[0]!=lo||previous[1]!=hi||previous[2]!=mid){
   previous[0]=lo;previous[1]=hi;previous[2]=mid;
   midLo=lo;midHi=hi;
   if(mid>0){
    constexpr double pi=3.141592653589793;
    double w=warp(std::max(20.,mid),rate),width=std::sqrt(warp(hi,rate)/warp(lo,rate));
    midLo=rate/pi*std::atan(w/width);midHi=rate/pi*std::atan(w*width);
   }
  }
  double f[]={bass>0?std::max(20.,bass):lo,top>0?std::max(20.,top):hi,hp>0?hp:20,lp>0?lp:20000,midLo,midHi};
  enabled[0]=f[2]>20.01;enabled[1]=f[3]<19999.9;
  bool init=hz[0]==0;
  for(int i=0;i<6;i++)if(f[i]!=hz[i]){
   hz[i]=f[i];goal[i]=i>=4&&mid>0?std::tan(3.141592653589793*f[i]/rate):warp(f[i],rate);if(init)coeff[i]=goal[i];
  }
  if(init)for(int i=0;i<2;i++)amount[i]=enabled[i];
 }
 static double response(double f,double sr,const double* p,const double* pos=nullptr){
  using Z=std::complex<double>;double w=warp(f,sr);
  ReturnEQ model;model.rate=sr;model.shape(p[3],p[4],p[5],p[6],pos?pos[0]:0,pos?pos[1]:0,pos?pos[2]:0);
  auto pole=[&](int i){return 1./Z(1,w/model.goal[i]);};
  Z a=pole(0),b=pole(1);
  Z h=1.+(std::pow(10.,p[0]/20)-1)*a+(std::pow(10.,p[1]/20)-1)*(pole(5)-pole(4))+(std::pow(10.,p[2]/20)-1)*(1.-b);
  double r=std::abs(h);
  if(p[5]>20.01)r/=std::sqrt(1+std::pow(warp(p[5],sr)/w,8));
  if(p[6]<19999.9)r/=std::sqrt(1+std::pow(w/warp(p[6],sr),8));
  return r;
 }
 void prepare(double sr){
  *this=ReturnEQ{};rate=sr;
  for(int i=0;i<2;i++){double g=std::tan(3.14159265359*(i?3200.:220.)/sr);k[i+2]=k[i]=g/(1+g);}
  slew=-std::expm1(-1/(.012*sr));
 }
 void set(double bass,double mid,double top){
  double d[]={bass,mid,top};
  for(int j=0;j<3;j++){
   if(last[j]!=d[j])target[j]=std::expm1(.11512925465*(last[j]=d[j]));
   if(first)gain[j]=target[j];
  }
  first=false;
 }
 WetTap* tap=nullptr;
 void tick(double& l,double& r){
  const double preL=l,preR=r;
  if(hz[0]){
   for(int i=0;i<6;i++)coeff[i]+=slew*(goal[i]-coeff[i]);
   for(int i=0;i<2;i++){k[i]=coeff[i]/(1+coeff[i]);k[i+2]=coeff[i+4]/(1+coeff[i+4]);amount[i]+=slew*(enabled[i]-amount[i]);}
  }
  for(int j=0;j<3;j++)gain[j]+=slew*(target[j]-gain[j]);
  for(int c=0;c<2;c++){
   double& x=c?r:l;double low[4];
   for(int i=0;i<4;i++){double v=(x-z[c][i])*k[i];low[i]=z[c][i]+v;z[c][i]+=2*v;}
   x+=gain[0]*low[0]+gain[1]*(low[3]-low[2])+gain[2]*(x-low[1]);
   for(int i=0;i<2;i++)if(amount[i]>1e-8){
    auto& pair=filter[c][i];
    double y=pair[0].run(x,coeff[2+i],1.847759065,i==0);
    y=pair[1].run(y,coeff[2+i],.765366865,i==0);
    x+=amount[i]*(y-x);
   }else filter[c][i][0]=filter[c][i][1]={};
  }
  if(tap)tap->push(preL,preR,l,r);
 }
};

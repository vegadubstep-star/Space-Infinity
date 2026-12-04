#pragma once
#include <algorithm>
#include <cmath>
// Track the unmixed paths even at the endpoints. Matching before the fade
// keeps the dry path at unity when the user quickly turns Mix back to zero.
struct BlendPower {
 // K-weighting is in the measurement path only. Both channels share
 // one gain so matching never recentres a stereo echo or a wide chorus.
 struct Detector {
  double b0=1,b1=0,b2=0,a1=0,a2=0,z[4][2]{};
  double tick(int i,double x){
   double y=b0*x+z[i][0];z[i][0]=b1*x-a1*y+z[i][1];z[i][1]=b2*x-a2*y;return y;
  }
  void tune(double sr,double hz,double q,double high,double middle){
   double t=std::tan(3.141592653589793*hz/sr),u=t*t,h=t/q,n=1/(1+h+u);
   a1=2*(u-1)*n;a2=(1-h+u)*n;
   b0=(high+middle*h+u)*n;b1=2*(u-high)*n;b2=(high-middle*h+u)*n;
  }
 } shelf,hp;
 double ear=1;bool alwaysWeight=false,weighted=false;double limit=3.981071706;
 void perceptual(double rate,bool drive=false){
  weighted=true;
  if(drive){limit=7.943282347;fastTracking(rate);}

  shelf.tune(rate,1681.97445,.70717524,1.5848647,1.2587209);
  hp.tune(rate,38.13547,.50032704,1,1);hp.b0=hp.b2=1;hp.b1=-2;
 }
 // Only use faster tracking on continuous effects. Echoes and reverbs
 // need longer averaging to avoid chasing individual repeats and tails.
 void fastTracking(double rate){
  k=-std::expm1(-1/(.075*rate));slew=-std::expm1(-1/(.023*rate));
 }
 bool match=false;
 double dry=0,wet=0,cross=0,k=.0002,slew=.001,scale=1,target=1;
 int count=0,wetAge=0;
 void prepare(double rate){*this={};k=-std::expm1(-1/(.23*rate));slew=-std::expm1(-1/(.055*rate));}
 double gain(double l,double r,double a,double b,double t){
  double d=l*l+r*r,w=a*a+b*b,c=l*a+r*b;
  if(weighted&&(match||alwaysWeight)){
   l=hp.tick(0,shelf.tick(0,l));r=hp.tick(1,shelf.tick(1,r));
   a=hp.tick(2,shelf.tick(2,a));b=hp.tick(3,shelf.tick(3,b));
   d+=ear*(l*l+r*r-d);w+=ear*(a*a+b*b-w);c+=ear*(l*a+r*b-c);
  }
  if((wetAge||w>1e-14)&&wetAge<1000000000)++wetAge;
  dry+=k*(d-dry);wet+=k*(w-wet);cross+=k*(c-cross);
  if(!match)target=1;
  else if(++count>=32){
   count=0;
   if(d>1e-10&&w>1e-10&&dry>1e-8&&wet>1e-8)
    target=std::clamp(std::sqrt(dry/wet),1/limit,limit);
  }
  scale+=slew*(target-scale);
  if(t<=0||t>=1||dry+wet<1e-15)return 1;
  double u=1-t,v=t*scale,base=u*u*dry+v*v*wet;
  // Follow the straight line between endpoint RMS levels. Limit the lift
  // for negative correlation so a phase null cannot trigger a gain surge.
  double wanted=base+2*u*v*std::sqrt(dry*wet);
  double actual=base+2*u*v*cross;
  return std::sqrt(std::clamp(wanted/std::max(actual,1e-25),1.,2.82));
 }
 // Match before manual makeup so the detector cannot undo that control.
 void apply(double* x,double l,double r,double t,double makeup=1){
  double g=gain(x[0],x[1],l,r,t);
  x[0]=g*(x[0]+t*(makeup*scale*l-x[0]));x[1]=g*(x[1]+t*(makeup*scale*r-x[1]));
 }
};

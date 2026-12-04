#pragma once
#include "Blend.h"
// A newly published slot runs in parallel with its live input. First fill
// its latency, then align the input, then introduce the processed signal.
// All storage is reserved before the audio callback.
struct InsertRamp {
 bool armed=false,active=false,waiting=false;
 int age=0,lag=0,start=0,length=1,limit=0,splice=1;
 double ring[2][256]{};
 BlendPower blend,align;
 static double ease(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}
 void begin(double sr,int latency,bool live,bool tail){
  armed=false;active=live;if(!live)return;
  age=0;lag=latency;splice=std::max(8,int(.001*sr));
  start=lag+splice+int(.025*sr);length=int(.045*sr);limit=int(2*sr);
  waiting=tail;blend.prepare(sr);align.prepare(sr);
  blend.k=align.k=-std::expm1(-1/(.004*sr));
 }
 void run(float& l,float& r,float dl,float dr,int wetAge){
  if(!active)return;
  int i=age&255;ring[0][i]=dl;ring[1][i]=dr;
  double x[]={dl,dr};
  if(lag&&age>=lag){
   int t=(age-lag)&255;
   align.apply(x,ring[0][t],ring[1][t],ease(double(age-lag)/splice));
  }
  if(waiting&&(wetAge>0||age>=limit)){
   waiting=false;start=std::max(start,age+length);
  }
  // At a crossover a sustained tone can be almost opposite in phase.
  // Avoid lingering at the cancellation point. Decide once per insertion.
  if(!waiting&&age==start&&blend.cross<-.70*std::sqrt(blend.dry*blend.wet))
   length=splice;
  double mix=waiting?0:ease(double(age-start)/length);
  blend.apply(x,l,r,mix);
  if(mix>=1)active=false;
  else{l=float(x[0]);r=float(x[1]);}
  ++age;
 }
};

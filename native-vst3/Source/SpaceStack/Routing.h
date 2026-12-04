#pragma once
#include "Blend.h"
#include "Insert.h"
#include "Order.h"
#include <atomic>
#include <thread>
#include <chrono>
#include <cmath>
// The editor serialises writers. Audio pins one immutable order for a block.
// Only writers wait for retirement. A reader that loses three races passes dry.
struct Routes{
 struct Page{Order order;bool insertion=false;std::atomic<unsigned> readers{0};unsigned serial=0;};
 Page pages[2];std::atomic<unsigned> active{0};unsigned serial=0;
 static_assert(std::atomic<unsigned>::is_always_lock_free);
 struct Read{
  Page* p=nullptr;
  explicit Read(Routes& r){for(int n=0;n<3;n++){
   unsigned i=r.active.load();auto& q=r.pages[i];++q.readers;
   if(i==r.active.load()){p=&q;return;}--q.readers;
  }}
  Read(const Read&)=delete;
  ~Read(){if(p)--p->readers;}
 };
 void publish(Order o,bool insertion=false){
  unsigned old=active.load(),next=1-old;
  pages[next].insertion=insertion;pages[next].order=o;pages[next].serial=++serial;active.store(next);
  while(pages[old].readers.load())std::this_thread::sleep_for(std::chrono::microseconds(50));
 }
};
struct Master{
 static constexpr int N=4096;
 float dry[2][N]{},last[2]{},origin[2]{};
 int pos=0,fade=0,span=240;unsigned serial=0;
 BlendPower power,align;
 int previousLag=0,currentLag=0,shift=-1,splice=1,recent=0,hold=1;
 bool live()const{return !fresh&&recent>0;}
 double in=1,out=1,mix=1,alpha=.002;bool fresh=true;
 void prepare(double sr){*this=Master{};hold=int(.1*sr);splice=std::max(8,int(.001*sr));align.prepare(sr);align.k=-std::expm1(-1/(.004*sr));power.prepare(sr);power.perceptual(sr);power.alwaysWeight=true;alpha=1-std::exp(-1/(.012*sr));span=int(sr*.005);}
 void change(unsigned id,bool insertion,int latency){
  if(id==serial)return;
  previousLag=currentLag;currentLag=latency;shift=-1;
  if(insertion){
   fade=0;
   if(live()&&latency>previousLag){shift=0;align.dry=align.wet=align.cross=0;}
  }else if(!fresh){fade=span;for(int c=0;c<2;c++)origin[c]=last[c];}
  serial=id;
 }
 void input(float& l,float& r,double target){
  in=fresh?target:in+alpha*(target-in);
  l=std::isfinite(l)?float(l*in):0;r=std::isfinite(r)?float(r*in):0;
 }
 void output(float& l,float& r,float dl,float dr,int latency,double wet,double trim,bool protect){
  out=fresh?trim:out+alpha*(trim-out);mix=fresh?wet:mix+alpha*(wet-mix);fresh=false;
  dry[0][pos]=dl;dry[1][pos]=dr;
  int tap=(pos+N-latency)%N;double ref[]={dry[0][tap],dry[1][tap]};
  if(shift>=0){
   int old=(pos+N-previousLag)%N;
   double prior[]={dry[0][old],dry[1][old]};
   double t=InsertRamp::ease(double(shift-(currentLag-previousLag))/splice);
   align.apply(prior,ref[0],ref[1],t);ref[0]=prior[0];ref[1]=prior[1];
   if(++shift>currentLag-previousLag+splice)shift=-1;
  }
  double balance=power.gain(ref[0],ref[1],l,r,mix);
  for(int c=0;c<2;c++){
   float& x=c?r:l;double d=ref[c];
   double y=out*balance*(d+mix*(x-d));if(!std::isfinite(y))y=0;
   if(fade)y+=(origin[c]-y)*double(fade)/span;
   if(protect)y=std::clamp(y,-.988553,.988553);
   x=last[c]=float(y);
  }
  if(std::abs(l)+std::abs(r)+std::abs(dl)+std::abs(dr)>1e-7)recent=hold;else if(recent)--recent;
  if(fade)--fade;pos=(pos+1)%N;
 }
};

#pragma once
// Stereo-linked energy matching. Delay the reference to match processor latency.
// Ignore silence, hold through tails and leave the manual output trim independent.
struct GainMatch{
 double delay[129]{},input=0,output=0,target=1,gain=1,avg=0,slew=0;
 int pos=0,count=0;
 void prepare(double sr){*this={};avg=1-std::exp(-1/(sr*.65));slew=1-std::exp(-1/(sr*.16));}
 double tick(double before,double after,double trim,int lag,bool on){
  delay[pos]=before;double ref=delay[(pos+129-lag)%129];pos=(pos+1)%129;
  if(!on){target=1;input=output=0;count=0;}
  else if(std::isfinite(ref)&&std::isfinite(after)){
   input+=avg*(ref-input);output+=avg*(after/(trim*trim)-output);
   if(++count>=64){count=0;if(input>1e-7&&output>1e-7&&ref>1e-10)
    target=std::clamp(std::sqrt(input/output),.251188643,3.981071706);}
  }
  gain+=slew*(target-gain);return gain;
 }
};

#pragma once
// Included inside fx5 after the TPT sections.
struct LR4 {
 SV low[2],high[2];
 std::array<double,2> split(double x,Co c){
  double l=c.tick(low[1],c.tick(low[0],x));
  c.l=0;c.h=1;
  return {l,c.tick(high[1],c.tick(high[0],x))};
 }
};
struct ThreeWay {
 LR4 first,upper,align;
 std::array<double,3> split(double x,Co low,Co high){
  auto a=first.split(x,low),b=upper.split(a[1],high),c=align.split(a[0],high);
  return {c[0]+c[1],b[0],b[1]};
 }
};
inline int bandStart(int j){return j==0?2:13+4*(j-1);}
struct Dynamics {
 BlendPower power;
 ThreeWay ch[2];double env[3]{},reduction[3]{},level[3]{};
 Co low{},high{};double makeup=1;double attack[3]{},release[3]{},fall=0;
 void tune(const V& p,double sr){
  makeup=db(p[1]);power.k=-std::expm1(-1/(.23*sr));
  low=co(3,p[7],0,.7071067811865476,sr);high=co(3,p[8],0,.7071067811865476,sr);
  for(int j=0;j<3;j++){
   int base=bandStart(j);
   attack[j]=-std::expm1(-1000/(sr*p[base+2]));
   release[j]=-std::expm1(-1000/(sr*p[base+3]));
  }
  fall=std::exp(-1/(sr*.28));
 }
 void process(double* x,const V& p){
  auto l=ch[0].split(x[0],low,high),r=ch[1].split(x[1],low,high);
  double wet[2]{},dry[2]{};
  for(int j=0;j<3;j++){
   double peak=std::max(std::abs(l[j]),std::abs(r[j]));
   double a=p[12]?peak*peak:peak;
   env[j]+=(a-env[j])*(a>env[j]?attack[j]:release[j]);
   double d=(p[12]?10:20)*std::log10(env[j]+1e-20)-p[bandStart(j)];
   double knee=d<=-3?0:d>=3?d:(d+3)*(d+3)/12;
   reduction[j]=-knee*(1-1/p[bandStart(j)+1]);
   double g=db(reduction[j]+p[9+j]);
   level[j]=std::max(peak*g*makeup,level[j]*fall);
   dry[0]+=l[j];dry[1]+=r[j];wet[0]+=g*l[j];wet[1]+=g*r[j];
  }
  // Rotate dry phase too, so a parallel blend cannot notch the crossover.
  power.apply(dry,wet[0],wet[1],p[6]*.01,makeup);x[0]=dry[0];x[1]=dry[1];
 }
};

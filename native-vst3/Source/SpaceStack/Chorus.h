#pragma once
#include "Blend.h"
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
struct Chorus {
 BlendPower power;
 struct Params {int mode=1;double rate=.32,depth=.35,delay=16,tone=.65,width=.8,mix=.32,cut=150,level=0;bool low=false,bypass=false;};
 static constexpr double tau=6.283185307179586;
 double sr=48000,phase=0,drift=0,s=0,lp[2]{},toneState[2]{},g[5]{0,1,0,0,0},v[9]{},motion[16]{};
 std::vector<double> buf[2];int pos=0;bool first=true;
 void prepare(double hz){*this=Chorus{};power.prepare(hz);power.perceptual(hz);power.fastTracking(hz);sr=hz;s=1-exp(-1/(sr*.018));for(auto& b:buf)b.resize(int(sr*.12)+8);}
 double read(int c,double ms){
 double x=pos-ms*sr*.001;int n=int(buf[c].size());if(x<0)x+=n;
 int i=int(x);double t=x-i;auto& b=buf[c];double a=b[i?i-1:n-1],p=b[i],q=b[(i+1)%n],r=b[(i+2)%n];
 return p+.5*t*((q-a)+t*((2*a-5*p+4*q-r)+t*(3*(p-q)+r-a)));
 }
 // Interpolate offsets between control frames. Keep audio taps at full rate.
 struct Motion {double a=0,b=0,da=0,db=0;bool ready=false;};
 Motion paths[5][16]{};
 unsigned frame=0;
 double lastCut=-1,lastTone=-1,h=0,f=0;
 void process(float* L,float* R,int count,Params p){
 double target[]={p.rate,p.depth,p.delay,p.tone,p.width,p.mix,p.low?1.:0.,p.cut,p.bypass?0.:1.};
 int m=std::clamp(p.mode,0,4);double gain=pow(10.,p.level/20);
 if(first){for(int j=0;j<9;j++)v[j]=target[j];for(int j=0;j<5;j++)g[j]=j==m;out=gain;first=false;}
 for(int k=0;k<count;k++){
 for(int j=0;j<9;j++)v[j]+=s*(target[j]-v[j]);out+=s*(gain-out);
 phase+=v[0]/sr;drift+=.071/sr;
 if(lastCut!=v[7]){lastCut=v[7];h=1-exp(-tau*v[7]/sr);}
 if(lastTone!=v[3]){lastTone=v[3];f=1-exp(-tau*std::min(sr*.44,850.*pow(23.,v[3]))/sr);}
 double dry[]={L[k],R[k]},bass[2],wet[2]{};
 for(int c=0;c<2;c++){lp[c]+=h*(dry[c]-lp[c]);bass[c]=lp[c]*v[6];buf[c][pos]=dry[c]-bass[c];}
 constexpr int voices[]={2,3,2,8,16};
 constexpr double depth[]={1.85,2.85,.64,3.25,4.1};
 // Calibrated for the panned voice sums, including the quieter second taps.
 constexpr double norm[]={.54,.56,.61,.285,.20};
 for(int j=0;j<5;j++){
 g[j]+=s*((j==m)-g[j]);if(g[j]<1e-7)continue;
 int n=voices[j];double sum[2]{};
 for(int i=0;i<n;i++){
 double pan=2.*i/(n-1)-1;
 auto& path=paths[j][i];
 if(frame==0||!path.ready){
  double slow=sin(tau*(drift*(.87+.053*i)+i*.37));
  double angle=tau*(phase*(1+(j==0?0:j==2?.035:.13)*pan)+double(i)/n+.026*slow);
  double wave=sin(angle);
  if(j==0)wave=.64*asin(.985*wave)+.09*slow;
  if(j==4)wave=.73*wave+.27*sin(.47*angle+2*i);
  // Ease pitch excursions at fast rates without changing the cycle length.
  double span=depth[j]*v[1]/sqrt(1+.075*v[0]*v[0]);
  double a=span*wave,b=0;
  if(j==1||j==2)b=span*.68*sin(tau*(phase*(.67-.09*pan)+.39+.41*i)-.23*slow);
  if(!path.ready){path.a=a;path.b=b;path.ready=true;}
  path.da=(a-path.a)/8;path.db=(b-path.b)/8;
 }
 path.a+=path.da;path.b+=path.db;
 if(j==m)motion[i]=path.a;
 // Stagger the static delays to avoid equally spaced comb notches.
 double spread=j>=3?.31:j==2?.055:.12;
 double base=v[2]*(1+pan*spread+(j>=3?.023*((i*7)%5-2):0));
 double ms=std::max(.35,base+path.a);
 double second=std::max(.35,v[2]*(1.27-.15*pan)+path.b);
 for(int c=0;c<2;c++){
  double x=read(c,ms);
  if(j==0)x=tanh(1.18*x)/1.18;
  double panGain=(c?pan:-pan)*(j==2?.64:.86);
  sum[c]+=x*(1+panGain);
  if(j==1||j==2)sum[c]+=(j==1?.45:.32)*read(c,second)*(1-panGain);
 }
 }
 for(int c=0;c<2;c++)wet[c]+=g[j]*sum[c]*norm[j];
 }
 frame=(frame+1)&7;
 for(int c=0;c<2;c++){toneState[c]+=f*(wet[c]-toneState[c]);wet[c]=toneState[c];}
 double mid=(wet[0]+wet[1])*.5,side=(wet[0]-wet[1])*.5*v[4];
 // Measure before Width and leave the protected bass outside compensation.
 double gainMix=power.gain(dry[0]-bass[0],dry[1]-bass[1],wet[0],wet[1],v[5]);
 for(int c=0;c<2;c++){double high=dry[c]-bass[c];double y=bass[c]+gainMix*(high+v[5]*(power.scale*(mid+(c?side:-side))-high));(c?R:L)[k]=float(dry[c]+v[8]*(out*y-dry[c]));}
 if(++pos==int(buf[0].size()))pos=0;
 }}
 double out=1;
};

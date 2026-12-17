#pragma once
#include "Blend.h"
#include "WetEQ.h"
#include "Quality.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <string>
#include <vector>
namespace fx5 {
using V=std::array<double,192>;
constexpr double pi=3.141592653589793;
inline double db(double d){return std::pow(10.,d/20);}
inline double clip(double x,double a=0,double b=1){return std::clamp(x,a,b);}
struct Spec{std::string name;double a,b,d;std::string menu;};
inline std::vector<Spec> specs(int k){
 std::vector<Spec>s;
 auto v=[&](std::string n,double a,double b,double d){s.push_back({n,a,b,d,{}});};
 auto m=[&](std::string n,std::string opts,int d=0){s.push_back({n,0,double(std::count(opts.begin(),opts.end(),'|')),double(d),opts});};
 auto on=[&](std::string n){m(n,"Off|On");};
 auto hz=[&](std::string n,double f){v(n,20,20000,f);};
 on("Bypass");v("Level dB",-36,18,0);
 if(k==3){
 m("Mode","Tube|Soft Clip|Hard Clip|Diode 1|Diode 2|Lin Fold|Sin Fold|Zero Square|Downsample|Asym|Rectify|X-Shaper|X-Shaper Asym");
 m("Filter","Off|Pre|Post");hz("Freq",425);v("Q",.2,16,1.9);v("LP BP HP",0,100,0);v("Drive",0,100,0);v("Mix",0,100,0);on("Key track");
 // A is linear. B introduces an early notch and a second rising knee.
 // The asymmetric editor also uses the independent negative branch.
 constexpr double positive[]={0,.46,.22,.075,.25,.53,.77,.91,.96,.89,.74,.55,.34,.13,-.08,-.26,-.38};
 for(int j=0;j<2;j++)for(int i=0;i<=32;i++){double x=i/16.-1;v(std::string(j?"B ":"A ")+std::to_string(i),-1,1,j?(x<0?.32*x:positive[i-16]):x);}}
 if(k==4){v("Rate Hz",.03,12,.35);m("Unison","0|1|2|3|4|5|6|7",4);v("Detune",0,100,32);on("Retrig");v("Flux mix",0,100,30);v("Size",0,100,42);v("Space mix",0,100,22);}
 if(k==5){on("Invert L");on("Invert R");hz("LPF",20000);hz("HPF",20);on("Mono bass");hz("Freq",120);v("Width",0,200,100);v("Pan",-100,100,0);v("Mix",0,100,100);}
 if(k==6)for(int j=0;j<21;j++){double f[]={63,136,294,632,1363,2936,6325};
 std::string n=std::string(j<7?"Stereo ":j<14?"Mid ":"Side ")+std::to_string(j%7+1)+" ";
 hz(n+"Hz",f[j%7]);v(n+"Gain",-18,18,0);v(n+"Q",.15,20,.7071);
 m(n+"Type","Peak|Low shelf|High shelf|Low pass|High pass|Band pass|Notch",j%7==0?1:j%7==6?2:0);
 m(n+"Slope","12|24|36|48|60|72|84|96");on(n+"Bypass");on(n+"Solo");}
 if(k==6)for(int j=0;j<21;j++)on("Butterworth "+std::to_string(j+1));
 if(k==7){
 hz("Low X",120);hz("Mid X",900);hz("High X",4500);on("Auto release");v("Threshold trim",-36,36,0);v("Range %",0,200,100);v("Attack %",10,400,100);v("Release %",10,400,100);v("Master gain",-18,18,0);m("Slope","12|24",1);m("Action","Above|Below");v("Knee dB",0,24,6);
 for(int j=0;j<6;j++){auto n="B"+std::to_string(j+1)+" ";
 v(n+"Gain",-24,24,0);v(n+"Range",-30,30,j==0||j==5?0:-6);v(n+"Threshold",-72,6,-18);v(n+"Attack",.1,300,12);v(n+"Release",5,2000,140);
 on(n+"Solo");on(n+"Bypass");m(n+"Key","Internal|External");m(n+"Detect","Split|Wide");hz(n+"Freq",j==0?250:6500);v(n+"Q",.2,16,1.4);on(n+"Listen");}}
 if(k==8){v("Threshold",-60,0,-18);v("Ratio",1,20,3);v("Attack",.1,200,10);v("Release",5,1500,120);v("Mix",0,100,100);
 v("Low split",40,500,120);v("High split",800,14000,2600);
 for(auto n:{"Low","Mid","High"})v(n,-18,18,0);
 m("Detector","Peak|RMS");
 for(auto band:{"Mid ","High "})for(int j=2;j<=5;j++){
  auto copy=s[j];copy.name=band+copy.name;s.push_back(copy);
 }
 for(int j=2;j<=5;j++)s[j].name="Low "+s[j].name;
 }
#include "TimeParams.inc"
 return s;
}
struct SV{double a=0,b=0;};
struct Co{
 double g,k,l,m,h;
 double tick(SV& s,double x)const{double b=(s.a+g*(x-s.b))/(1+g*(g+k)),a=s.b+g*b;s.a=2*b-s.a;s.b=2*a-s.b;return l*a+m*b+h*(x-a-k*b);}
 double mag(double f,double sr)const{std::complex<double> z(0,std::tan(pi*f/sr)/g);return std::abs((l+m*z+h*z*z)/(1.+k*z+z*z));}
};
// Share excess resonance across cascaded pass filters. A single stage is unchanged.
inline double stageQ(int type,double q,int slope){return (type==3||type==4)&&slope>0&&q>1?std::pow(q,1./(slope+1)):q;}
inline Co co(int t,double f,double d,double q,double sr){
 double g=std::tan(pi*std::min(.475,f/sr)),k=1/q,A=db(d*.5);
 switch(t){case 1:return {g/std::sqrt(A),k,A*A,k*A,1};case 2:return {g*std::sqrt(A),k,1,k*A,A*A};
 case 3:return {g,k,1,0,0};case 4:return {g,k,0,0,1};case 5:return {g,k,0,k,0};case 6:return {g,k,1,0,1};default:return {g,k/A,1,k*A,1};}}
// Keep original cascades for recalled bands. Stagger pole Q for flat cuts.
struct EqCascade {
 Co stages[8]{};int count=1;
 void tune(const V& p,int j,double sr,bool solo=false){
  int i=2+7*j,t=solo?5:int(p[i+3]);
  count=solo?1:1+int(p[i+4]);
  double q=p[i+2];
  bool flat=!solo&&p[149+j]>.5&&(t==3||t==4);
  for(int k=0;k<count;k++){
   if(k&&!flat){stages[k]=stages[0];continue;}
   double resonance=solo?q:stageQ(t,q,count-1);
   if(flat){
    // Low-Q sections first. Q adjusts only the last pole pair.
    resonance=.5/std::cos(pi*(2*k+1)/(4*count));
    if(k==count-1)resonance*=q/.7071;
   }
   stages[k]=co(t,p[i],p[i+1]/count,resonance,sr);
  }
 }
 double mag(double f,double sr)const{
  double a=1;for(int k=0;k<count;k++)a*=stages[k].mag(f,sr);return a;
 }
};
inline double curve(const V& p,double x,int j,bool sym){
 double u=clip(sym?.5+.5*std::abs(x):.5+.5*x)*32;int i=std::min(31,int(u)),n=10+j*33+i;
 double y=(sym&&i==16?0:p[n])*(1-u+i)+p[n+1]*(u-i);return sym&&x<0?-y:y;}
#include "Drive.inc"
// Four-point Lagrange tap. Exact integer delays, less treble loss between samples.
// Very short taps fall back to linear interpolation to avoid unwritten samples.
template<class T> inline double fractionalTap(const std::vector<T>& b,int pos,double delay){
 int n=int(b.size());delay=clip(delay,1.,double(n-3));
 double z=pos-delay;if(z<0)z+=n;
 int i=int(z),j=i+1==n?0:i+1;
 double t=z-i,a=b[i],c=b[j];
 if(t==0||delay<2)return a+t*(c-a);
 double left=b[i?i-1:n-1],right=b[j+1==n?0:j+1];
 return a+t*(c-a)+t*(1-t)*((2-t)*(2*a-left-c)+(1+t)*(2*c-a-right))/6.;
}
struct Delay{std::vector<double> buf;int pos=0;
 void put(double x){if(++pos==int(buf.size()))pos=0;buf[pos]=x;}
 double read(double d){return fractionalTap(buf,pos,d);}};
struct Split{
 SV a[3][2];
 std::array<double,4> run(double x,const Co* c,int slope){
 std::array<double,4> y{};for(int i=0;i<3;i++){double lo=c[i].tick(a[i][0],x);if(slope)lo=c[i].tick(a[i][1],lo);y[i]=lo;x-=lo;}y[3]=x;return y;}};
#include "Dynamics.h"
#include "TimeFX.h"
struct Engine{
 BlendPower driveMix,voiceMix,oldMix,returnMix;double drive=1,trim=1,toneK=1,tube[2]{},lastWet[2]{},bridgeWet[2]{};int mode=-1,ramp=0,fadeSamples=1;
 int factor=0,lastFactor=-1;quality::Channel os[2];
 Dynamics simple;TimeFX time;
 // Broad, drive-dependent voicing after the nonlinearity and before user EQ.
 double voiceLow[2]{},voiceTop[2]{},lowPole=0,topPole=0,colourGain[3]{1,1,1},dcPole=0,holdPeriod=1;
 double sr=48000,phase=0,slow=0,key=1,hold=0,held[2]{},dc[2]{},prev[2]{},env[6]{},gr[6]{},blend=1;
 int type=0,step=0;bool first=true;V p{};std::vector<Spec> spec;
 double parameterSlew=0;
 Co driveFilter{};double filterKey[3]{};bool filterValid=false;
 Delay delay[4];SV filt[2][4],eq[21][2][8],bell[2][2],det[2][2],solo[2][2];Split main[2],side[2];
 Co dynamicBell[2]{};
 double bellDb[2]{},multiGain=1;
 bool bellValid[2]{};
 EqCascade ec[21]{};Co cross[3]{},detector[2]{},util[3]{};double outputGain=1,attackK[6]{},releaseK[6]{};int eqSolo=-1;
 Co widthHP{}; SV widthState{};
 double width=1,widthK=0,midPower=0,sidePower=0,powerK=0;
 bool widthInit=false;
 void prepare(int kind,double rate){*this=Engine{};sr=rate;parameterSlew=1-std::exp(-16/(sr*.009));
 if(kind==5){
  widthHP=co(4,220,0,.7071,sr);
  widthK=-std::expm1(-1/(sr*.008));powerK=-std::expm1(-1/(sr*.09));
  for(int j=0;j<3;j++)delay[j].buf.assign(std::max(1,int(std::round(rate*(j==0?.0041:j==1?.0023:.0057)))),0);
 }if(kind>=5&&kind<=8){
  auto& meter=kind==8?simple.power:returnMix;
  meter.prepare(sr);meter.perceptual(sr);
  if(kind==5)meter.fastTracking(sr);
 }driveMix.prepare(sr);voiceMix.prepare(sr);if(kind==3)driveMix.perceptual(sr,true);if(kind==4)voiceMix.perceptual(sr);lowPole=-std::expm1(-2*pi*370/sr);topPole=-std::expm1(-2*pi*3250/sr);dcPole=-std::expm1(-2*pi*7/sr);toneK=-std::expm1(-2*pi*8500/sr);fadeSamples=std::max(1,int(.003*sr));type=kind;time.prepare(kind,rate);spec=specs(kind);if(kind==4)for(auto& d:delay)d.buf.assign(int(sr*.1)+8,0);}
 // Keep the outgoing voice layout running during a short equal-time fade.
 int activeVoices=-1,oldVoices=0,remaining=0,span=1;
 double oldPhase=0,lastFlux[2]{},bridge[2]{};
 int bridgeLeft=0,bridgeLength=1;
 void transition(){bridgeLength=std::max(1,int(.001*sr));bridgeLeft=remaining?bridgeLength:0;oldMix=voiceMix;oldVoices=activeVoices;oldPhase=phase;remaining=span=std::max(1,int(.012*sr));}
 void note(int midi){key=std::exp2((midi-60)/12.);if(type==4&&p[5]>.5){if(activeVoices>=0)transition();phase=0;}}
 void update(const V& target){
 const double smooth=parameterSlew;
 bool changed=first;
 for(int i=0;i<int(spec.size());i++){
  double value=first||!spec[i].menu.empty()?target[i]:p[i]+smooth*(target[i]-p[i]);
  changed|=value!=p[i];p[i]=value;
 }
 if(!changed)return;
 if(first)blend=1-p[0];first=false;
 if(type==3){int next=int(p[2]);if(mode>=0&&next!=mode)ramp=fadeSamples;mode=next;drive=driveScale(mode,p[7]*.01);trim=driveTrim(mode,p[7]*.01);
  double d=p[7]*.01;
  // At gentle drive retain a broadband reference. Weight the extra
  // upper harmonics progressively as drive increases.
  driveMix.ear=clip(.18+1.55*d);
  holdPeriod=1+255*d*d*d;
  // Low, body and presence in dB at full colour. Sample hold and the
  // symmetric editor retain their uncoloured transfer.
  static constexpr double palette[][3]={
   {2,0,-6},{0,0,0},{-1,0,3},{-4,1,-7},{-5,0,5},
   {-2,0,2},{1,0,-5},{-6,-1,3},{0,0,0},{2,-3,5},
   {-3,1,-2},{0,0,0},{-3,1,-4}};
  for(int j=0;j<3;j++)colourGain[j]=db(palette[mode][j]*d*(2-d));
 }
 outputGain=type==8?1:db(p[1]);
 if(type==5){util[0]=co(3,p[4],0,.7071,sr);util[1]=co(4,p[5],0,.7071,sr);util[2]=co(4,p[7],0,.7071,sr);}
 if(type==7){multiGain=db(p[10]);bellValid[0]=bellValid[1]=false;}
 if(type==7)for(int j=0;j<6;j++){
  int i=14+12*j;
  if(j==0||j==5)detector[j==5]=co(5,p[i+9],0,p[i+10],sr);
  attackK[j]=1-std::exp(-1/(sr*(p[i+3]*p[8]*.00001)));
  releaseK[j]=1-std::exp(-1/(sr*(p[i+4]*p[9]*.00001)));
 }
 if(type==6){eqSolo=-1;for(int j=0;j<21;j++){int i=2+j*7;if(p[i+6])eqSolo=j;
 ec[j].tune(p,j,sr,j==eqSolo);}}
 if(type==8)simple.tune(p,sr);if(type==7){double f[]={p[2],p[3],p[4]};std::sort(f,f+3);for(int j=0;j<3;j++)cross[j]=co(3,f[j],0,.70710678,sr);}}
 double filter(int c,double x){
  const double frequency=p[4]*(p[9]?key:1),q=p[5],u=p[6]*.02;
  if(!filterValid||filterKey[0]!=frequency||filterKey[1]!=q||filterKey[2]!=u){
   filterValid=true;filterKey[0]=frequency;filterKey[1]=q;filterKey[2]=u;
   driveFilter=co(3,frequency,0,q,sr);
   driveFilter.l=clip(1-u);driveFilter.m=1-std::abs(u-1);driveFilter.h=clip(u-1);
  }
  return driveFilter.tick(filt[c][0],x);
 }
 void distortion(double* x,float& l,float& r){
 if(lastFactor!=factor){for(auto& ch:os){ch.outer={};ch.inner={};}lastFactor=factor;}
 double wet[2];
 bool sample=hold<=0;if(sample)hold+=holdPeriod;hold-=1;
 for(int c=0;c<2;c++){double a=p[3]==1?filter(c,x[c]):x[c];if(sample)held[c]=a;
 auto& ch=os[c];int lag=quality::latency(factor);
 ch.dry.push(x[c]);ch.held.push(held[c]);
 x[c]=ch.dry.at(lag);(c?r:l)=float(x[c]);
 auto transfer=[&](double v){return drivenShape(p,v,drive);};
 double shaped=factor>=2?ch.filtered(a,factor,transfer,mode==5||mode==6||mode==4):factor==1?transfer(a):.5*(transfer(a)+transfer(.5*(a+prev[c])));
 // Downsample intentionally uses a host-rate hold, including at Ultra.
 double y=p[2]==8?ch.held.at(lag):shaped;prev[c]=a;
 dc[c]+=dcPole*(y-dc[c]);y=(y-dc[c])*trim;
 tube[c]+=toneK*(y-tube[c]);if(mode==0)y=tube[c];
 voiceLow[c]+=lowPole*(y-voiceLow[c]);voiceTop[c]+=topPole*(y-voiceTop[c]);
 y=colourGain[0]*voiceLow[c]+colourGain[1]*(voiceTop[c]-voiceLow[c])+colourGain[2]*(y-voiceTop[c]);
 if(p[3]==2)y=filter(c,y);
 if(ramp==fadeSamples)bridgeWet[c]=lastWet[c]-y;
 wet[c]=lastWet[c]=y+bridgeWet[c]*double(ramp)/fadeSamples;
 }
 if(ramp)--ramp;
 driveMix.apply(x,wet[0],wet[1],p[8]*.01);
 }
 void voices(double* x,int n,double phase,BlendPower& power){
 if(n<=0)return;
 double y[2]{},sum[2]{};
 for(int j=0;j<n;j++){double pan=n==1?0:2.*j/(n-1)-1;
 double ms=12+pan*3+.025*p[4]*(j%2?-1:1)*(1-std::cos(2*pi*phase*(1+.11*pan)));
 for(int c=0;c<2;c++){double w=1+(c?pan:-pan)*.8;sum[c]+=w;y[c]+=w*delay[c].read(ms*.001*sr);}}
 power.apply(x,y[0]/sum[0],y[1]/sum[1],.01*p[6]);
 }
 void flux(double* x){
  int n=int(p[3]);
  if(activeVoices<0)activeVoices=n;
  if(n!=activeVoices){transition();activeVoices=n;}
  double old[]={x[0],x[1]};
  for(int c=0;c<2;c++)delay[c].put(x[c]);
  voices(x,n,phase,voiceMix);
  if(remaining){
   // If another edit arrives mid-fade, bridge from the last audible
   // sample rather than jumping back to a partially faded voice layout.
   voices(old,oldVoices,oldPhase,oldMix);
   if(bridgeLeft){
    for(int c=0;c<2;c++){
     if(bridgeLeft==bridgeLength)bridge[c]=lastFlux[c]-old[c];
     old[c]+=bridge[c]*double(bridgeLeft)/bridgeLength;
    }
    --bridgeLeft;
   }
   oldPhase+=p[2]/sr;
   for(int c=0;c<2;c++)x[c]+=(old[c]-x[c])*double(remaining)/span;
   --remaining;
  }
  for(int c=0;c<2;c++){lastFlux[c]=x[c];delay[2+c].put(x[c]);}
 double diff=0;for(int j=0;j<4;j++){double d=(1.7+j*1.3+p[7]*.01*(4+5*j))*.001*sr;
 double a=.5*(delay[2].read(d)+delay[3].read(d));diff+=(j%2?-1:1)*a*(.84+.16*std::sin(2*pi*slow+j*1.5));}
 diff*=.004*p[8];x[0]+=diff;x[1]-=diff;phase+=p[2]/sr;slow+=.09/sr;}
 void utility(double* x){
 double y[2];for(int c=0;c<2;c++){double a=p[2+c]?-x[c]:x[c];
 if(p[4]<19999)a=util[0].tick(filt[c][0],a);
 if(p[5]>20.01)a=util[1].tick(filt[c][1],a);y[c]=a;}
 // Keep the centre intact. Above unity add a diffuse side signal for
 // narrow sources. Keep the delay lines warm during width automation.
 double m=.5*(y[0]+y[1]),side=.5*(y[0]-y[1]);
 double target=.01*p[8];
 width=widthInit?width+widthK*(target-width):target;widthInit=true;
 midPower+=powerK*(m*m-midPower);sidePower+=powerK*(side*side-sidePower);
 double diffuse=widthHP.tick(widthState,m);
 for(int j=0;j<3;j++){
  auto& d=delay[j];double old=d.buf[d.pos];
  double a=j==0?0:(j==1?.58:-.49);
  double out=old-a*diffuse;d.buf[d.pos]=diffuse+a*out;
  if(++d.pos==int(d.buf.size()))d.pos=0;
  diffuse=out;
 }
 double extra=std::max(0.,width-1);
 double narrow=midPower/(midPower+6*sidePower+1e-16);
 double s=width*side+.46*extra*narrow*diffuse;
 double bassSafe=util[2].tick(filt[0][2],s);
 if(p[6])s=bassSafe;
 double l=(m+s)*(1-clip(p[9]*.01)),r=(m-s)*(1-clip(-p[9]*.01));
 if(returnMix.match&&!p[2]&&!p[3]){returnMix.apply(x,l,r,p[10]*.01);return;}
 // Linear interpolation keeps equal centre content unchanged at every mix.
 x[0]+=.01*p[10]*(l-x[0]);x[1]+=.01*p[10]*(r-x[1]);}
 double bank(double x,int group,int c){
 for(int j=7*group;j<7*group+7;j++){int i=2+7*j;if(p[i+5]||(eqSolo>=0&&eqSolo!=j))continue;
 for(int k=0;k<=(eqSolo==j?0:int(p[i+4]));k++)x=ec[j].stages[k].tick(eq[j][c][k],x);}return x;}
 void equalise(double* x){double l=bank(x[0],0,0),r=bank(x[1],0,1),m=bank((l+r)*.5,1,0),s=bank((l-r)*.5,2,0);
 if(eqSolo>=7&&eqSolo<14)s=0;if(eqSolo>=14)m=0;
 if(eqSolo<0&&(returnMix.match||returnMix.scale!=1))returnMix.apply(x,m+s,m-s,1);
 else{x[0]=m+s;x[1]=m-s;}}
 void multi(double* x,const double* ext){
 std::array<double,4> bands[2],keys[2];for(int c=0;c<2;c++){bands[c]=main[c].run(x[c],cross,int(p[11]));keys[c]=side[c].run(ext[c],cross,int(p[11]));}
 bool any=false,listen=false;for(int j=0;j<6;j++){any|=p[14+12*j+5]>.5;listen|=p[14+12*j+11]>.5;}
 double result[2]{},monitor[2]{},floating[2][2]{};
 for(int j=0;j<6;j++){
 int i=14+12*j;bool fl=j==0||j==5,external=p[i+7]>.5,enabled=p[i+6]<.5;int f=j==5;
 auto bp=detector[f];double peak=0;
 for(int c=0;c<2;c++){
 double raw=external?ext[c]:x[c];double split=fl?bp.tick(det[f][c],raw):(external?keys[c]:bands[c])[j-1];
 double keySignal=p[i+8]?raw:split;peak=std::max(peak,std::abs(keySignal));if(p[i+11])monitor[c]+=keySignal;
 if(fl)floating[f][c]=bp.tick(solo[f][c],x[c]);}
 double release=p[i+4]*p[9]*.00001;
 if(p[5])release*=.5+std::min(1.5,std::abs(gr[j])*.1);
 double k=peak>env[j]?attackK[j]:p[5]?1-std::exp(-1/(sr*release)):releaseK[j];env[j]+=k*(peak-env[j]);
 double over=(20*std::log10(env[j]+1e-10)-p[i+2]-p[6])*(p[12]?-1:1);
 double knee=p[13],excess=std::max(0.,over);
 if(knee>0&&std::abs(over)<knee*.5)excess=std::pow(over+.5*knee,2)/(2*knee);
 double range=p[i+1]*p[7]*.01;
 gr[j]=enabled?std::copysign(std::min(std::abs(range),excess*.75),range):0;
 double d=enabled?p[i]+gr[j]:0;
 if(fl){if(any&&p[i+5]){double gain=db(d);for(int c=0;c<2;c++)floating[f][c]*=gain;}}
 else if(!any||p[i+5]){double gain=db(d);for(int c=0;c<2;c++)result[c]+=bands[c][j-1]*gain;}}
 if(!any)for(int f=0;f<2;f++){int j=f*5,i=14+j*12;double d=p[i+6]?0:p[i]+gr[j];
 if(!bellValid[f]||bellDb[f]!=d){
  dynamicBell[f]=co(0,p[i+9],d,p[i+10],sr);bellDb[f]=d;bellValid[f]=true;
 }}
 for(int c=0;c<2;c++){
 for(int f=0;f<2;f++){int j=f*5,i=14+j*12;
 if(any){if(p[i+5])result[c]+=floating[f][c];}
 else result[c]=dynamicBell[f].tick(bell[f][c],result[c]);}
 }
 if(!any&&!listen&&(returnMix.match||returnMix.scale!=1))returnMix.apply(x,result[0],result[1],1,multiGain);
 else for(int c=0;c<2;c++)x[c]=listen?monitor[c]:result[c]*multiGain;
 }
 void tick(float& l,float& r,const V& target,double sl=0,double srIn=0){
 if(first||step==0)update(target);step=(step+1)%16;
 double x[]={l,r},ext[]={sl,srIn};
 switch(type){case 3:distortion(x,l,r);break;case 4:flux(x);break;case 5:utility(x);break;case 6:equalise(x);break;case 7:multi(x,ext);break;case 8:simple.process(x,p);break;default:time.process(x,p);break;}
 blend+=.002*((1-p[0])-blend);double g=outputGain;l=float(l+blend*(x[0]*g-l));r=float(r+blend*(x[1]*g-r));}
};
}

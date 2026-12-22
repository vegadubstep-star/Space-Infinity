// Source-level experiment using the actual C16 sample readers. No engine
// change. Compare the existing source-frame fade, a held-rate output-time
// fade, and the same existing loop geometry plus a new source transition.
#include "SampleFidelity.h"
#include "SampleDirectionFade.h"
#include <vector>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <numeric>
#include <array>
using infinity::sampleread::FidelityLoop;
using infinity::sampleread::FidelityReader;
using infinity::SampleDirectionFade;
constexpr double pi=3.14159265358979323846;
struct Stats { int samples=0;double energy=0,step=0,accel=0,stepSum=0;void add(float l,float r,float dl,float dr,float ddl,float ddr){++samples;energy+=.5*(double(l)*l+double(r)*r);const double d=std::max(std::abs(dl),std::abs(dr));step=std::max(step,d);stepSum+=d*d;accel=std::max(accel,double(std::max(std::abs(ddl),std::abs(ddr))));}};
void test(int rate,int src,int fixture,double milliseconds,double pitch,bool reverse,int mode){
 const int sr=4*rate,n=std::max(20,int(src*milliseconds*.001));const double step=pitch*src/sr*(reverse?-1:1);
 std::vector<float> left(n),right(n);
 for(int i=0;i<n;++i){const double t=double(i)/src,x=double(i)/n;
  // 0 smooth periodic control with matching derivative, 1 low-register
  // slowly evolving source with large endpoint mismatch, 2 independently
  // evolving stereo chirp/pitched transient (deliberate hard trims).
  if(fixture==0){left[i]=.62*std::sin(2*pi*2*x);right[i]=.55*std::sin(2*pi*2*x+.2);}
  else if(fixture==1){left[i]=.28*std::sin(2*pi*73*t)+.54*(2*x-1);right[i]=.22*std::sin(2*pi*109*t+.3)-.4*(2*x-1);}
  else {left[i]=.36*std::sin(2*pi*(173*t+870*t*t))+.19*std::cos(2*pi*53*t)+.23*(2*x-1);right[i]=.28*std::sin(2*pi*(237*t+410*t*t)+.5)+.22*std::cos(2*pi*91*t)-.2*(2*x-1);}
 }
 FidelityLoop loop;SampleDirectionFade fade;
 // Mode 1 is fixed at note-on; varying fade with instantaneous pitch
 // would modulate loop length and cause a moving seam.
 const double fadeFrames=src*.0015*(mode==1?std::max(1.,pitch):1.);
 double position=reverse?n-1:0;
 const int warm=int(sr*.05),samples=int(sr*.28);int lastWrap=-10000000;
 // Common offline lowpass/decimation proxy (not the JUCE IIR).
 constexpr int nt=65,mid=(nt-1)/2;std::array<double,nt> h{},rl{},rr{};std::array<bool,nt> seam{};
 double sum=0;for(int j=0;j<nt;++j){const double x=j-mid,c=.225;h[j]=c*(x==0?1.:std::sin(pi*c*x)/(pi*c*x))*(.42-.5*std::cos(2*pi*j/(nt-1))+.08*std::cos(4*pi*j/(nt-1)));sum+=h[j];}for(auto& v:h)v/=sum;
 Stats proxySeam,proxyInterior,proxyAll;double oldPL=0,oldPR=0,dpL=0,dpR=0;
 Stats around,other,all;float oldL=0,oldR=0,dl0=0,dr0=0;int wraps=0;
 // Score corresponding full output samples only at 4x synthesis rate.
 // No claim about a native host output filter.
 for(int i=0;i<warm+samples;++i){
  const auto expected=position;auto v=loop.read(left.data(),right.data(),0,n-1,position,fadeFrames,reverse,std::abs(step));
  const bool wrapped=expected!=position;
  if(wrapped){++wraps;lastWrap=i;if(mode==2&&!loop.smooth)fade.begin(sr);}
  if((mode==3||mode==4)&&!loop.smooth&&pitch>1.){
   // Keep identical read cursor, overlap length and wrap period; widen
   // only the seam transition using bounded extension of the two source
   // endpoints. Clamps are evaluated by the same 16-tap reader.
   // x is signed source progress across the wrap, in travel direction.
   const double overlap=std::clamp(src*.0015,0.,(n-1)*.45);
   const double span=std::max(1.,n-1-overlap);
   const double finish=reverse?0.:n-1.,begin=reverse?n-1-overlap:overlap;
   const double dir=reverse?-1.:1.;
   // Keep legacy overlap wholly covered; distribute extra width on both
   // sides instead of changing loop period. Do not overlap adjacent seams.
   const double width=std::max(overlap,std::min(src*.0015*pitch,span*.75));
   const double pre=(width+overlap)*.5,post=(width-overlap)*.5;
   const double before=(position-finish)*dir,after=(position-begin)*dir;
   if((before<=0&&before>=-pre)||(after>=0&&after<=post)){
     const double x=(before<=0&&before>=-pre)?before:after;
     const double t=std::clamp((x+pre)/width,0.,1.);
     const float g=float(.5-.5*std::cos(pi*t));
     const auto read=[&](double pos){
       auto z=FidelityReader::stereo(left.data(),right.data(),0,n-1,pos,std::abs(step));
       if(mode==4&&(pos<0||pos>n-1)){
        const double boundary=pos<0?0.:n-1.;
        const double inward=pos<0?1.:-1.;
        // Estimate local endpoint derivative on the actual bandlimited
        // reader. Extend with C1 decelerating slope, bounded by the
        // terminal voltage and slope, over a short output-time interval.
        const double dx=std::max(.02,std::abs(step)*.125);
        const auto q=FidelityReader::stereo(left.data(),right.data(),0,n-1,boundary+inward*dx,std::abs(step));
        const double distance=std::abs(pos-boundary);
        const double slope=std::max(std::abs(z[0]-q[0]),std::abs(z[1]-q[1]))/dx;
        const double magnitude=std::max({std::abs(z[0]),std::abs(z[1]),std::abs(q[0]),std::abs(q[1])});
        const double len=std::max(dx,std::min(std::abs(step)*sr*.00028,slope>1.e-15?3*.17*std::max(magnitude,2*slope*std::abs(step))/slope:width));
        const double r=std::min(1.,distance/len);
        const float k=float(len*r*(1-r+r*r/3)/dx);
        z[0]+=k*(z[0]-q[0]);z[1]+=k*(z[1]-q[1]);
       }
       return z;
     };
     const auto a=read(finish+dir*x),b=read(begin+dir*x);
     v={a[0]+g*(b[0]-a[0]),a[1]+g*(b[1]-a[1])};
   }
  }
  if(mode==2){float m=(v[0]+v[1])*.5f,s=(v[0]-v[1])*.5f;fade.process(m,s);v={m+s,m-s};}
  const float dl=v[0]-oldL,dr=v[1]-oldR;
  const double distance=std::min(position,double(n-1)-position)/std::abs(step);
  const bool window=(i-lastWrap<=int(sr*.0018))||(distance<=int(sr*.0018));
  rl[i%nt]=v[0];rr[i%nt]=v[1];seam[i%nt]=window;
  if(i%4==0&&i>=nt-1){double pl=0,pr=0;int at=i%nt;for(int j=0;j<nt;++j){pl+=h[j]*rl[at];pr+=h[j]*rr[at];if(--at<0)at=nt-1;}
   const double a=pl-oldPL,b=pr-oldPR;if(i>=warm+mid){proxyAll.add(pl,pr,a,b,a-dpL,b-dpR);(seam[(i-mid)%nt]?proxySeam:proxyInterior).add(pl,pr,a,b,a-dpL,b-dpR);}oldPL=pl;oldPR=pr;dpL=a;dpR=b;}
  if(i>=warm){all.add(v[0],v[1],dl,dr,dl-dl0,dr-dr0);
   // Interior excludes both sides of wrap by an output-time guard.
   (window?around:other).add(v[0],v[1],dl,dr,dl-dl0,dr-dr0);
  }
  oldL=v[0];oldR=v[1];dl0=dl;dr0=dr;position+=step;
 }
 const double effectiveFade=std::clamp(fadeFrames,0.,(n-1)*.45);
 const double effectiveSpan=loop.smooth?n:std::max(1.,n-1-effectiveFade);
 std::cout<<rate<<','<<src<<','<<fixture<<','<<milliseconds<<','<<pitch<<','<<reverse<<','<<mode<<','<<loop.smooth<<','<<effectiveFade/std::abs(step)/sr*1000<<','<<effectiveSpan/std::abs(step)/sr*1000<<','<<wraps<<','<<around.samples<<','<<other.samples<<','<<std::sqrt(all.energy/all.samples)<<','<<around.step<<','<<other.step<<','<<around.accel<<','<<other.accel<<','<<std::sqrt(around.stepSum/std::max(1,around.samples))<<','<<std::sqrt(other.stepSum/std::max(1,other.samples))<<','<<proxySeam.samples<<','<<proxyInterior.samples<<','<<std::sqrt(proxyAll.energy/proxyAll.samples)<<','<<proxySeam.step<<','<<proxyInterior.step<<','<<proxySeam.accel<<','<<proxyInterior.accel<<'\n';
}
int main(){
 FidelityReader::prepare();std::cout<<std::setprecision(10)<<"rate,source_rate,fixture,loop_ms,pitch_ratio,reverse,mode,smooth,fade_output_ms,period_output_ms,wraps,seam_samples,interior_samples,rms,seam_max_step,interior_max_step,seam_max_accel,interior_max_accel,seam_rms_step,interior_rms_step,proxy_seam_samples,proxy_interior_samples,proxy_rms,proxy_seam_max_step,proxy_interior_max_step,proxy_seam_max_accel,proxy_interior_max_accel\n";
 for(auto rate:{44100,48000,96000})for(auto src:{44100,48000})for(auto fixture:{0,1,2})
 for(auto ms:{10.,70.,190.})for(auto pitch:{.5,1.,2.,4.,8.})for(auto reverse:{false,true})for(auto mode:{0,1,2,3,4})test(rate,src,fixture,ms,pitch,reverse,mode);
}

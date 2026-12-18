#include "../Source/MusicalTail.h"
#include <iostream>
#include <cmath>
#include <stdexcept>
void need(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
int main(){try{
 for(int sr:{44100,48000,96000,192000,384000})for(float seconds:{.006f,.2f,2.f,12.f}){
   infinity::MusicalTail release;
   const float start=.7f;
   float p=start;const int n=int(std::ceil(double(sr)*seconds));
   for(int j=0;j<n+2;++j){
     const float x=release.next(p,seconds,sr,-.5f);
     need(std::isfinite(x)&&x>=0&&x<=p,"Release must be finite and monotone");
     if(j==0)need(start-x<.02,"Release onset discontinuity");
     if(j==n/2)need(x>start*.08&&x<start*.25,"Release midpoint not musical");
     p=x;
   }
   need(p==0,"Release must reach exact zero");
 }
 for(int n:{2,1200,4000}){
   float p=1;for(int i=n;i>0;--i){float x=infinity::pressureFadeGain(i,n);need(x<=p&&x>=0,"Budget fade reverses");p=x;}
   need(p==0,"Budget fade endpoint");
 }
 // Test gain reserve and fundamental enhancement without a spectral FX path.
 double base=0,body=0,third=0;
 for(int i=0;i<4096;++i){double phase=6.283185307179586*i/4096;float x=float(std::sin(phase));
   float y=infinity::subBody(x);need(std::abs(y)<=1.000001,"Sub shaper overshoot");
   base+=x*x;body+=y*x;third+=y*std::sin(3*phase);
 }
 need(body/base>1.02&&body/base<1.05,"Sub fundamental support incorrect");
 need(std::abs(third/body)>.02&&std::abs(third/body)<.04,"Sub harmonic balance incorrect");
 need(infinity::subVoltage(1,0)>1&&infinity::mainVoltageHeadroom(1,0)==1,"Solo sub not preserved");
 need(infinity::subVoltage(1,1)<.8&&infinity::mainVoltageHeadroom(1,1)<.75,"Mixed voltage headroom missing");
 need(infinity::subGainTarget(.8f,false)==0,"Disabled sub must be silent");
 std::cout<<"Musical release 44.1–384 kHz, 6 ms–12 s, pressure fade and sub fundamental/third harmonic PASS\n";
 return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

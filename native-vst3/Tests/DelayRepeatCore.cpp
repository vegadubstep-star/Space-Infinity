#include "../Source/DelayRepeatShaper.h"
#include <iostream>
#include <stdexcept>
void need(bool x,const char* reason){if(!x)throw std::runtime_error(reason);}
int main(){try{int cases=0;for(double sr:{44100.,48000.,192000.,384000.,768000.}){
 studio::DelayRepeatShaper s;s.prepare(sr);s.configure({0,.03f,.06f,.4f});s.noteOn();
 for(int i=0;i<int(sr*.4);++i){const float a=float(std::sin(i*.2))*.3f,b=float(std::cos(i*.12))*.2f;const auto y=s.process(a,b,float(sr*.1),float(sr*.15),2,.4f);need(y[0]==a&&y[1]==b,"Default Off changes audio");}++cases;
 for(int mode:{1,2,3}){s.prepare(sr);s.configure({mode,.03f,.06f,.4f});s.noteOn();double l=0,r=0,tail=0,pre=0;for(int i=0;i<int(sr*.3);++i){auto y=s.process(1,1,float(sr*.1),float(sr*.15),1,0);need(std::isfinite(y[0])&&std::isfinite(y[1]),"nonfinite repeat shape");const double t=i/sr;if(t>.05&&t<.095)pre+=std::abs(y[0])+std::abs(y[1]);if(t>.101&&t<.11)l+=y[0]*y[0];if(t>.16&&t<.17)r+=y[1]*y[1];if(t>.22)tail+=std::abs(y[0])+std::abs(y[1]);}need(l>1&&r>1&&tail<1.e-5,"independent repeat lengths fail to open/close");need(pre<1.e-5,"wet onset leaks before delay");++cases;}
 // The wet gate must not chop a held non-zero waveform at its opening.
 s.prepare(sr);s.configure({1,.03f,.03f,.4f});s.noteOn();float previous=0,maxStep=0;for(int i=0;i<int(sr*.16);++i){const auto y=s.process(1,1,float(sr*.1),float(sr*.1),1,0);if(i>int(sr*.095))maxStep=std::max(maxStep,std::abs(y[0]-previous));previous=y[0];}need(maxStep<.09f,"repeat gate opens with a discontinuity");++cases;
 // Ping pong R gets the first repeat even with feedback at zero.
 s.prepare(sr);s.configure({1,.015f,.015f,.1f});s.noteOn();double l=0,r=0;for(int i=0;i<int(sr*.3);++i){auto y=s.process(1,1,float(sr*.08),float(sr*.09),2,0);const auto t=i/sr;if(t>.081&&t<.09)l+=y[0];if(t>.171&&t<.18)r+=y[1];}need(l>1&&r>1,"ping pong first right repeat lost");++cases;
 // Shape changes crossfade back to exact bypass.
 s.configure({0,.015f,.015f,.1f});for(int i=0;i<int(sr*.1);++i)s.process(.1f,-.2f,float(sr*.08),float(sr*.09),2,0);const auto bypass=s.process(.1f,-.2f,100,100,1,0);need(bypass[0]==.1f&&bypass[1]==-.2f,"Off fails to return to exact bypass");++cases;
 }std::cout<<cases<<" delay repeat cases passed: rates, exact Off, L/R lengths, three shapes and ping pong\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

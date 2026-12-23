#include "SustainLoopExit22.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace infinity::sampleread;
int main(){
 FidelityReader::prepare();
 unsigned cases=0;
 for(int n:{2,3,4,15,16,64,1024,4096})for(bool rev:{false,true})for(double step:{.03125,.25,1.,4.,8.})for(int mode:{0,1,2}){
  std::vector<float> l(n),r(n);for(int i=0;i<n;++i){l[i]=float(2.*i/(n-1)-1.)*.5f;r[i]=-.7f*l[i];}
  int a=0,b=n-1;const double signedStep=rev?-step:step,sr=192000;
  double pos=rev?double(a)+.1:double(b)-.1;
  FidelityLoop old;SustainLoopExit state;
  old.read(l.data(),r.data(),a,b,pos,72.,rev,step);state.remember(true);pos+=signedStep;
  for(int i=0;i<512;++i){
    if(i==5&&mode==1){state.reset();assert(!state.wasLooping&&state.remaining==0);}
    if(i==9&&mode==2&&n>3){++a;state.reset();}
    auto target=FidelityReader::stereo(l.data(),r.data(),0,n-1,pos,step);
    float g=endFade(pos,0,n-1,signedStep,sr*.0015);for(auto& y:target)y*=g;
    auto x=state.release(old,l.data(),r.data(),a,b,pos,72.,rev,signedStep,sr,target,0,n-1);
    assert(std::isfinite(x[0])&&std::isfinite(x[1]));
    if(i>=300||mode==1&&i>=5||mode==2&&i>=9)assert(x==target);
    pos+=signedStep;
  }
  // A new note gets fresh cold state, so no shadow/residual can cross reuse.
  state={};assert(!state.wasLooping&&state.remaining==0);++cases;
 }
 printf("lifecycle cases=%u; 512 frames each; reset, trim change, short region, EOF/reverse; finite and exact after retirement/reset\n",cases);
}

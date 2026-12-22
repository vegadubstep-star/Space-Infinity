#pragma once
#include "SignatureVoicing.h"
#include "AnalogueCircuit.h"
#include "StereoCircuitKernels.h"
#include <cstdint>
#include <cstring>
namespace infinity::filterbank {
// Test-only persistent hot bank. One stereo pair per slot, 24 independent
// note histories, no allocations. Frame mask keeps inactive slots frozen.
// Bank must be canonical before activation; a native integration must sync
// resets, old nonlinear/mono/sample fallback, and host-state transitions.
constexpr int notes=24,channels=2*notes;
struct alignas(64) State {
    alignas(32) float preDc[channels]{},bass[channels]{},onePole[channels]{};
    alignas(32) double z1[channels]{},z2[channels]{},z3[channels]{},z4[channels]{};
};
struct alignas(64) Frame {
    alignas(32) float audio[channels]{},amount[channels]{},onePole[channels]{},res[channels]{},cutoff[channels]{};
    alignas(32) double g[channels]{},damp[channels]{},recip[channels]{},cascadeRecip[channels]{};
    uint32_t mask=0;
};
void vector(State& state,Frame& frame,int mode,const SignatureCoefficients& c) noexcept;
inline void scalar(State& v,Frame& f,int mode,const SignatureCoefficients& c) noexcept{
 for(int n=0;n<notes;n++) if(f.mask&(1u<<n)){
   const int j=2*n;float mid=f.audio[j],side=f.audio[j+1];const float amount=f.amount[j];
   if(amount>0){
      float lr[]{mid+side,mid-side};
      for(int lane=0;lane<2;lane++){
        const int i=j+lane;const float x=lr[lane],t=std::clamp(x,-4.f,4.f),sq=t*t,delta=sq*(.035f-.095f*t)/(1+.45f*sq);
        v.preDc[i]+=c.dc*(delta-v.preDc[i]);lr[lane]+=amount*(delta-v.preDc[i]+.028f*x);
      }
      mid=.5f*(lr[0]+lr[1]);side=.5f*(lr[0]-lr[1]);
   }
   float result[]{mid,side};
   for(int lane=0;lane<2;lane++){
     int i=j+lane;
     if(mode==0){v.onePole[i]+=f.onePole[i]*(result[lane]*(1+f.res[i]*.7f)-v.onePole[i]);result[lane]=v.onePole[i];}
     else {
       const double x=result[lane],g=f.g[i],band=(v.z1[i]+g*(x-v.z2[i]))*f.recip[i],low=v.z2[i]+g*band;
       v.z1[i]=2*band-v.z1[i];v.z2[i]=2*low-v.z2[i];result[lane]=mode==2?float(x-f.damp[i]*band-low):mode==3?float(band):float(low);
       if(mode==4){const double y=result[lane],b=(v.z3[i]+g*(y-v.z4[i]))*f.cascadeRecip[i],l=v.z4[i]+g*b;
          v.z3[i]=2*b-v.z3[i];v.z4[i]=2*l-v.z4[i];result[lane]=float(l);}
     }
   }
   if(amount>0){
      if(mode==0||mode==1||mode==4){
         const float wet=amount*.125f*std::clamp(f.res[j]/.95f,0.f,1.f)*std::clamp((f.cutoff[j]-60.f)/180.f,0.f,1.f);
         for(int k=0;k<2;k++){const int i=j+k;v.bass[i]+=c.bass*(result[k]-v.bass[i]);result[k]+=wet*v.bass[i];}
      }else v.bass[j]=v.bass[j+1]=0;
   }
   f.audio[j]=result[0];f.audio[j+1]=result[1];
 }
}
}

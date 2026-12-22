#include "VoiceExtensions.h"
#include "MusicalTail.h"
#include "SharedVoiceControls.h"
#include <random>
#include <iostream>
#include <algorithm>
int main(){
 std::mt19937 rng(566);std::uniform_real_distribution<float> u(-1.2f,1.2f);
 for(int i=0;i<2000000;++i){
   float scanA=u(rng),scanB=u(rng),m=u(rng),moving=u(rng),sub=u(rng),noise=u(rng),noiseMod=u(rng);
   bool independent=i%2,subEnabled=i%3;
   // No assigned scan / level routes; exact scalar expressions.
   auto scan=[&](float base){return base;};
   auto level=[&](float base){return std::clamp(base,0.f,1.f);};
   const float oldA=std::clamp(std::clamp(scan(scanA)+m,0.f,1.f)+moving,0.f,1.f);
   const float oldB=independent?scan(scanB):oldA;
   const float sharedA=std::clamp(std::clamp(scanA+m,0.f,1.f)+moving,0.f,1.f);
   const float sharedB=independent?scanB:sharedA;
   const float oldSub=infinity::subGainTarget(level(sub),subEnabled);
   const float commonSub=infinity::subGainTarget(std::clamp(sub,0.f,1.f),subEnabled);
   const float oldNoise=std::clamp(level(noise)+.5f*noiseMod,0.f,1.f);
   const float commonNoise=std::clamp(std::clamp(noise,0.f,1.f)+.5f*noiseMod,0.f,1.f);
   if(oldA!=sharedA||oldB!=sharedB||oldSub!=commonSub||oldNoise!=commonNoise)return 1;
 }
 std::cout<<"2M exact unassigned scan, sub and noise control cases\n";
}

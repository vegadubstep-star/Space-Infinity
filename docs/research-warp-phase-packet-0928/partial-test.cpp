#include "SharedVoiceControls.h"
#include <random>
#include <cstdio>
#include <cstring>
int main(){
 std::mt19937 rng(5571);std::uniform_real_distribution<float> u(0,1),b(-1,1);
 auto exact=[](float a,float b){return std::memcmp(&a,&b,4)==0;};
 for(int i=0;i<1000000;i++){
   infinity::VoiceControlInputs in{u(rng),u(rng),1.f,u(rng),u(rng),u(rng),u(rng)*.04f,u(rng),u(rng),u(rng),u(rng)*.95f,u(rng),u(rng),u(rng),48000.};
   std::array<float,28> local{},shared{};
   for(int j:{8,10,11,12,13,2,23,26,27})local[j]=b(rng);
   bool rev=i%2;
   auto old=infinity::SharedVoiceControls::prepare(in,local,rev),common=infinity::SharedVoiceControls::prepare(in,shared,rev);
   auto mix=std::clamp(in.mix+.4f*local[8],0.f,1.f);
   auto zero=mix+0.f*((rev?1.f:0.f)-mix);
   auto gains=infinity::bodyMixer(zero,in.oscGainA,in.oscGainB,in.density);
   if(!exact(old.attack,common.attack)||!exact(old.attackStep,common.attackStep)||!exact(old.sustain,common.sustain)||!exact(old.decayStep,common.decayStep)||
      !exact(old.releaseBound,common.releaseBound)||!exact(old.baseMix,mix)||!exact(old.synthMix.a,gains.a)||!exact(old.synthMix.b,gains.b)||
      !exact(old.widthA,std::clamp(in.widthA+.5f*local[12],0.f,1.f))||
      !exact(old.widthB,std::clamp(in.widthB+.5f*local[13],0.f,1.f))||
      !exact(old.resonance,std::clamp(in.resonance+.4f*local[10],0.f,.95f)))return 1;
 }
 puts("1000000 exact randomized shared-control field/mixer checks (noise handled on original per-note path)");
}

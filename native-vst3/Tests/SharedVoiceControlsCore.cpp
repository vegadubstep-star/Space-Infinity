#include "SharedVoiceControls.h"
#include "PreparedNoteKinetics.h"
#include <random>
#include <chrono>
#include <iostream>
#include <string>
using namespace infinity;
struct VoiceResults{float attack,release,attackStep,sustain,decayStep,detune,mix,widthA,widthB,resonance,ga,gb;};
VoiceResults original(const VoiceControlInputs& in,const std::array<float,28>& m,bool declick,bool sub,bool sample,bool reverse,float transition,float morph) noexcept {
    const float attack=std::clamp(m[4]==0?in.attack:in.attack*std::exp2(m[4]*3),0.f,in.ampScale);
    const float modulatedRelease=m[9]==0?in.release:in.release*std::exp2(m[9]*2);
    const float release=declick?std::max(sub?.006f:.0015f,std::clamp(modulatedRelease,0.f,in.ampScale)):std::clamp(modulatedRelease,0.f,in.ampScale);
    const float attackStep=m[4]==0.0f?in.attackStep:float(1.0/std::max(1.0,double(attack)*in.sampleRate));
    const float sustain=std::clamp(in.sustain+.5f*m[16],0.f,1.f);
    const float decayStep=m[15]==0?in.decayStep:in.decayStep/std::exp2(m[15]*2);
    const float detune=std::clamp(in.smoothedDetune+.02f*m[2],0.f,.04f);
    const float base=std::clamp(in.mix+.4f*m[8],0.f,1.f);
    const float mix=base+transition*((reverse?1-morph:morph)-base);
    const auto body=bodyMixer(mix,in.oscGainA,in.oscGainB,sample?0.f:in.density);
    return {attack,release,attackStep,sustain,decayStep,detune,mix,std::clamp(in.widthA+.5f*m[12],0.f,1.f),std::clamp(in.widthB+.5f*m[13],0.f,1.f),std::clamp(in.resonance+.4f*m[10],0.f,.95f),body.a,body.b};
}
VoiceResults updated(const VoiceControlInputs& in,const SharedVoiceControls& c,bool declick,bool sub,bool sample,bool reverse,float transition,float morph)noexcept{
    const float mix=c.baseMix+transition*((reverse?1-morph:morph)-c.baseMix);
    const auto b=transition==0?(sample?c.sampleMix:c.synthMix):bodyMixer(mix,in.oscGainA,in.oscGainB,sample?0.f:in.density);
    return {c.attack,c.release(declick,sub),c.attackStep,c.sustain,c.decayStep,c.detune,mix,c.widthA,c.widthB,c.resonance,b.a,b.b};
}
float sum(const VoiceResults& r){return r.attack+r.release+r.attackStep+r.sustain+r.decayStep+r.detune+r.mix+r.widthA+r.widthB+r.resonance+r.ga+r.gb;}
template<bool Shared> double bench(int mode,int voices=24,int iterations=400000){
    const VoiceControlInputs in{.04f,6.2f,12.f,.0001f,.7f,.0002f,.031f,.5f,.9f,.8f,.2f,.8f,.7f,.6f,192000.};
    std::array<std::array<float,28>,24> per{};std::array<float,28> common{};
    for(int v=0;v<24;++v)for(int j=0;j<28;++j)per[v][j]=mode==2?float(v+j)*.001f:0.f;
    volatile float sink=0;
    const auto start=std::chrono::steady_clock::now();
    for(int n=0;n<iterations;++n){
      if(mode==1)for(int j:{4,9,15,16,2,8,12,13,10})common[j]=.001f*float((n+j)%1000);
      const bool local=mode==2&&n%7!=0; // changing route state for measurement
      SharedVoiceControls c;
      if constexpr(Shared)if(!local)c=SharedVoiceControls::prepare(in,common);
      for(int v=0;v<voices;++v){
       VoiceResults a;
       if constexpr(Shared)a=local?updated(in,SharedVoiceControls::prepare(in,per[v]),true,v%2,v%3==0,false,0,0):updated(in,c,true,v%2,v%3==0,false,0,0);
       else a=original(in,local?per[v]:common,true,v%2,v%3==0,false,0,0);
       // Consume every value without changing the inputs or adding shared memory.
       sink+=sum(a);
      }
    }
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(int argc,char** argv){
 std::mt19937 rng(23444);std::uniform_real_distribution<float> u(0,1);
 for(int n=0;n<2000000;++n){
   VoiceControlInputs in{u(rng),9*u(rng),12.f,u(rng),u(rng),u(rng),.04f*u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),192000.};
   std::array<float,28> m{};if(n%3)for(float& a:m)a=u(rng)*2-1;
   bool declick=n%2,sub=n%3,sample=n%5==0,reverse=n%7;
   float transition=n%4==0?u(rng):0.f,morph=transition>0?u(rng):0;
   auto a=original(in,m,declick,sub,sample,reverse,transition,morph);auto b=updated(in,SharedVoiceControls::prepare(in,m,reverse),declick,sub,sample,reverse,transition,morph);
   if(a.attack!=b.attack||a.release!=b.release||a.attackStep!=b.attackStep||a.sustain!=b.sustain||a.decayStep!=b.decayStep||a.detune!=b.detune||a.mix!=b.mix||a.widthA!=b.widthA||a.widthB!=b.widthB||a.resonance!=b.resonance||a.ga!=b.ga||a.gb!=b.gb){std::cerr<<"Mismatch "<<n<<"\n";return 1;}
 }
 std::cout<<"2M exact shared vs per-voice controls, disabled/moving/local and transition cases\n";
 for(int k=0;k<1000000;++k){
    VoiceControlInputs in{u(rng),9*u(rng),12.f,u(rng),u(rng),u(rng),.04f*u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),u(rng),48000.};
    std::array<float,28> m{},zero{};m[2]=2*u(rng)-1;m[23]=2*u(rng)-1;
    bool sub=k%2,reverse=k%3,declick=k%5,sample=k%7==0;float tr=k%11==0?u(rng):0,morph=u(rng);
    auto a=original(in,m,declick,sub,sample,reverse,tr,morph);auto b=updated(in,SharedVoiceControls::prepare(in,zero,reverse),declick,sub,sample,reverse,tr,morph);
    b.detune=std::clamp(in.smoothedDetune+.02f*m[2],0.f,.04f);
    if(a.attack!=b.attack||a.release!=b.release||a.attackStep!=b.attackStep||a.sustain!=b.sustain||a.decayStep!=b.decayStep||a.detune!=b.detune||a.mix!=b.mix||a.widthA!=b.widthA||a.widthB!=b.widthB||a.resonance!=b.resonance||a.ga!=b.ga||a.gb!=b.gb)return 4;
 }std::cout<<"1M exact partial controls with independent local detune/scan\n";
 // 32k randomized attack/decay/sustain/release trajectories at
 // 48/96/192 kHz, variable attack per sample; prepared packet plus
 // exact override of only the consumed attack step.
 for(int k=0;k<32000;++k){
    const double sr=(k%3==0?48000.:k%3==1?96000.:192000.);
    const float timing=.6f+u(rng),attack=.00002f+.002f*u(rng),release=.002f+.02f*u(rng),
        ampScale=12.f,decayStep=.001f+.01f*u(rng),hold=k%2?.00003f:0.f,sustain=u(rng);
    const bool sub=k%2,declick=k%3;
    const auto p=PreparedNoteKinetics::make(sr,timing,attack,release,ampScale,decayStep,hold,declick,8.f,.01f,.1f,.1f,0.f);
    AnalogueEnvelope a,b;
    for(int i=0;i<256;++i){
       const bool released=i>=120+k%100;const float m=(u(rng)*2-1);
       const float va=std::clamp(attack*std::exp2(m*3),0.f,ampScale);
       const float releaseBound=std::clamp(release,0.f,ampScale);
       const float vr=declick?std::max(sub?.006f:.0015f,releaseBound):releaseBound;
       const float ca=.5f*u(rng),cd=.5f*u(rng),cr=.5f*u(rng);
       const float x=a.next(released,sr,std::min(ampScale,va*timing),
           std::clamp(float(1.0/(decayStep*sr))*timing,.005f,8.f),sustain,
           std::min(ampScale,vr*timing),hold*timing,ca,cd,cr);
       const bool need=!released&&b.stage==0;
       const auto times=need?p.ampWithAttack(sub,va,ampScale,sr):p.amp[size_t(sub)];
       const float y=b.nextPrepared(released,sr,sustain,ca,cd,cr,times);
       if(x!=y||a.stage!=b.stage||a.phase!=b.phase)return 5;
    }
 }
 std::cout<<"8,192,000 exact prepared attack override/envelope samples with moving attack, hold and release\n";
 if(argc>1&&std::string(argv[1])=="poly"){
   for(int count:{1,2,3,4,8,16,24})for(int mode:{0,1})for(int rep=0;rep<3;++rep){
     double a,b;if(rep%2){b=bench<true>(mode,count,150000);a=bench<false>(mode,count,150000);}else{a=bench<false>(mode,count,150000);b=bench<true>(mode,count,150000);}
     std::cout<<count<<","<<mode<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";
   }return 0;
 }
 if(argc>1)for(int mode=0;mode<3;++mode)for(int rep=0;rep<5;++rep){
   double x,y;if(rep%2){y=bench<true>(mode);x=bench<false>(mode);}else{x=bench<false>(mode);y=bench<true>(mode);}
   std::cout<<mode<<","<<rep<<","<<x<<","<<y<<","<<100*(1-y/x)<<"\n";
 }
}


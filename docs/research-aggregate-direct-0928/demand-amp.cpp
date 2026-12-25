#include "LocalAmpTimes.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <cstring>
int main(){
 std::mt19937 rng(9028);std::uniform_real_distribution<float> u(0,1);
 unsigned long long counts[5]{},skipDecay=0,skipRelease=0;
 for(double sr:{48000.,96000.,192000.})for(int seq=0;seq<500;++seq){
    float scale=seq%2?8.f:2.f,baseAttack=.0003f+.002f*u(rng),baseRelease=.005f+.012f*u(rng);
    float baseDecay=float(1/(sr*(.005+.007*u(rng)))),hold=seq%3?.001f:0.f,timing=.9f+.2f*u(rng);
    bool sub=seq%2,declick=seq%3;float minR=sub?.006f:.0015f;
    bool la=seq&1,ld=seq&2,lr=seq&4;
    auto p=infinity::PreparedNoteKinetics::make(sr,timing,baseAttack,baseRelease,scale,baseDecay,hold,declick,1,.01f,.04f,.3f,0);
    AnalogueEnvelope a,b;
    const int releaseN=int(sr*(.022+.007*u(rng))),total=releaseN+int(.045*sr);
    for(int i=0;i<total;++i){
       bool released=i>=releaseN;
       float attack=la?std::clamp(baseAttack*std::exp2(.8f*u(rng)),0.f,scale):baseAttack;
       float ds=ld?baseDecay/std::exp2(u(rng)*.4f):baseDecay;
       float release=lr?baseRelease*std::exp2(u(rng)*.4f):baseRelease;
       release=declick?std::max(minR,std::clamp(release,0.f,scale)):std::clamp(release,0.f,scale);
       float sustain=.4f+.4f*u(rng);
       const bool needD=!released&&b.stage==1,needR=released||b.stage==3;
       const float demandD=needD?ds:baseDecay,demandR=needR?release:p.voiceRelease[sub];
       skipDecay+=ld&&!needD;skipRelease+=lr&&!needR;
       auto t=infinity::withLocalAmpTimes(p,sub,attack,demandD,demandR,scale,sr,la&&!released&&b.stage==0,ld&&needD,lr&&needR);
       ++counts[released?3:b.stage];
       float aa=a.next(released,sr,std::min(scale,attack*timing),std::clamp(float(1.0/(ds*sr))*timing,.005f,8.f),sustain,std::min(scale,release*timing),hold*timing,.1f,-.2f,.3f);
       float bb=b.nextPrepared(released,sr,sustain,.1f,-.2f,.3f,t);
       assert(std::memcmp(&aa,&bb,sizeof aa)==0&&a.stage==b.stage&&a.phase==b.phase&&a.level==b.level);
    }
 }
 std::printf("exact outputs and stage/phase/level; attack=%llu decay=%llu sustain=%llu release=%llu hold=%llu\n",counts[0],counts[1],counts[2],counts[3],counts[4]);
 std::printf("unused local decay=%llu release=%llu\n",skipDecay,skipRelease);
 for(auto n:counts)assert(n>0);
}

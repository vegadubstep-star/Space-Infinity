#include "ExactAttackKinetics.h"
#include <random>
#include <bit>
#include <iostream>
#include <cassert>
template<class T> bool eq(T a,T b){return std::bit_cast<std::array<unsigned char,sizeof(T)>>(a)==std::bit_cast<std::array<unsigned char,sizeof(T)>>(b);}
bool times(const AnalogueEnvelope::PreparedTimes& a,const AnalogueEnvelope::PreparedTimes& b){
 return eq(a.attackStep,b.attackStep)&&eq(a.decayStep,b.decayStep)&&eq(a.releaseStep,b.releaseStep)&&eq(a.holdStep,b.holdStep)&&a.hasHold==b.hasHold;
}
bool same(const infinity::PreparedNoteKinetics& a,const infinity::PreparedNoteKinetics& b){
 if(!eq(a.timing,b.timing)||!eq(a.voiceAttack,b.voiceAttack)||!times(a.filter,b.filter))return false;
 for(int i=0;i<2;++i)if(!eq(a.voiceRelease[i],b.voiceRelease[i])||!eq(a.tailRelease[i],b.tailRelease[i])||!times(a.amp[i],b.amp[i]))return false;
 return true;
}
int main(){
 std::mt19937 r(397172);std::uniform_real_distribution<float> t(.72f,1.28f),time(0,80),attack(-.01f,80),de(.005f,8),filter(0,8);
 uint64_t count=0;
 for(double sr:{176400.,192000.,384000.})for(int n=0;n<10000;++n){
  float timing=t(r),a=std::max(.001f,attack(r)),release=std::max(.006f,time(r));
  float d=float(1/(double(de(r))*sr)),hold=filter(r),fa=filter(r),fd=filter(r),fr=filter(r),fh=filter(r);
  auto original=infinity::PreparedNoteKinetics::make(sr,timing,a,release,60.f,d,hold,true,60.f,fa,fd,fr,fh);
  for(int j=0;j<32;++j){
   a=std::max(.001f,attack(r));auto ref=infinity::PreparedNoteKinetics::make(sr,timing,a,release,60.f,d,hold,true,60.f,fa,fd,fr,fh);
   hotcore::updateAttack(original,a,timing,sr);assert(same(ref,original));++count;
  }
 }
 std::cout<<count<<" exact prepared attack packet transitions, all fields\n";
}

#include "BroadStageBank.h"
#include <random>
#include <iostream>
#include <cstring>
#include <algorithm>
int main(){
 std::mt19937 rng(20261226);std::uniform_real_distribution<float> uniform(-4.f,4.f),small(-.3f,.3f);
 uint64_t diff=0,total=0;float mx=0;
 for(int group=0;group<2;++group){
  diff=total=0;mx=0;
  for(int k=0;k<125000;++k){
   alignas(32) float x[8],r[8];
   for(auto& y:x)y=group?small(rng):uniform(rng);
   _mm256_store_ps(r,broadstage::tanh8(_mm256_load_ps(x),true));
   for(int i=0;i<8;++i){float ref=std::tanh(x[i]);diff+=std::memcmp(&r[i],&ref,4)!=0;mx=std::max(mx,std::abs(r[i]-ref));++total;}
  }
  std::cout<<group<<","<<total<<","<<diff<<","<<mx<<"\n";
 }
}

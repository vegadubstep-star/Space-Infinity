#include "PostVoiceSoA.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
using namespace infinity::postsoa;
int main(){
 std::mt19937 rng(901);
 uint64_t checked=0;
 for(double sr:{176400.,192000.,384000.}){
  Bank a;a.prepare(sr);
  std::array<OwnedBank,24> b{};
  for(auto& s:b){s.rate=a.rate;s.low=a.low;s.mid=a.mid;s.high=a.high;s.dc=a.dc;}
  infinity::SignatureCoefficients c;c.prepare(sr);
  for(int frame=0;frame<30000;++frame){
   Controls ctl(float(rng()%1001)/1000.f,float(rng()%1001)/1000.f);
   for(int i=0;i<24;++i){
    float l=float(int(rng()%20001)-10000)*.00001f,r=float(int(rng()%20001)-10000)*.00001f,x=l,y=r;
    const float w=float(rng()%1001)/1000.f;const bool circuit=(rng()&7)!=0;
    scalarOne(a,i,l,r,w,circuit,ctl,c);scalarOwnedOne(b[size_t(i)],0,x,y,w,circuit,ctl,c);
    assert(!std::memcmp(&l,&x,4)&&!std::memcmp(&r,&y,4));checked+=2;
    for(size_t k=0;k<2;++k){
      size_t j=2*size_t(i)+k;auto& s=b[size_t(i)];
      assert(a.bass[j]==s.bass[k]&&a.mud[j]==s.mud[k]&&a.air[j]==s.air[k]&&a.dcIn[j]==s.dcIn[k]&&a.dcOut[j]==s.dcOut[k]&&a.postDc[j]==s.postDc[k]);
    }
   }
  }
 }
 std::cout<<"exact_output_components="<<checked<<"; all post state exact\n";
}

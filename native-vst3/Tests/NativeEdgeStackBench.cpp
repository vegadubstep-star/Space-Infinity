#include "../Source/NativeEdgeQuality.h"
#include <array>
#include <iostream>
#include <chrono>
#include <random>
using namespace infinity::nativeedge;
struct Stack{std::array<double,16> p,r,spread;std::array<float,16> g,pan;double pitch;};
int main(int argc,char**){
 const auto& t=table(argc>1);
 std::mt19937_64 rng(11);std::uniform_real_distribution<double> rnd(0,1);
 double phaseErr=0;float midErr=0,sideErr=0;
 for(int k=0;k<100000;++k){
  Stack a; a.pitch=.0001+rnd(rng)*.04;
  for(int i=0;i<16;++i){a.p[i]=rnd(rng);a.r[i]=.8+rnd(rng)*.4;a.g[i]=float(rnd(rng));a.pan[i]=float(rnd(rng)*2-1);a.spread[i]=0;}
  for(bool pulse:{false,true}){
    auto x=a,y=a; float m=0,s=0,m2=0,s2=0;
    if(pulse)renderStack<true>(t,x.p.data(),x.r.data(),x.spread.data(),x.g.data(),x.pan.data(),16,x.pitch,0,.48,.12f,.9f,m,s);
    else renderStack<false>(t,x.p.data(),x.r.data(),x.spread.data(),x.g.data(),x.pan.data(),16,x.pitch,0,.48,.12f,.9f,m,s);
    renderStackAvx2(t,y.p.data(),y.r.data(),y.g.data(),y.pan.data(),y.pitch,.48,.12f,.9f,pulse,m2,s2);
    for(int i=0;i<16;++i)phaseErr=std::max(phaseErr,std::abs(x.p[i]-y.p[i]));
    midErr=std::max(midErr,std::abs(m-m2));sideErr=std::max(sideErr,std::abs(s-s2));
  }
 }
 std::cout<<"phase err "<<phaseErr<<" mid "<<midErr<<" side "<<sideErr<<'\n';
 for(int note:{48,60,72,84,96})for(bool pulse:{false,true}){
  const double base=440*std::pow(2.,(note-69)/12.)/48000;
  std::array<Stack,48> original{};
  for(int j=0;j<48;++j){auto& a=original[j];a.pitch=base*std::pow(2.,((j%8)*.54)/12.);
   for(int i=0;i<16;++i){a.p[i]=rnd(rng);a.r[i]=std::pow(2.,(((i/15.)-.5)*.6)/12.);a.g[i]=.5f+.03f*i;a.pan[i]=.15f*(i-7);a.spread[i]=0;}}
  for(int rep=0;rep<4;++rep)for(int mode:{rep%2,(rep+1)%2}){
   float total=0,side=0;auto stacks=original; const auto start=std::chrono::steady_clock::now();
   for(int k=0;k<4800;++k)for(auto& a:stacks){
    if(mode==1)renderStackAvx2(t,a.p.data(),a.r.data(),a.g.data(),a.pan.data(),a.pitch,.48,.12f,.9f,pulse,total,side);
    else if(pulse)renderStack<true>(t,a.p.data(),a.r.data(),a.spread.data(),a.g.data(),a.pan.data(),16,a.pitch,0,.48,.12f,.9f,total,side);
    else renderStack<false>(t,a.p.data(),a.r.data(),a.spread.data(),a.g.data(),a.pan.data(),16,a.pitch,0,.48,.12f,.9f,total,side);
   }
   std::cout<<note<<','<<pulse<<','<<rep<<','<<mode<<','<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<','<<total<<','<<side<<'\n';
  }
 }
}

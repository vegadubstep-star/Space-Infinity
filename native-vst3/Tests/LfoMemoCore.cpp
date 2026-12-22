#include "LfoFrameMemo.h"
#include "PreparedLfoFixture.h"
#include <iostream>
#include <chrono>
#include <random>
struct Voice {
 std::array<double,3> phase{},age{};
 std::array<float,3> memory{};
 std::array<float,28> mod{};
};
struct Patch {
 std::array<studio::PreparedLfo,3> prep{};
 std::array<studio::EditableCurve,3> curves{};
 std::array<studio::LfoTiming,3> timing{};
 std::array<double,3> step{.7/192000.,1.33/192000.,1.66/192000.};
 std::array<int,3> mode{1,1,2};
 explicit Patch(bool complex){
  for(int l=0;l<3;++l){
   auto& c=curves[l];c.count=complex?33:2;
   for(int j=0;j<c.count;++j){c.x[j]=float(j)/(c.count-1);c.y[j]=.5f+.49f*std::sin(j*.43f+l);c.bend[j]=complex?std::sin(j*.31f+l)*.75f:0.f;}
   timing[l]={.13f*l,.001f*l,.012f*l,complex?8.f:0.f,l==1?2:0};
   prep[l].prepare(c,timing[l],192000.);
  }
 }
 void eval(Voice& v,std::array<float,3>& values,std::array<float,28>& mod) const noexcept {
  const int targets[3][3]{{2,4,9},{8,12,13},{10,15,16}};
  mod={};
  for(int l=0;l<3;++l){
   values[l]=prep[l].output(curves[l],timing[l],v.phase[l],v.age[l],v.memory[l]);
   v.age[l]+=1./192000.;
   const double end=timing[l].direction==2?2:1;v.phase[l]+=step[l];
   if(mode[l]==2){if(v.phase[l]>=end)v.phase[l]=.23+std::fmod(v.phase[l]-end,end-.23);}
   else if(v.phase[l]>=end)v.phase[l]-=end;
   for(int j=0;j<3;++j)mod[targets[l][j]]+=.14f*values[l];
  }
 }
};
template<bool Cached> float frame(std::array<Voice,24>& notes,const Patch& p,int count,int* hits=nullptr){
 infinity::LfoFrameMemo memo;
 std::array<float,3> value;
 std::array<float,28> mod;
 float sum=0;
 for(int i=0;i<count;++i){
  auto& v=notes[i];
  if constexpr(Cached){
   if(memo.restore(v.phase,v.age,v.memory,value,mod)){if(hits)++*hits;}
   else{memo.begin(v.phase,v.age,v.memory);p.eval(v,value,mod);memo.end(v.phase,v.age,v.memory,value,mod);}
  }else p.eval(v,value,mod);
  // Independent amp envelope route applied after cached LFO contributions.
  mod[23]+=.18f*float(.01*i);
  v.mod=mod;sum+=mod[2]+mod[12]+mod[23];
 }
 return sum;
}
int main(int argc,char**){
 int hits=0;
 for(bool complex:{false,true}){
  Patch p(complex);std::array<Voice,24> a{},b{};
  for(int k=0;k<200000;++k){
   if(k%127==0){int j=(k/127)%24;for(int i=j;i<std::min(24,j+(k%2?1:4));++i)a[i]=b[i]=Voice{};}
   if(k%7000==0){p.mode[0]=1+(k/7000)%2;p.timing[0].direction=(k/7000)%3;}
   const auto x=frame<false>(a,p,24),y=frame<true>(b,p,24,&hits);
   if(x!=y){std::cerr<<"sum mismatch\n";return 1;}
   for(int i=0;i<24;++i)if(a[i].phase!=b[i].phase||a[i].age!=b[i].age||a[i].memory!=b[i].memory||a[i].mod!=b[i].mod){std::cerr<<"state mismatch\n";return 2;}
  }
 }
 std::cout<<"9.6M exact voice frames, hits "<<hits<<"\n";
 if(argc>1)for(bool complex:{false,true})for(int n:{4,8,24})for(int cohort:{1,4,8,24})for(int rep=0;rep<5;++rep){
  Patch p(complex);std::array<Voice,24> init{};for(int i=0;i<n;++i){auto& v=init[i];for(int l=0;l<3;++l){v.phase[l]=(i/cohort)*.005;v.age[l]=(i/cohort)*.023;}}
  const auto time=[&](bool fast){auto a=init;volatile float sink=0;
   const auto t=std::chrono::steady_clock::now();for(int k=0;k<160000;++k)sink+=fast?frame<true>(a,p,n):frame<false>(a,p,n);
   return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/160000.;
  };
  double x,y;if(rep%2){y=time(true);x=time(false);}else{x=time(false);y=time(true);}
  std::cout<<complex<<","<<n<<","<<cohort<<","<<rep<<","<<x<<","<<y<<","<<100*(1-y/x)<<"\n";
 }
}

#include "PadFrameBank0928.h"
#include "StereoCircuitKernels.h"
#include "FloatTanh.h"
#include <iostream>
#include <random>
#include <cstring>
struct V {
 unsigned long long age=0;infinity::SignatureVoice signature;float cutoff=0,stereoSide=0;
 double filterState[2]{},filterSideState[2]{},filterCascade[2]{},filterSideCascade[2]{};
 PreparedAnalogueSvf svf,svfCascade;
};
using namespace padframe0928;
void scalar(V& v,Packet& p,int mode,const infinity::SignatureCoefficients& c,const infinity::MusicalDrive& drive,const Warmth& wt,bool doDrive){
 v.signature.preFilter(p.raw,p.rawSide,p.voiceSignature,c);
 if(wt.amount>0){
  const float l=(infinity::floatTanh((p.raw+p.rawSide)*wt.drive+wt.bias)-wt.centre)*wt.scale,r=(infinity::floatTanh((p.raw-p.rawSide)*wt.drive+wt.bias)-wt.centre)*wt.scale;
  p.raw+=wt.amount*((l+r)*.5f-p.raw);p.rawSide+=wt.amount*((l-r)*.5f-p.rawSide);
 }
 if(doDrive){const float l=drive.process(p.raw+p.rawSide),r=drive.process(p.raw-p.rawSide);p.raw=.5f*(l+r);p.rawSide=.5f*(l-r);}
 if(mode==0){v.cutoff+=p.voiceOnePole*(p.raw*(1+p.voiceRes*.7f)-v.cutoff);v.stereoSide+=p.voiceOnePole*(p.rawSide*(1+p.voiceRes*.7f)-v.stereoSide);p.filtered=v.cutoff;p.filteredSide=v.stereoSide;}
 else{
  v.svf.prepare(p.voiceG,1.4142f-p.voiceRes*1.34f);
  auto response=infinity::svfStereoPair(v.svf,p.raw,p.rawSide,v.filterState,v.filterSideState,mode==4?0:mode-1);
  if(mode==4){v.svfCascade.prepare(p.voiceG,1.4142f);response=infinity::svfStereoPair(v.svfCascade,response[0],response[1],v.filterCascade,v.filterSideCascade,0);}
  p.filtered=response[0];p.filteredSide=response[1];
 }
}
bool eq(const V& x,const V& y) {
 return x.signature.pre.dc==y.signature.pre.dc&&x.cutoff==y.cutoff&&x.stereoSide==y.stereoSide&&
 !std::memcmp(x.filterState,y.filterState,sizeof(x.filterState))&&!std::memcmp(x.filterSideState,y.filterSideState,sizeof(x.filterSideState))&&
 !std::memcmp(x.filterCascade,y.filterCascade,sizeof(x.filterCascade))&&!std::memcmp(x.filterSideCascade,y.filterSideCascade,sizeof(x.filterSideCascade));
}
int main(){
 std::mt19937 rng(20261226);std::uniform_real_distribution<float> u(-1.f,1.f);
 uint64_t compared=0,full=0,scalarCount=0,owners=0;
 for(int sr:{176400,192000,384000})for(int mode=0;mode<5;++mode)for(int scenario=0;scenario<4;++scenario){
   std::array<V,24> a{},b{};std::array<Packet,24> x{},y{};Bank bank;infinity::SignatureCoefficients c;c.prepare(sr);
   infinity::MusicalDrive drive;drive.configure(scenario==0?0.f:scenario==1?.045f:scenario==2?.24f:.7f,18);
   Warmth wt{scenario==0?0.f:.33f,1.25f,.035f,std::tanh(.035f),1.f/std::tanh(1.25f)};
   for(int n=0;n<1600;++n){
     // Irregular masks, owner replacement while bank owns state, callback
     // boundary flush, and route changes all occur in this differential.
     for(int j=0;j<24;++j){
       if(n==0||((n+13*j)%211==0)){a[j]=V{};a[j].age=100000+n*32+j;b[j]=a[j];++owners;}
       auto& p=x[j];p={};p.slot=j;p.raw=u(rng)*.6f;p.rawSide=u(rng)*.2f;p.voiceSignature=.26f+.11f*u(rng);p.voiceFc=1600+1300*u(rng);
       p.voiceRes=.15f+.14f*u(rng);p.voiceOnePole=1.f-std::exp(float(-6.283185307179586*p.voiceFc/sr));p.voiceG=std::tan(3.141592653589793*p.voiceFc/sr);
       y[j]=p;
       scalar(a[j],x[j],mode,c,drive,wt,drive.amount>0);
     }
     for(size_t base=0;base<24;base+=8){
       bool use=(n%19<15)&&((n+base/8)%7!=0);
       if(use){
         for(size_t j=base;j<base+8;++j){
           bank.acquire(j,b[j]);auto& p=y[j];
           if(mode){b[j].svf.prepare(p.voiceG,1.4142f-p.voiceRes*1.34f);if(mode==4)b[j].svfCascade.prepare(p.voiceG,1.4142f);p.filterG=b[j].svf.g;p.inv=b[j].svf.reciprocal;p.inv2=b[j].svfCascade.reciprocal;p.damping=b[j].svf.damping;}
         }
         runEight(bank,y.data(),base,mode,c,drive,wt,drive.amount>0);++full;
       }else{
         for(size_t j=base;j<base+8;++j){bank.release(j,b[j]);scalar(b[j],y[j],mode,c,drive,wt,drive.amount>0);++scalarCount;}
       }
       for(size_t j=base;j<base+8;++j){if(x[j].raw!=y[j].raw||x[j].rawSide!=y[j].rawSide||x[j].filtered!=y[j].filtered||x[j].filteredSide!=y[j].filteredSide){std::cerr<<"mismatch "<<sr<<" "<<mode<<" "<<scenario<<" "<<n<<" "<<j<<" "<<x[j].filtered<<" "<<y[j].filtered<<"\n";return 2;}++compared;}
     }
     if(n%113==112||n==1599){for(int j=0;j<24;++j){bank.release(j,b[j]);if(!eq(a[j],b[j]))return 3;}}
   }
 }
 std::cout<<"cases,stage_exact,full8_groups,scalar_visits,generations\n60,"<<compared<<","<<full<<","<<scalarCount<<","<<owners<<"\n";
}

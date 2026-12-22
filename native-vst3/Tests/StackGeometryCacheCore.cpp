#include "StackGeometryCache.h"
#include <random>
#include <iostream>
#include <chrono>
#include <cstring>
namespace {
using namespace infinity;
StackGeometry old(const StackGeometryCache::Key& k,const UnisonSettings& settings){
 std::array<StackGeometry,1> stackGeometry{};auto& geometry=stackGeometry[0];
 const int count=k.count,oscillator=k.oscillator,warmthProbe=k.probe;
 const float blend=k.blend;const bool manualUnison=k.manual,ensembleUnison=k.ensemble,softUnison=k.soft,voiced=k.voiced;
        const int centres=count==1?1:count%2==0?2:1;geometry.normalisation=centres+(count-centres)*blend;
        if(manualUnison){geometry.normalisation=0;for(int i=0;i<count;++i)geometry.normalisation+=settings.weight(i,count);geometry.normalisation*=settings.groups();}
        geometry.normalisation=std::max(.00001f,geometry.normalisation);geometry.total=count*(manualUnison?settings.groups():1);
        for(int i=0;i<geometry.total;++i){const int local=i%count;const bool centre=std::abs(2*local-(count-1))<=1;geometry.weights[size_t(i)]=manualUnison?settings.weight(local,count):(centre?1.f:blend);geometry.spread[size_t(i)]=count==1?0.:2.*double(local)/double(count-1)-1.;geometry.stereoSpread[size_t(i)]=count==1?0.f:2.f*float(local)/float(count-1)-1.f;}
        if(ensembleUnison&&count>1){
            geometry.normalisation=float(manualUnison?settings.groups():1);
            for(int tap=0;tap<geometry.total;++tap){
                const int local=infinity::EnsembleUnison::tapForSlot(tap%count,count);
                geometry.weights[size_t(tap)]=warmthProbe?infinity::WarmEnsembleProbe::weight(local,count,blend,warmthProbe):infinity::EnsembleUnison::weight(local,count,blend);
                geometry.spread[size_t(tap)]=infinity::EnsembleUnison::position(local,count);
                if(count==2&&oscillator!=0)geometry.spread[size_t(tap)]*=-1;
                geometry.stereoSpread[size_t(tap)]=warmthProbe?infinity::WarmEnsembleProbe::stereo(local,count,oscillator,blend,warmthProbe):infinity::EnsembleUnison::stereo(local,count,oscillator);
            }
        }
    if(softUnison&&!ensembleUnison)for(auto& geometry:stackGeometry){
        if(geometry.total<=2)continue;
        const float originalWeight=std::accumulate(geometry.weights.begin(),
            geometry.weights.begin()+geometry.total,0.f);
        float adjustedWeight=0;
        for(int tap=0;tap<geometry.total;++tap){
            const auto i=size_t(tap);
            const float spread=geometry.stereoSpread[i];
            geometry.weights[i]*=1.f-.45f*spread*spread;
            geometry.stereoSpread[i]=spread*(1.35f-.35f*std::abs(spread));
            adjustedWeight+=geometry.weights[i];
        }
        if(originalWeight>0)geometry.normalisation*=adjustedWeight/originalWeight;
    }
    if(voiced)for(auto& geometry:stackGeometry){
        geometry.normalisation/=infinity::unisonBodyGain(geometry.weights.data(),geometry.total);
        double power=0,spreadPower=0;for(int i=0;i<geometry.total;++i){const double square=geometry.weights[size_t(i)]*geometry.weights[size_t(i)];power+=square;spreadPower+=square*geometry.stereoSpread[size_t(i)]*geometry.stereoSpread[size_t(i)];}
        geometry.spreadPower=float(spreadPower/std::max(1.e-20,power));
    }
 return geometry;
}
bool eq(const StackGeometry&a,const StackGeometry&b){return a.total==b.total&&a.normalisation==b.normalisation&&a.spreadPower==b.spreadPower&&a.weights==b.weights&&a.spread==b.spread&&a.stereoSpread==b.stereoSpread;}
volatile float sink;
}
int main(int argc,char**){
 std::mt19937 rng(83117);std::uniform_real_distribution<float> u(0,1);
 StackGeometryCache c;UnisonSettings v;StackGeometryCache::Key k;
 for(int i=0;i<500000;++i){
  if(i%3!=1){k.count=1+int(rng()%16);v.stack=int(rng()%9);k.groups=v.groups();k.probe=int(rng()%11);k.oscillator=int(rng()%2);k.manual=rng()%2;k.ensemble=rng()%2;k.soft=rng()%2;k.voiced=rng()%2;k.blend=u(rng);v.blend=k.settingsBlend=u(rng);}
  if(!eq(old(k,v),c.get(k,v))){std::cerr<<"geometry mismatch "<<i<<'\n';return 1;}
 }
 std::cout<<"500k exact old geometry/cache frames, all counts/topologies, moving and held\n";
 if(argc>1)for(int count:{4,8,16})for(bool moving:{false,true}){
   v={};v.blend=.75f;k={count,1,0,0,true,true,false,true,.75f,.75f};
   auto run=[&](bool cache){StackGeometryCache a;auto start=std::chrono::steady_clock::now();for(int i=0;i<1000000;++i){if(moving)k.blend=v.blend=k.settingsBlend=.3f+.0001f*float(i%1000);if(cache)sink=a.get(k,v).normalisation;else sink=old(k,v).normalisation;}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
   std::array<double,5>a,b;for(int i=0;i<5;++i){if(i%2==0){a[i]=run(false);b[i]=run(true);}else{b[i]=run(true);a[i]=run(false);}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::cout<<count<<','<<moving<<','<<a[2]<<','<<b[2]<<','<<100*(1-b[2]/a[2])<<'\n';
 }
}

#include "QaStageProfile0928.h"
#include "WarpProbe.h"
#include <cassert>
#include <random>
#include <cstdio>
#include <array>
#include <cstring>
int main(){
 warpprobe::prepare(true);
 std::mt19937_64 rng(972);std::uniform_real_distribution<double> u(0,1);
 size_t disjoint=0,overlap=0;
 for(int n=0;n<100000;++n){
    double a[16],b[16],w[16],sp[16];float g[16],st[16];
    for(int t=0;t<16;++t){a[t]=b[t]=u(rng);w[t]=.99+.02*u(rng);sp[t]=2*u(rng)-1.;g[t]=float(.05+.02*u(rng));st[t]=float(sp[t]);}
    const double rate=.0002+.04*u(rng),detune=.02*u(rng);
    const int mode=2+n%2;const float amount=float(u(rng));
    float x=0,y=0,j=0,k=0;
    infinity::qaStage::begin(1,0);infinity::qaStage::warpSample=false;
    warpprobe::render(a,w,sp,g,st,rate,detune,mode,amount,.8f,.9f,x,y);
    infinity::qaStage::begin(4,0);infinity::qaStage::warpSample=true;
    warpprobe::render(b,w,sp,g,st,rate,detune,mode,amount,.8f,.9f,j,k);
    const auto& q=infinity::qaStage::record;
    assert(q.calls[infinity::qaStage::WarpPrepared]==1&&q.calls[infinity::qaStage::WarpPhase]==4&&q.calls[infinity::qaStage::WarpLookup]==4&&q.calls[infinity::qaStage::WarpMix]==4);
    const auto d=q.routes[infinity::qaStage::WarpDisjointGroup],o=q.routes[infinity::qaStage::WarpOverlapGroup];assert(d+o==4);
    disjoint+=d;overlap+=o;
    assert(std::memcmp(a,b,sizeof a)==0);assert(x==j&&y==k);
 }
 std::printf("100000 exact full16 comparisons, %zu nonoverlap group, %zu overlap group\n",disjoint,overlap);
}

#include "../Source/PackedTable16.h"
#include "AdjacentTable16.h"
#include "BuiltinFrameRead.h"
#include "UnisonSawAvx2.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <algorithm>
#include <cmath>
#include <iostream>
#if defined(__x86_64__) || defined(_M_X64)
static uint64_t pair(float a,float b) {
 float delta=b-a;uint32_t x,y;std::memcpy(&x,&a,4);std::memcpy(&y,&delta,4);
 return uint64_t(x)|(uint64_t(y)<<32);
}
#endif
int main(){
#if defined(__x86_64__) || defined(_M_X64)
 if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable, exact fallback retained\n";return 0;}
 std::mt19937_64 rng(141477);std::uniform_real_distribution<double> u(0.,1.);
 std::array<float,2*9*512> f{},g{};std::array<uint64_t,2*9*512> pf{},pg{};
 for(size_t i=0;i<f.size();++i){f[i]=float(2*u(rng)-1);g[i]=float(2*u(rng)-1);}
 auto fill=[](auto& dst,const auto& src){for(size_t i=0;i<src.size();++i)dst[i]=pair(src[i],src[(i&~size_t(511))|((i+1)&511)]);};
 fill(pf,f);fill(pg,g);
 alignas(32) double p[8][16],q[8][16],r[8][16],s[8][16];
 double ratios[16],logs[16],rate[8],lod[8];float weight[16],stereo[16],level[8],width[8],x[8],y[8],a[8],b[8],c[8],d[8],e[8],h[8];double* ptrs[8];
 for(int k=0;k<125000;++k){
  for(int i=0;i<16;++i){ratios[i]=.88+.24*u(rng);logs[i]=std::log2(ratios[i]);weight[i]=float(.01+.24*u(rng));stereo[i]=float(2*u(rng)-1);}
  bool top=k%4==0;const float mix=k%3?float(u(rng)):0.f;
  const auto* orig=k%7==0?g.data():f.data();const auto* packed=k%7==0?pg.data():pf.data();
  infinity::BuiltinFrameRead reference{orig,orig+9*512,mix};infinity::PackedFrameRead view{packed,packed+9*512,mix};
  for(int n=0;n<8;++n){ptrs[n]=q[n];rate[n]=top?.00001+.00075*u(rng):.00001+.42*u(rng);
   const bool ownTop=top||n%3==0&&k%3==0;if(ownTop)rate[n]=.00005+.00065*u(rng);
   lod[n]=ownTop?-1024.:std::log2(rate[n]*1024.);
   level[n]=float(.01+u(rng));width[n]=float(.01+.98*u(rng));
   x[n]=a[n]=c[n]=e[n]=float(2*u(rng)-1);y[n]=b[n]=d[n]=h[n]=float(2*u(rng)-1);
   for(int i=0;i<16;++i)p[n][i]=q[n][i]=r[n][i]=s[n][i]=(i==0&&k%5==0?.9999:u(rng));
   infinity::renderAdjacentTable16(p[n],ratios,logs,weight,stereo,rate[n],lod[n],ownTop,reference,level[n],width[n],x[n],y[n]);
   infinity::renderPackedTable16(r[n],ratios,logs,weight,stereo,rate[n],lod[n],ownTop,view,level[n],width[n],c[n],d[n]);
   infinity::renderPackedTable16Scalar(s[n],ratios,logs,weight,stereo,rate[n],lod[n],ownTop,view,level[n],width[n],e[n],h[n]);
  }
  infinity::renderPackedNotePacket8(ptrs,ratios,logs,weight,stereo,rate,lod,top,view,level,width,a,b);
  for(int n=0;n<8;++n)if(x[n]!=a[n]||y[n]!=b[n]||x[n]!=c[n]||y[n]!=d[n]||x[n]!=e[n]||y[n]!=h[n]||
     std::memcmp(p[n],q[n],sizeof(p[n]))||std::memcmp(p[n],r[n],sizeof(p[n]))||std::memcmp(p[n],s[n],sizeof(p[n]))){
      std::cerr<<"packet parity mismatch "<<k<<"/"<<n<<'\n';return 1;}
 }
 std::cout<<"1,000,000 exact note frames / 16M taps per candidate, mixed top/full mip, frame morph, alternate banks and wrap; 3 packed candidates\n";
#endif
 return 0;
}

#include "TableTime21.h"
#include "AdjacentTable16.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <random>
#include <cmath>
#include <cstdlib>
int main(){
 std::array<float,9*512> f[2];std::mt19937_64 rng(40229);auto u=[&]{return std::generate_canonical<double,53>(rng);};
 for(auto& q:f)for(float& x:q)x=float(2*u()-1);
 unsigned long long count=0;
 for(float morph:{0.f,.37f,1.f})for(double range:{.01,.08,.2})for(double pitch:{.00001,.0005,.00098,.002,.004,.016,.064,.18,.4})for(int k=0;k<1500;++k){
  alignas(32) std::array<double,16> p[4];std::array<double,16> r,logs;std::array<float,16>w,st;
  double maxRatio=0;
  for(int i=0;i<16;++i){p[0][i]=k%7?u():.999999-u()*.0004;double x=range*(2.*i/15-1);r[i]=std::exp2(x);logs[i]=std::log2(r[i]);maxRatio=std::max(maxRatio,r[i]);w[i]=.01f+.2f*float(u());st[i]=float(2*u()-1);}
  for(int m=1;m<4;++m)p[m]=p[0];
  for(int block=0;block<2;++block){
   double rate[8],lod[8];bool top[8];float gain[8],width[8],a[4][8],b[4][8];
   for(int i=0;i<8;++i){rate[i]=pitch*(.97+.06*u());if(rate[i]*maxRatio>=.5)return 2;lod[i]=std::log2(rate[i]*1024);top[i]=rate[i]<1/(1024*maxRatio);gain[i]=.01f+.4f*float(u());width[i]=.01f+.99f*float(u());a[0][i]=float(u()-.5);b[0][i]=float(u()-.5);}
   for(int m=1;m<4;++m){std::memcpy(a[m],a[0],sizeof(a[0]));std::memcpy(b[m],b[0],sizeof(b[0]));}
   const infinity::BuiltinFrameRead frame{f[0].data(),f[1].data(),morph};
   for(int i=0;i<8;++i){
    infinity::renderAdjacentTable16(p[0].data(),r.data(),logs.data(),w.data(),st.data(),rate[i],lod[i],top[i],frame,gain[i],width[i],a[0][i],b[0][i]);
    infinity::renderDirectTable16(p[1].data(),r.data(),logs.data(),w.data(),st.data(),rate[i],lod[i],top[i],frame,gain[i],width[i],a[1][i],b[1][i]);
   }
   infinity::tableTime8<false>(p[2].data(),r.data(),logs.data(),w.data(),st.data(),rate,lod,top,frame,gain,width,a[2],b[2]);
   infinity::tableTime8<true>(p[3].data(),r.data(),logs.data(),w.data(),st.data(),rate,lod,top,frame,gain,width,a[3],b[3]);
   for(int m=1;m<4;++m)if(p[m]!=p[0]||memcmp(a[m],a[0],sizeof(a[0]))||memcmp(b[m],b[0],sizeof(b[0])))std::abort();
   count+=8;
  }
 }
 printf("exact randomized table stack frames=%llu, tap reads=%llu; all three variants, all mips, interpolation wrap, mixed LOD, sequential phases\n",count,count*16);
}

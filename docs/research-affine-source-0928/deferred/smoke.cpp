#include "native-vst3/Source/AggregateBank.h"
#include <fstream>
#include <vector>
#include <cstdio>
#include <cassert>
#include <cstring>
#include <cstdlib>
struct Record{uint64_t frame,age,sourceN;uint32_t slot,osc,mode,window;double rate,detune,ratios[16],spreads[16],before[16],after[16];float amount,previous,gain,width,mid,side;};
static_assert(sizeof(Record)==592);
static warpstudy::AggregateBank b[2];
struct Phase {double p[16];uint64_t age;};
static Phase ph[2][24][2]{};
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);char magic[8];uint64_t nr;uint32_t block,sz;f.read(magic,8);f.read((char*)&nr,8);f.read((char*)&block,4);f.read((char*)&sz,4);assert(!memcmp(magic,"SIPK0001",8)&&sz==592);
 float g[2][2][16];f.read((char*)g,sizeof g);
 uint64_t previousFrame=0,compared=0;int window=-1;Record r{};
 for(uint64_t k=0;k<nr;k++){
  f.read((char*)&r,sizeof r);assert(f);
  if(r.frame!=previousFrame&&previousFrame){b[1].flushDeferred();for(int o=0;o<24;o++)for(int a=0;a<2;a++)assert(!memcmp(ph[0][o][a].p,ph[1][o][a].p,128));}
  if(int(r.window)!=window){
   if(window>=0){assert(b[1].submitted==b[1].flushed);assert(b[0].calls==b[1].calls&&b[0].wraps==b[1].wraps&&b[0].splits==b[1].splits&&b[0].backwards==b[1].backwards&&b[0].starts==b[1].starts&&b[0].steals==b[1].steals&&b[0].phaseChecks==b[1].phaseChecks&&b[0].pendingEnergy==b[1].pendingEnergy);}
   for(int m=0;m<2;m++){if(m)setenv("INFINITY_QA_DEFERRED_SOURCE","1",1);else unsetenv("INFINITY_QA_DEFERRED_SOURCE");b[m].prepare(true,true,true);b[m].direct=true;for(int o=0;o<2;o++)b[m].configureGeometry(o,16,g[o][0],g[o][1]);for(auto& q:ph[m])for(auto& p:q)p.age=~uint64_t(0);}
   window=r.window;
  }
  if(r.frame!=previousFrame){for(auto& m:b)m.advance();previousFrame=r.frame;}
  float mid[2]{},side[2]{};
  for(int m=0;m<2;m++){auto& p=ph[m][r.slot][r.osc];if(p.age!=r.age){p.age=r.age;memcpy(p.p,r.before,128);}else assert(!memcmp(p.p,r.before,128));
    b[m].render(r.slot,r.osc,r.age,p.p,r.ratios,r.spreads,r.rate,r.detune,r.mode,r.amount,r.gain,r.width,mid[m],side[m]);}
  assert(!memcmp(mid,mid+1,4)&&!memcmp(side,side+1,4));++compared;
 }
 b[1].flushDeferred();assert(b[1].submitted==b[1].flushed);assert(b[0].calls==b[1].calls&&b[0].wraps==b[1].wraps&&b[0].splits==b[1].splits&&b[0].backwards==b[1].backwards&&b[0].starts==b[1].starts&&b[0].steals==b[1].steals&&b[0].phaseChecks==b[1].phaseChecks&&b[0].pendingEnergy==b[1].pendingEnergy);
 for(int o=0;o<24;o++)for(int a=0;a<2;a++)assert(!memcmp(ph[0][o][a].p,ph[1][o][a].p,128));
 std::printf("%llu\n",(unsigned long long)compared);
}

#include "native-vst3/Source/AggregateBank.h"
#include <fstream>
#include <vector>
#include <cstdio>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <algorithm>
#include <array>
struct Record{uint64_t frame,age,sourceN;uint32_t slot,osc,mode,window;double rate,detune,ratios[16],spreads[16],before[16],after[16];float amount,previous,gain,width,mid,side;};
static_assert(sizeof(Record)==592);
struct Phase {double p[16];uint64_t age;};
struct Frame{size_t start,end;bool fresh;};
static warpstudy::AggregateBank b;
static Phase ph[24][2]{};
static float g[2][2][16];
using Out=std::array<float,2>;
struct State{
 std::array<uint64_t,2> calls,wraps,splits,backwards,starts,steals,phaseChecks,retirements;
 std::array<double,4> pendingEnergy;
 Phase phase[24][2];
};
static void prepare(int mode,bool count){
 setenv("INFINITY_QA_DEFERRED_SOURCE","1",1);
 if(mode)setenv("INFINITY_QA_SOURCE_TILE",mode==1?"1":"2",1);else unsetenv("INFINITY_QA_SOURCE_TILE");
 b.prepare(true,true,count);b.direct=true;
 for(int o=0;o<2;o++)b.configureGeometry(o,16,g[o][0],g[o][1]);
 for(auto& q:ph)for(auto& p:q){p.age=~uint64_t(0);std::fill_n(p.p,16,0.);}
}
static State state(){
 State s{};s.calls=b.calls;s.wraps=b.wraps;s.splits=b.splits;s.backwards=b.backwards;s.starts=b.starts;s.steals=b.steals;s.phaseChecks=b.phaseChecks;s.retirements=b.retirements;s.pendingEnergy=b.pendingEnergy;memcpy(s.phase,ph,sizeof ph);return s;
}
static void render(const std::vector<Record>&rs,const std::vector<Frame>&frames,std::vector<Out>& out){
 for(auto& f:frames){
  if(f.fresh&&b.tileMode)b.flushDeferred();
  b.advance();
  for(size_t k=f.start;k<f.end;k++){
   auto& r=rs[k];auto& p=ph[r.slot][r.osc];
   if(p.age!=r.age){p.age=r.age;memcpy(p.p,r.before,128);}
   float mid=0,side=0;b.render(r.slot,r.osc,r.age,p.p,r.ratios,r.spreads,r.rate,r.detune,r.mode,r.amount,r.gain,r.width,mid,side);out[k]={mid,side};
  }
  b.finishFrame();
 }
 // Deliberately retire one live slot with pending final short tile before final flush.
 b.retire(0);b.flushDeferred();
}
int main(int argc,char**argv){
 assert(argc==2);std::ifstream f(argv[1],std::ios::binary);char magic[8];uint64_t nr;uint32_t block,sz;f.read(magic,8);f.read((char*)&nr,8);f.read((char*)&block,4);f.read((char*)&sz,4);assert(!memcmp(magic,"SIPK0001",8)&&sz==592);f.read((char*)g,sizeof g);
 std::array<std::vector<Record>,4> windows;Record r{};
 for(uint64_t k=0;k<nr;k++){f.read((char*)&r,sizeof r);assert(f);windows[r.window].push_back(r);}
 for(int w=0;w<4;w++){
  auto& rs=windows[w];std::vector<Frame> frames;uint64_t ages[24][2];memset(ages,0xff,sizeof ages);
  for(size_t i=0;i<rs.size();){
   auto j=i;bool fresh=false;do{auto&r=rs[j];fresh|=ages[r.slot][r.osc]!=r.age;ages[r.slot][r.osc]=r.age;++j;}while(j<rs.size()&&rs[j].frame==rs[i].frame);
   frames.push_back({i,j,fresh});i=j;
  }
  assert(frames.size()==block);
  std::vector<Out> ref(rs.size()),out(rs.size());
  prepare(0,true);render(rs,frames,ref);auto expected=state();
  uint64_t full[3]{},peak[3]{},calls[3]{};
  for(int m=1;m<=2;m++){
   prepare(m,true);render(rs,frames,out);auto actual=state();
   assert(!memcmp(ref.data(),out.data(),ref.size()*sizeof(Out)));
   assert(!memcmp(&expected,&actual,sizeof(State)));
   assert(b.submitted==b.flushed&&b.tilePackets==b.submitted&&b.tileFull>0&&b.tilePeak==7);
   full[m]=b.tileFull;peak[m]=b.peakQueue;calls[m]=b.tileCalls;
  }
  // Timed real captured frame replay 6 repeated paired order cycles, exclude reset.
  std::vector<double> times[3];
  for(int rep=0;rep<12;rep++)for(int j=0;j<3;j++){
   int m=(rep%2)?2-j:j;prepare(m,false);
   auto t=std::chrono::steady_clock::now();render(rs,frames,out);auto u=std::chrono::steady_clock::now();
   if(rep>=2)times[m].push_back(std::chrono::duration<double,std::milli>(u-t).count());
  }
  auto median=[](auto v){std::sort(v.begin(),v.end());return (v[4]+v[5])*.5;};
  printf("%u,%d,%zu,%llu,%llu,%llu,%llu,%.6f,%.6f,%.6f\n",block,w,rs.size(),(unsigned long long)calls[2],(unsigned long long)full[2],(unsigned long long)peak[2],(unsigned long long)b.queued,median(times[0]),median(times[1]),median(times[2]));fflush(stdout);
 }
}

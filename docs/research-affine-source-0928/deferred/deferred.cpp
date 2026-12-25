#include "Aggregate.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <fstream>
#include <limits>
using Clock=std::chrono::steady_clock;
using Pair=std::array<float,2>;
struct Record{uint64_t frame,age,sourceN;uint32_t slot,osc,mode,window;double rate,detune,ratios[16],spreads[16],before[16],after[16];float amount,previous,gain,width,mid,side;};
static_assert(sizeof(Record)==592);
constexpr int Slots=24,Osc=2;
struct alignas(32) Frame{
 double rate[2][Slots],detune[2][Slots],amount[2][Slots],previous[2][Slots],ratios[2][16];
 uint64_t age[2][Slots],sourceN[2][Slots];
 double phase[2][Slots][16],after[2][Slots][16];
 Pair actual[2][Slots];bool filled[2][Slots]{};
};
struct alignas(32) Output{Pair x[2][Slots];};
struct alignas(32) Geometry{
 double ratio[2][16],slope[2][16],spread[2][16],lo[2],hi[2],sMax[2];
 double coeff[2][16][4];
 float w[2][2][16];
};
static Geometry geo{};
struct State {
 aggregate::Stack stack; double phase[16];uint64_t age;
};
static State states[2][Slots];
struct Stats{uint64_t wrap=0,split=0,back=0,checks=0,candidateLanes=0;};
static const auto& tables(){static const warpstudy::Ramp ramp(infinity::nativeedge::table(true));static const aggregate::Tables t(infinity::nativeedge::table(true),ramp);return t;}
static inline void steps(const Frame& f,int o,int note,double* v) {
 for(int i=0;i<16;i+=4){auto r=_mm256_mul_pd(_mm256_set1_pd(f.rate[o][note]),_mm256_loadu_pd(f.ratios[o]+i));auto d=_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(f.detune[o][note]),_mm256_loadu_pd(geo.spread[o]+i)));_mm256_store_pd(v+i,_mm256_mul_pd(r,d));}
}
static void start(State& s,const Frame& f,int o,int note){
 s.stack={};s.age=f.age[o][note];std::copy_n(f.phase[o][note],16,s.phase);
 if(!f.sourceN[o][note]){
  // Actual AggregateBank pre-onset periodic correction initialization.
  alignas(32) double step[16];steps(f,o,note,step);
  for(int i=0;i<16;i++){double p=s.phase[i]-26*step[i];s.stack.phase[i]=p-std::floor(p);}
  for(int64_t n=-26;n<0;n++)s.stack.tick<false>(tables(),n,step,geo.w[o][0],geo.w[o][1],o+2,float(f.amount[o][note]),float(f.amount[o][note]));
 }
}
template<bool Count> static Stats baseline(const std::vector<Frame>& fs,std::vector<Output>& out){
 Stats counts{};
 for(size_t j=0;j<fs.size();j++){const auto& f=fs[j];for(int o=0;o<2;o++)for(int note=0;note<Slots;note++){
  auto& s=states[o][note];if(s.age!=f.age[o][note])start(s,f,o,note);
  alignas(32) double step[16];steps(f,o,note,step);auto wraps=s.stack.wraps,splits=s.stack.splits,back=s.stack.backwards;
  const auto y=s.stack.tick<false,Count,true>(tables(),int64_t(f.sourceN[o][note]),step,geo.w[o][0],geo.w[o][1],o+2,float(f.previous[o][note]),float(f.amount[o][note]),s.phase);
  out[j].x[o][note]=y;
  if constexpr(Count){counts.wrap+=s.stack.wraps-wraps;counts.split+=s.stack.splits-splits;counts.back+=s.stack.backwards-back;}
 }}
 return counts;
}
// The read sample is n-32; all current event writes are n-25..n+30.
// N=128 prevents wrap overlap. Raw write n is also disjoint.
// Backfill happens in start(), before the first read. This is exact for
// direct non-FOH only; no claim for the separate 56-tap FOH FIR.
template<bool Count> static Stats bank(const std::vector<Frame>& fs,std::vector<Output>& out){
 Stats ct{};
 for(size_t j=0;j<fs.size();j++){
  const auto& f=fs[j]; auto& y=out[j];
  for(int o=0;o<2;o++)for(int i=0;i<Slots;i++){
   auto& s=states[o][i]; if(s.age!=f.age[o][i])start(s,f,o,i);
   const auto r=aggregate::Stack::wrap(int64_t(f.sourceN[o][i])-aggregate::delay);
   for(int c=0;c<2;c++){y.x[o][i][c]=s.stack.raw[c][r]+s.stack.cor[c][r];s.stack.cor[c][r]=0;}
  }
  // All note-local control/consumer work could run in the first loop;
  // current source work is committed as an independent stage before next
  // frame's MIDI, retire/steal, or block exit. No future block input.
  for(int o=0;o<2;o++)for(int i=0;i<Slots;i++){
   auto& s=states[o][i];alignas(32) double v[16];steps(f,o,i,v);
   const auto w=s.stack.wraps,sp=s.stack.splits,b=s.stack.backwards;
   s.stack.tick<false,Count,true,true>(tables(),int64_t(f.sourceN[o][i]),v,geo.w[o][0],geo.w[o][1],o+2,float(f.previous[o][i]),float(f.amount[o][i]),s.phase);
   if constexpr(Count){ct.wrap+=s.stack.wraps-w;ct.split+=s.stack.splits-sp;ct.back+=s.stack.backwards-b;}
  }
 }
 return ct;
}
static void reset(){for(auto& per:states)for(auto& s:per)s.age=~uint64_t(0);}
static double pct(std::vector<double>v,double q){std::sort(v.begin(),v.end());double x=q*(v.size()-1);int i=int(x);return v[i]+(x-i)*(v[std::min(i+1,int(v.size()-1))]-v[i]);}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 std::ifstream f(argv[1],std::ios::binary);char magic[8];uint64_t count;uint32_t block,sz;f.read(magic,8);f.read((char*)&count,8);f.read((char*)&block,4);f.read((char*)&sz,4);f.read((char*)geo.w,sizeof geo.w);assert(std::memcmp(magic,"SIPK0001",8)==0&&sz==592);
 std::array<std::vector<Frame>,4> windows;for(auto& w:windows)w.resize(block);std::array<uint64_t,4> first{};Record r{};
 for(uint64_t n=0;n<count;n++){f.read((char*)&r,sizeof r);assert(f);auto& ws=windows[r.window];if(!first[r.window])first[r.window]=r.frame;
  auto& x=ws[r.frame-first[r.window]];const auto o=r.osc,i=r.slot;assert(!x.filled[o][i]);x.filled[o][i]=true;x.rate[o][i]=r.rate;x.detune[o][i]=r.detune;x.amount[o][i]=r.amount;x.previous[o][i]=r.previous;x.age[o][i]=r.age;x.sourceN[o][i]=r.sourceN;
  std::copy_n(r.ratios,16,x.ratios[o]);std::copy_n(r.spreads,16,geo.spread[o]);std::copy_n(r.before,16,x.phase[o][i]);std::copy_n(r.after,16,x.after[o][i]);x.actual[o][i]={r.mid,r.side};
 }
 (void)tables();for(int w=0;w<4;w++){auto& fs=windows[w];for(auto& f:fs)for(auto& o:f.filled)for(bool x:o)assert(x);
  for(int o=0;o<2;o++){geo.lo[o]=1e9;geo.hi[o]=geo.sMax[o]=0;
   for(int i=0;i<16;i++){double r=fs[0].ratios[o][i],s=fs[1].ratios[o][i]-r,k=geo.spread[o][i];geo.ratio[o][i]=r;geo.slope[o][i]=s;geo.coeff[o][i][0]=r;geo.coeff[o][i][1]=s;geo.coeff[o][i][2]=r*k;geo.coeff[o][i][3]=s*k;
    for(uint32_t j=0;j<block;j++)assert(fs[j].ratios[o][i]==r+j*s);
    geo.lo[o]=std::min({geo.lo[o],r,r+(block-1)*s});geo.hi[o]=std::max({geo.hi[o],r,r+(block-1)*s});geo.sMax[o]=std::max(geo.sMax[o],std::abs(k));}
  }
  std::vector<Output> ref(block),out(block);reset();const auto a=baseline<true>(fs,ref);
  double rawMax=0;uint64_t rawCount=0;
  for(int o=0;o<2;o++)for(int i=0;i<Slots;i++){for(int k=0;k<16;k++)assert(states[o][i].phase[k]==fs.back().after[o][i][k]);for(uint32_t j=63;j<block;j++)for(int c=0;c<2;c++){rawMax=std::max(rawMax,std::abs(double(ref[j].x[o][i][c])-fs[j].actual[o][i][c]));++rawCount;}}
  reset();const auto b=bank<true>(fs,out);
  if(a.wrap!=b.wrap||a.split!=b.split||a.back!=b.back){std::fprintf(stderr,"count mismatch %llu/%llu %llu/%llu\n",(unsigned long long)a.wrap,(unsigned long long)b.wrap,(unsigned long long)a.split,(unsigned long long)b.split);return 3;}
  double error=0,energy=0,max=0,phase=0;
  for(int o=0;o<2;o++)for(int i=0;i<Slots;i++){for(int k=0;k<16;k++){double d=std::abs(states[o][i].phase[k]-fs.back().after[o][i][k]);phase=std::max(phase,std::min(d,1-d));}
   for(uint32_t j=0;j<block;j++)for(int c=0;c<2;c++){double v=ref[j].x[o][i][c],e=out[j].x[o][i][c]-v;error+=e*e;energy+=v*v;max=std::max(max,std::abs(e));}}
  assert(phase==0&&max==0);
  std::vector<double> ms[2];for(int rep=0;rep<28;rep++)for(int z=0;z<2;z++){int k=(rep&1)?1-z:z;reset();auto st=Clock::now();if(k)bank<false>(fs,out);else baseline<false>(fs,out);auto en=Clock::now();if(rep>=2)ms[k].push_back(std::chrono::duration<double,std::milli>(en-st).count());}
  std::printf("%u,%d,%llu,%llu,%llu,%llu,%llu,%.12g,%.9f,%.12g,%llu,%.12g,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",block,w,(unsigned long long)a.wrap,(unsigned long long)a.split,(unsigned long long)a.back,(unsigned long long)b.checks,(unsigned long long)b.candidateLanes,phase,10*std::log10(error/energy),max,(unsigned long long)rawCount,rawMax,pct(ms[0],.5),pct(ms[1],.5),pct(ms[0],.95),pct(ms[1],.95),pct(ms[0],1),pct(ms[1],1));std::fflush(stdout);
 }
}

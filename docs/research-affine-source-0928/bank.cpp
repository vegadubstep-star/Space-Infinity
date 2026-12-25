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
struct alignas(32) Group{
 // Four notes in SIMD lanes; each has independent phase/events/state.
 double prefix[4][4]{},clock[4]{},minThreshold[4]{},lastSplit[4]{};
 // Four raw segment/channel moments, six terms by lane.
 double moment[4][6][4]{};
 double p0[4][16]{},threshold[4][16]{};
 int group[4][16]{},turn[4][16]{};
};
static Group groups[2][6];
static inline double dot(const double* a,const double* b){
 auto v=_mm256_mul_pd(_mm256_loadu_pd(a),_mm256_loadu_pd(b));auto h=_mm_add_pd(_mm256_castpd256_pd128(v),_mm256_extractf128_pd(v,1));return _mm_cvtsd_f64(_mm_hadd_pd(h,h));
}
static inline double phaseAt(const Group& g,int lane,int o,int i,const double* f){
 return g.p0[lane][i]+dot(geo.coeff[o][i],f);
}
static inline void change(Group& g,int lane,int o,int i,int seg,int turn,bool add){
 const double w=add?geo.w[o][0][i]:-double(geo.w[o][0][i]),sd=w*geo.w[o][1][i];
 const auto* c=geo.coeff[o][i];const double v[]={g.p0[lane][i]-turn,c[0],c[1],c[2],c[3],1.};
 for(int k=0;k<6;k++){g.moment[seg*2][k][lane]+=w*v[k];g.moment[seg*2+1][k][lane]+=sd*v[k];}
}
static inline void next(Group& g,int l,int i,double ph,double split){
 double d=split-ph;if(d<=0)d+=1.;
 g.threshold[l][i]=g.clock[l]+std::max(0.,std::min(1-ph,d)-2e-12);
}
static inline double min4x4(const double* t){
 auto a=_mm256_min_pd(_mm256_load_pd(t),_mm256_load_pd(t+4));
 auto b=_mm256_min_pd(_mm256_load_pd(t+8),_mm256_load_pd(t+12));
 auto m=_mm256_min_pd(a,b);auto h=_mm_min_pd(_mm256_castpd256_pd128(m),_mm256_extractf128_pd(m,1));
 return _mm_cvtsd_f64(_mm_min_pd(h,_mm_shuffle_pd(h,h,1)));
}
static void startLane(Group& g,int l,int o,const Frame& f,int note){
 auto& s=states[o][note];start(s,f,o,note);
 for(int k=0;k<4;k++)g.prefix[k][l]=0;
 for(int c=0;c<4;c++)for(int k=0;k<6;k++)g.moment[c][k][l]=0;
 g.clock[l]=0;g.lastSplit[l]=warpstudy::Shape::prepare(o+2,f.previous[o][note]).split;
 for(int i=0;i<16;i++){g.p0[l][i]=s.phase[i];g.group[l][i]=s.phase[i]>=g.lastSplit[l];g.turn[l][i]=0;
  change(g,l,o,i,g.group[l][i],0,true);next(g,l,i,s.phase[i],g.lastSplit[l]);}
 g.minThreshold[l]=min4x4(g.threshold[l]);
}
static inline int bit(unsigned n){
#if defined(_MSC_VER)
 unsigned long z;_BitScanForward(&z,n);return int(z);
#else
 return __builtin_ctz(n);
#endif
}
template<bool Count,int O> static void tickGroup(Group& g,const Frame& f,Output& result,int groupNo,int j,Stats& count){
 const int base=groupNo*4;for(int l=0;l<4;l++)if(states[O][base+l].age!=f.age[O][base+l])startLane(g,l,O,f,base+l);
 const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
 auto rate=_mm256_load_pd(f.rate[O]+base),det=_mm256_load_pd(f.detune[O]+base),amount=_mm256_load_pd(f.amount[O]+base);
 auto split=_mm256_set1_pd(.5),A=zero,B=zero;
 if constexpr(O==0){A=_mm256_mul_pd(_mm256_set1_pd(2.),_mm256_add_pd(one,amount));B=_mm256_mul_pd(_mm256_set1_pd(2.),_mm256_sub_pd(one,amount));}
 else {split=_mm256_add_pd(split,_mm256_mul_pd(_mm256_set1_pd(.45),amount));A=_mm256_div_pd(one,split);B=_mm256_div_pd(one,_mm256_sub_pd(one,split));}
 const auto priorSplit=_mm256_load_pd(g.lastSplit),ds=_mm256_sub_pd(split,priorSplit);
 auto absDet=_mm256_andnot_pd(_mm256_set1_pd(-0.),det),d=_mm256_mul_pd(absDet,_mm256_set1_pd(geo.sMax[O]));
 const auto minStep=_mm256_mul_pd(_mm256_mul_pd(rate,_mm256_set1_pd(geo.lo[O])),_mm256_sub_pd(one,d));
 const auto maxStep=_mm256_mul_pd(_mm256_mul_pd(rate,_mm256_set1_pd(geo.hi[O])),_mm256_add_pd(one,d));
 // Research replay only. Real implementation needs qualified full fallback.
 if(_mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(minStep,_mm256_add_pd(ds,_mm256_set1_pd(1e-12)),_CMP_GT_OQ),_mm256_cmp_pd(maxStep,_mm256_set1_pd(.5),_CMP_LT_OQ)))!=15)std::abort();
 const auto rd=_mm256_mul_pd(rate,det),jj=_mm256_set1_pd(j);
 __m256d pre[4],post[4];for(int k=0;k<4;k++)pre[k]=_mm256_load_pd(g.prefix[k]);
 post[0]=_mm256_add_pd(pre[0],rate);post[1]=_mm256_add_pd(pre[1],_mm256_mul_pd(jj,rate));
 post[2]=_mm256_add_pd(pre[2],rd);post[3]=_mm256_add_pd(pre[3],_mm256_mul_pd(jj,rd));
 for(int k=0;k<4;k++)_mm256_store_pd(g.prefix[k],post[k]);
 auto clock=_mm256_add_pd(_mm256_load_pd(g.clock),_mm256_add_pd(_mm256_add_pd(maxStep,_mm256_max_pd(zero,_mm256_sub_pd(zero,ds))),_mm256_set1_pd(1e-15)));
 _mm256_store_pd(g.clock,clock);
 unsigned lanes=unsigned(_mm256_movemask_pd(_mm256_cmp_pd(clock,_mm256_load_pd(g.minThreshold),_CMP_GE_OQ)));
 if(lanes){
  // Transpose prefix from four note lanes to one scalar event address.
  alignas(32) double p0[4][4],p1[4][4],spl[4];_mm256_store_pd(spl,split);
  for(int k=0;k<4;k++){_mm256_store_pd(p0[k],pre[k]);_mm256_store_pd(p1[k],post[k]);}
  while(lanes){
   const int l=bit(lanes);lanes&=lanes-1;const int note=base+l;auto& s=states[O][note].stack;
   if constexpr(Count)++count.candidateLanes;
   const double bef[]={p0[0][l],p0[1][l],p0[2][l],p0[3][l]},aft[]={p1[0][l],p1[1][l],p1[2][l],p1[3][l]};
   const auto clk=_mm256_set1_pd(g.clock[l]);unsigned mask=0;
   for(int k=0;k<16;k+=4)mask|=unsigned(_mm256_movemask_pd(_mm256_cmp_pd(clk,_mm256_load_pd(g.threshold[l]+k),_CMP_GE_OQ)))<<k;
   while(mask){
    const int i=bit(mask);mask&=mask-1;if constexpr(Count)++count.checks;
    const double v=phaseAt(g,l,O,i,bef),old=v-std::floor(v),step=(f.rate[O][note]*f.ratios[O][i])*(1+f.detune[O][note]*geo.spread[O][i]),e=old+step;
    const double d0=old-g.lastSplit[l],d1=e-spl[l],delta=spl[l]-g.lastSplit[l];const auto nn=int64_t(f.sourceN[O][note]);const float w=geo.w[O][0][i],st=w*geo.w[O][1][i];
    auto at=[&](double t){return warpstudy::Shape::prepare(O+2,f.previous[O][note]+(f.amount[O][note]-f.previous[O][note])*t);};
    if(e>=1.){double t=std::min(1.,(1-old)/step);auto sh=at(t);s.event<false,Count,true>(tables(),nn,t,-2.f,float((sh.A-sh.B)*step),w,st);if constexpr(Count)++count.wrap;}
    for(int k=0;k<=1;k++)if(d0<k&&d1>=k){double t=std::min(1.,(k-d0)/(step-delta));auto sh=at(t);s.event<false,Count,false>(tables(),nn,t,0.f,float((sh.B-sh.A)*(step-delta)),w,st);if constexpr(Count)++count.split;}
    const double z=phaseAt(g,l,O,i,aft);const int turn=int(std::floor(z)),seg=z-turn>=spl[l];
    if(turn!=g.turn[l][i]||seg!=g.group[l][i]){change(g,l,O,i,g.group[l][i],g.turn[l][i],false);change(g,l,O,i,seg,turn,true);g.turn[l][i]=turn;g.group[l][i]=seg;}
    next(g,l,i,z-turn,spl[l]);
   }g.minThreshold[l]=min4x4(g.threshold[l]);
  }
 }
 _mm256_store_pd(g.lastSplit,split);
 const auto off=_mm256_sub_pd(_mm256_mul_pd(_mm256_sub_pd(A,B),split),one);
 for(int ch=0;ch<2;ch++){
  auto raw=[&](int c,__m256d slope,__m256d intercept){
    auto p=_mm256_load_pd(g.moment[c][0]);
    for(int k=0;k<4;k++)p=_mm256_add_pd(p,_mm256_mul_pd(_mm256_load_pd(g.moment[c][k+1]),post[k]));
    return _mm256_add_pd(_mm256_mul_pd(p,slope),_mm256_mul_pd(_mm256_load_pd(g.moment[c][5]),intercept));
  };
  auto rawv=_mm256_add_pd(raw(ch,A,_mm256_set1_pd(-1.)),raw(ch+2,B,off));
  alignas(16) float v[4];_mm_store_ps(v,_mm256_cvtpd_ps(rawv));
  for(int l=0;l<4;l++){int note=base+l;auto& s=states[O][note].stack;auto n=int64_t(f.sourceN[O][note]);int p=s.wrap(n),r=s.wrap(n-aggregate::delay);
    s.raw[ch][p]=v[l];result.x[O][note][ch]=s.raw[ch][r]+s.cor[ch][r];s.cor[ch][r]=0;}
 }
}
template<bool Count> static Stats bank(const std::vector<Frame>& fs,std::vector<Output>& out){
 Stats count{};for(int j=0;j<int(fs.size());j++){auto& f=fs[j];auto& y=out[j];
 for(int g=0;g<6;g++){tickGroup<Count,0>(groups[0][g],f,y,g,j,count);tickGroup<Count,1>(groups[1][g],f,y,g,j,count);}}
 for(int o=0;o<2;o++)for(int n=0;n<Slots;n++){auto& g=groups[o][n/4];int l=n%4;double pre[]={g.prefix[0][l],g.prefix[1][l],g.prefix[2][l],g.prefix[3][l]};
 for(int i=0;i<16;i++){double v=phaseAt(g,l,o,i,pre);states[o][n].phase[i]=v-std::floor(v);}}
 return count;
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
  assert(phase<1e-9&&max<1e-4);
  std::vector<double> ms[2];for(int rep=0;rep<28;rep++)for(int z=0;z<2;z++){int k=(rep&1)?1-z:z;reset();auto st=Clock::now();if(k)bank<false>(fs,out);else baseline<false>(fs,out);auto en=Clock::now();if(rep>=2)ms[k].push_back(std::chrono::duration<double,std::milli>(en-st).count());}
  std::printf("%u,%d,%llu,%llu,%llu,%llu,%llu,%.12g,%.9f,%.12g,%llu,%.12g,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",block,w,(unsigned long long)a.wrap,(unsigned long long)a.split,(unsigned long long)a.back,(unsigned long long)b.checks,(unsigned long long)b.candidateLanes,phase,10*std::log10(error/energy),max,(unsigned long long)rawCount,rawMax,pct(ms[0],.5),pct(ms[1],.5),pct(ms[0],.95),pct(ms[1],.95),pct(ms[0],1),pct(ms[1],1));std::fflush(stdout);
 }
}

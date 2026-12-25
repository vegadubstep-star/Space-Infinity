#include "Aggregate.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <tuple>
#include <vector>
#include <fstream>
#include <string>
#include <limits>
using Clock=std::chrono::steady_clock;
using Pair=std::array<float,2>;
struct Record{uint64_t frame,age,sourceN;uint32_t slot,osc,mode,window;double rate,detune,ratios[16],spreads[16],before[16],after[16];float amount,previous,gain,width,mid,side;};
static_assert(sizeof(Record)==592);
struct Packet{std::vector<Record> rows;aggregate::Stack state;std::array<double,16> phase;std::vector<Pair> out,ref;};
using Packets=std::vector<Packet>;
static float weight[2][2][16];
struct Stats{long long wrap=0,split=0,back=0,tile=0,fallback=0;};
static const auto& tables(){static const warpstudy::Ramp ramp(infinity::nativeedge::table(true));static const aggregate::Tables t(infinity::nativeedge::table(true),ramp);return t;}
static void steps(const Record& r,double* v) {
 for(int i=0;i<16;i+=4){auto rate=_mm256_mul_pd(_mm256_set1_pd(r.rate),_mm256_loadu_pd(r.ratios+i));auto d=_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(r.detune),_mm256_loadu_pd(r.spreads+i)));_mm256_store_pd(v+i,_mm256_mul_pd(rate,d));}
}
template<bool C> static void baseline(Packet& p,int begin,int end) {
 auto& s=p.state;
 for(int j=begin;j<end;++j){const auto& r=p.rows[j];alignas(32) double v[16];steps(r,v);p.out[j]=s.tick<false,C,true>(tables(),int64_t(r.sourceN),v,weight[r.osc][0],weight[r.osc][1],r.mode,r.previous,r.amount,p.phase.data());}
}
struct Event{int target;uint8_t tap;bool wrap;};
struct Prefix{double r,dr,rd,drd;};
struct Scratch {Prefix p[257];warpstudy::Shape shape[257];Event ev[256][32];uint8_t n[256];};
static Scratch scratch;
double vdot(__m256d a,__m256d b){auto v=_mm256_mul_pd(a,b);auto z=_mm_add_pd(_mm256_castpd256_pd128(v),_mm256_extractf128_pd(v,1));return _mm_cvtsd_f64(_mm_hadd_pd(z,z));}
// Streaming forward-event clock: no future note-control reads. Geometry
// upper/lower bounds come from explicitly known affine shared segment.
// Any unsupported relative reversal falls back to the complete baseline.
template<bool C,int Basis> static void affineImpl(Packet& p,int begin,int end,Stats& totals){
 const int n=end-begin;auto& s=p.state;auto* r=p.rows.data()+begin;const auto osc=r->osc;const auto mode=r->mode;
 auto* w=weight[osc][0];auto* st=weight[osc][1];
 alignas(32) double ratio[16],slope[16],spread[16],p0[16],threshold[16];
 double lo=1e9,hi=0,sMax=0;
 for(int i=0;i<16;i++){
  ratio[i]=r[0].ratios[i];slope[i]=n>1?r[1].ratios[i]-ratio[i]:0.;spread[i]=r[0].spreads[i];p0[i]=p.phase[i];
  lo=std::min({lo,ratio[i],ratio[i]+(n-1)*slope[i]});hi=std::max({hi,ratio[i],ratio[i]+(n-1)*slope[i]});sMax=std::max(sMax,std::abs(spread[i]));
 }
 alignas(32) __m256d coeff[16];
 alignas(32) double moments[6][4]{};
 int group[16]{},turn[16]{};
 Prefix pref{};double clock=0,minThreshold=std::numeric_limits<double>::infinity();
 auto shape=warpstudy::Shape::prepare(mode,r[0].previous);
 for(int i=0;i<16;i++) coeff[i]=_mm256_setr_pd(ratio[i],slope[i],ratio[i]*spread[i],slope[i]*spread[i]);
 auto phaseAt=[&](int i,const Prefix& f){
  if constexpr(Basis==1)return p0[i]+ratio[i]*f.r;
  if constexpr(Basis==2)return p0[i]+ratio[i]*f.r+slope[i]*f.dr;
  return p0[i]+vdot(coeff[i],_mm256_loadu_pd(&f.r));
 };
 auto change=[&](int i,int g,int k,bool add){
  double m=add?w[i]:-double(w[i]),sd=m*st[i];
  const double x[]={p0[i]-k,ratio[i],slope[i],ratio[i]*spread[i],slope[i]*spread[i],1.};
  for(int j=0;j<=Basis;j++){moments[j][g*2]+=m*x[j];moments[j][g*2+1]+=sd*x[j];}
  moments[5][g*2]+=m;moments[5][g*2+1]+=sd;
 };
 auto next=[&](int i,double ph,double split){
    double d=split-ph;if(d<=0)d+=1;
    // Generous conservative numerical guard, never skip near-edge candidates.
    threshold[i]=clock+std::max(0.,std::min(1-ph,d)-2e-12);
 };
 for(int i=0;i<16;i++){group[i]=p0[i]>=shape.split;change(i,group[i],0,true);next(i,p0[i],shape.split);minThreshold=std::min(minThreshold,threshold[i]);}
 if constexpr(C)++totals.tile;
 for(int j=0;j<n;j++){
  const auto& x=r[j];const auto sh=warpstudy::Shape::prepare(mode,x.amount);
  const double ds=sh.split-shape.split;
  const double minStep=x.rate*lo*(1-std::abs(x.detune)*sMax),maxStep=x.rate*hi*(1+std::abs(x.detune)*sMax);
  if(!(minStep>ds+1e-12&&maxStep<.5)){
    for(int i=0;i<16;i++){const double v=phaseAt(i,pref);p.phase[i]=v-std::floor(v);}
    if constexpr(C)++totals.fallback;baseline<C>(p,begin+j,end);return;
  }
  const auto prev=pref;const double rd=x.rate*x.detune;
  pref={pref.r+x.rate,pref.dr+j*x.rate,pref.rd+rd,pref.drd+j*rd};
  clock+=maxStep+std::max(0.,-ds)+1e-15;
  const auto nn=int64_t(x.sourceN);
  if(clock>=minThreshold){
    minThreshold=std::numeric_limits<double>::infinity();
    const auto c=_mm256_set1_pd(clock);
    unsigned mask=0;
    for(int k=0;k<16;k+=4)mask|=unsigned(_mm256_movemask_pd(_mm256_cmp_pd(c,_mm256_load_pd(threshold+k),_CMP_GE_OQ)))<<k;
    while(mask){
#if defined(_MSC_VER)
      unsigned long i;_BitScanForward(&i,mask);
#else
      const int i=__builtin_ctz(mask);
#endif
      mask&=mask-1;
      {
      const double pa=phaseAt(i,prev),old=pa-std::floor(pa);
      const double step=(x.rate*x.ratios[i])*(1+x.detune*x.spreads[i]),e=old+step;
      const bool wrap=e>=1.;
      const double d0=old-shape.split,d1=e-sh.split;
      auto eventAt=[&](double t){return warpstudy::Shape::prepare(mode,double(x.previous)+(double(x.amount)-x.previous)*t);};
      if(wrap){
       const double t=std::min(1.,(1-old)/step);const auto at=eventAt(t);
       s.event<false,C,true>(tables(),nn,t,-2.f,float((at.A-at.B)*step),w[i],w[i]*st[i]);if constexpr(C)++totals.wrap;
      }
      for(int k=0;k<=1;k++)if(d0<k&&d1>=k){
       const double t=std::min(1.,(k-d0)/(step-ds));const auto at=eventAt(t);
       s.event<false,C,false>(tables(),nn,t,0.f,float((at.B-at.A)*(step-ds)),w[i],w[i]*st[i]);if constexpr(C)++totals.split;
      }
      const double v=phaseAt(i,pref);int k=int(std::floor(v)),g=(v-k)>=sh.split;
      if(g!=group[i]||k!=turn[i]){change(i,group[i],turn[i],false);change(i,g,k,true);group[i]=g;turn[i]=k;}
      next(i,v-k,sh.split);
     }
     }
    auto m01=_mm256_min_pd(_mm256_load_pd(threshold),_mm256_load_pd(threshold+4));
    auto m23=_mm256_min_pd(_mm256_load_pd(threshold+8),_mm256_load_pd(threshold+12));
    auto mm=_mm256_min_pd(m01,m23);
    auto h=_mm_min_pd(_mm256_castpd256_pd128(mm),_mm256_extractf128_pd(mm,1));
    minThreshold=_mm_cvtsd_f64(_mm_min_pd(h,_mm_shuffle_pd(h,h,1)));
  }
  const int idx=s.wrap(nn),out=s.wrap(nn-aggregate::delay);
  auto ph=_mm256_load_pd(moments[0]);
  ph=_mm256_add_pd(ph,_mm256_mul_pd(_mm256_load_pd(moments[1]),_mm256_set1_pd(pref.r)));
  if constexpr(Basis>=2)ph=_mm256_add_pd(ph,_mm256_mul_pd(_mm256_load_pd(moments[2]),_mm256_set1_pd(pref.dr)));
  if constexpr(Basis==4)ph=_mm256_add_pd(ph,_mm256_mul_pd(_mm256_load_pd(moments[3]),_mm256_set1_pd(pref.rd)));
  if constexpr(Basis==4)ph=_mm256_add_pd(ph,_mm256_mul_pd(_mm256_load_pd(moments[4]),_mm256_set1_pd(pref.drd)));
  const double offset=(sh.A-sh.B)*sh.split-1;
  auto raw=_mm256_add_pd(_mm256_mul_pd(ph,_mm256_setr_pd(sh.A,sh.A,sh.B,sh.B)),_mm256_mul_pd(_mm256_load_pd(moments[5]),_mm256_setr_pd(-1.,-1.,offset,offset)));
  auto sum=_mm_add_pd(_mm256_castpd256_pd128(raw),_mm256_extractf128_pd(raw,1));
  alignas(16) double m[2];_mm_store_pd(m,sum);
  for(int ch=0;ch<2;ch++){
    s.raw[ch][idx]=float(m[ch]);p.out[begin+j][ch]=s.raw[ch][out]+s.cor[ch][out];s.cor[ch][out]=0;
  }
  shape=sh;
 }
 for(int i=0;i<16;i++){const double v=phaseAt(i,pref);p.phase[i]=v-std::floor(v);}
}
template<bool C> static void affine(Packet& p,int begin,int end,Stats& totals){
 // Replay-only topology proof. A future plugin selects from exact control
 // dependency graph, not from a guessed held parameter value.
 auto* r=p.rows.data();bool detZero=true;for(int j=begin;j<end;j++)detZero&=r[j].detune==0.;
 if(detZero){bool held=true;for(int i=0;i<16;i++)held&=r[begin].ratios[i]==r[end-1].ratios[i];
  if(held)affineImpl<C,1>(p,begin,end,totals);else affineImpl<C,2>(p,begin,end,totals);}
 else affineImpl<C,4>(p,begin,end,totals);
}
static void reset(Packets& ps){for(auto&p:ps){p.state={};std::copy_n(p.rows[0].before,16,p.phase.begin());}}
template<bool C> static Stats render(Packets& ps,int tile){
 Stats stat{};
 for(auto&p:ps){int n=int(p.rows.size());if(tile==0)baseline<C>(p,0,n);else for(int j=0;j<n;j+=tile)affine<C>(p,j,std::min(n,j+tile),stat);}
 if constexpr(C)for(auto&p:ps){stat.wrap+=p.state.wraps;stat.split+=p.state.splits;stat.back+=p.state.backwards;}
 return stat;
}
static double pct(std::vector<double> v,double q){std::sort(v.begin(),v.end());auto x=q*(v.size()-1);auto i=size_t(x);return v[i]+(x-i)*(v[std::min(i+1,v.size()-1)]-v[i]);}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 std::ifstream f(argv[1],std::ios::binary);char magic[8];uint64_t count;uint32_t block,sz;f.read(magic,8);f.read((char*)&count,8);f.read((char*)&block,4);f.read((char*)&sz,4);f.read((char*)weight,sizeof weight);assert(std::memcmp(magic,"SIPK0001",8)==0&&sz==592);
 std::array<Packets,4> windows;std::map<std::tuple<int,int,int,uint64_t>,size_t> index;
 Record r{};for(uint64_t i=0;i<count;i++){f.read((char*)&r,sizeof r);assert(f);auto& ps=windows[r.window];auto key=std::make_tuple(r.window,r.slot,r.osc,r.age);
  if(!index.count(key)){index[key]=ps.size();ps.emplace_back();}ps[index[key]].rows.push_back(r);}
 (void)tables();
 for(int window=0;window<4;window++){
  auto& ps=windows[window];uint64_t rows=0;double actualMax=0,actualEnergy=0,actualError=0;long long actualN=0;
  for(auto&p:ps){int n=int(p.rows.size());p.out.resize(n);p.ref.resize(n);rows+=n;
   for(int i=0;i<16;i++){double slope=n>1?p.rows[1].ratios[i]-p.rows[0].ratios[i]:0;
    for(int j=0;j<n;j++){assert(p.rows[j].ratios[i]==p.rows[0].ratios[i]+j*slope);assert(p.rows[j].spreads[i]==p.rows[0].spreads[i]);}}
  }
  reset(ps);const auto a=render<true>(ps,0);
  for(auto&p:ps){p.ref=p.out;
   for(int i=0;i<16;i++)assert(p.phase[i]==p.rows.back().after[i]);
   // History from before capture is intentionally not reconstructed. Influence
   // of preceding event support ends at sample 62 (delay32+max event offset30).
   for(size_t j=63;j<p.rows.size();j++)for(int c=0;c<2;c++){double x=c?p.rows[j].side:p.rows[j].mid,e=p.ref[j][c]-x;actualMax=std::max(actualMax,std::abs(e));actualEnergy+=x*x;actualError+=e*e;++actualN;}
  }
  for(int tile:{8,32,int(block)}){
   reset(ps);auto b=render<true>(ps,tile);assert(a.wrap==b.wrap&&a.split==b.split&&a.back==b.back);
   double phase=0,err=0,energy=0,max=0;
   for(auto&p:ps){for(int i=0;i<16;i++){double d=std::abs(p.phase[i]-p.rows.back().after[i]);phase=std::max(phase,std::min(d,1-d));}
    for(size_t j=0;j<p.rows.size();j++)for(int c=0;c<2;c++){double x=p.ref[j][c],e=p.out[j][c]-x;err+=e*e;energy+=x*x;max=std::max(max,std::abs(e));}}
   assert(phase<1e-9&&max<1e-4);
   std::vector<double> ms[2];for(int rep=0;rep<16;rep++)for(int z=0;z<2;z++){int which=(rep&1)?1-z:z;reset(ps);auto st=Clock::now();render<false>(ps,which?tile:0);auto en=Clock::now();if(rep>=2)ms[which].push_back(std::chrono::duration<double,std::milli>(en-st).count());}
   std::printf("%u,%d,%d,%zu,%llu,%lld,%lld,%lld,%lld,%lld,%.12g,%.9f,%.12g,%lld,%.12g,%.9f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",block,window,tile,ps.size(),(unsigned long long)rows,a.wrap,a.split,a.back,b.tile,b.fallback,phase,10*std::log10(err/energy),max,actualN,actualMax,actualError?10*std::log10(actualError/actualEnergy):-999.,pct(ms[0],.5),pct(ms[1],.5),pct(ms[0],.95),pct(ms[1],.95),pct(ms[0],1.),pct(ms[1],1.));std::fflush(stdout);
  }
 }
}

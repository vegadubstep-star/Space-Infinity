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
template<bool C> static void affine(Packet& p,int begin,int end,Stats& totals){
 const int n=end-begin;auto& s=p.state;auto* r=p.rows.data()+begin;const auto osc=r->osc;const auto mode=r->mode;
 auto* w=weight[osc][0];auto* st=weight[osc][1];
 alignas(32) double ratio[16],slope[16],spread[16],p0[16];
 for(int i=0;i<16;i++){ratio[i]=r[0].ratios[i];slope[i]=n>1?r[1].ratios[i]-ratio[i]:0.;spread[i]=r[0].spreads[i];p0[i]=p.phase[i];}
 // Captured shared affine ratio geometry is qualified independently once over
 // each oscillator/frame window. The actual integration will need explicit ramp state.
 double lo=1e9,hi=0,sMax=0,rateMin=1e9,rateMax=0,detMax=0,splitMax=0;
 for(int i=0;i<16;i++){lo=std::min({lo,ratio[i],ratio[i]+(n-1)*slope[i]});hi=std::max({hi,ratio[i],ratio[i]+(n-1)*slope[i]});sMax=std::max(sMax,std::abs(spread[i]));}
 auto& f=scratch;
 f.p[0]={};f.shape[0]=warpstudy::Shape::prepare(mode,r[0].previous);
 for(int j=0;j<n;j++){
  const double rate=r[j].rate,d=r[j].detune,rd=rate*d;
  rateMin=std::min(rateMin,rate);rateMax=std::max(rateMax,rate);detMax=std::max(detMax,std::abs(d));
  const auto x=f.p[j];f.p[j+1]={x.r+rate,x.dr+j*rate,x.rd+rd,x.drd+j*rd};
  f.shape[j+1]=warpstudy::Shape::prepare(mode,r[j].amount);
  splitMax=std::max(splitMax,f.shape[j+1].split-f.shape[j].split);
 }
 if(!(rateMin*lo*(1-detMax*sMax)>splitMax+1e-12&&rateMax*hi*(1+detMax*sMax)<.5)){
  if constexpr(C)++totals.fallback;
  baseline<C>(p,begin,end);return;
 }
 if constexpr(C)++totals.tile;
 std::fill_n(f.n,n,uint8_t(0));
 alignas(32) __m256d coeff[16];
 for(int i=0;i<16;i++) coeff[i]=_mm256_setr_pd(ratio[i],slope[i],ratio[i]*spread[i],slope[i]*spread[i]);
 auto phaseAt=[&](int i,int j){return p0[i]+vdot(coeff[i],_mm256_loadu_pd(&f.p[j].r));};
 // Preserve event enumeration per tap, wrap before split (same original add order).
 for(int i=0;i<16;i++){
  for(bool wrap:{true,false}){
   auto v=[&](int j){return phaseAt(i,j)-(wrap?0.:f.shape[j].split);};
   const double start=v(0),finish=v(n);const int first=int(std::floor(start))+1;
   const double scale=n/(finish-start);
   for(int k=first;double(k)<=finish;k++){
    int at=std::clamp(int(std::ceil((k-start)*scale)),1,n);
    for(int z=0;z<4&&at<n&&v(at)<k;z++)++at;
    for(int z=0;z<4&&at>1&&v(at-1)>=k;z++)--at;
    if(v(at)<k||(at>1&&v(at-1)>=k)){int l=1,h=n;while(l<h){int m=(l+h)/2;if(v(m)>=k)h=m;else l=m+1;}at=l;}
    auto& e=f.n[at-1];assert(e<32);f.ev[at-1][e++]={k,uint8_t(i),wrap};
   }
  }
 }
 alignas(32) __m256d moments[2][2]{};
 double intercept[2][2]{},mass[2][2]{};
 int group[16]{},turn[16]{};
 auto change=[&](int i,int g,int k,bool add){
  for(int ch=0;ch<2;ch++){double m=ch?double(w[i])*st[i]:w[i];if(!add)m=-m;moments[g][ch]=_mm256_add_pd(moments[g][ch],_mm256_mul_pd(_mm256_set1_pd(m),coeff[i]));intercept[g][ch]+=m*(p0[i]-k);mass[g][ch]+=m;}
 };
 for(int i=0;i<16;i++){group[i]=p0[i]>=f.shape[0].split;change(i,group[i],0,true);}
 for(int j=0;j<n;j++){
  const auto& x=r[j];uint32_t touched=0;auto nn=int64_t(x.sourceN);
  for(int e=0;e<f.n[j];e++){
   const auto a=f.ev[j][e];const int i=a.tap;touched|=uint32_t(1)<<i;
   double pa=phaseAt(i,j),step=(x.rate*x.ratios[i])*(1+x.detune*x.spreads[i]);double ds=f.shape[j+1].split-f.shape[j].split;
   double t=(a.target-(pa-(a.wrap?0.:f.shape[j].split)))/(step-(a.wrap?0.:ds));
   if(!(t>0&&t<=1+1e-9)){std::fprintf(stderr,"event rounding %.17g\n",t);std::abort();}t=std::min(t,1.);
   const auto sh=warpstudy::Shape::prepare(mode,double(x.previous)+(double(x.amount)-x.previous)*t);
   if(a.wrap){s.event<false,C,true>(tables(),nn,t,-2.f,float((sh.A-sh.B)*step),w[i],w[i]*st[i]);if constexpr(C)++totals.wrap;}
   else{s.event<false,C,false>(tables(),nn,t,0.f,float((sh.B-sh.A)*(step-ds)),w[i],w[i]*st[i]);if constexpr(C)++totals.split;}
  }
  while(touched){int i=0;
    // Standard portable bit enumeration, compiled to a bit scan where available.
    while(!(touched&(1u<<i)))++i;touched&=touched-1;
    double v=phaseAt(i,j+1);int k=int(std::floor(v)),g=(v-k)>=f.shape[j+1].split;
    if(g!=group[i]||k!=turn[i]){change(i,group[i],turn[i],false);change(i,g,k,true);group[i]=g;turn[i]=k;}}
  const int idx=s.wrap(nn),out=s.wrap(nn-aggregate::delay);
  const auto sh=f.shape[j+1];auto pf=_mm256_loadu_pd(&f.p[j+1].r);
  for(int ch=0;ch<2;ch++){
   double a=intercept[0][ch]+vdot(moments[0][ch],pf),b=intercept[1][ch]+vdot(moments[1][ch],pf);
   s.raw[ch][idx]=float(sh.A*a+sh.B*b-mass[0][ch]+((sh.A-sh.B)*sh.split-1)*mass[1][ch]);
   p.out[begin+j][ch]=s.raw[ch][out]+s.cor[ch][out];s.cor[ch][out]=0;
  }
 }
 for(int i=0;i<16;i++){double v=phaseAt(i,n);p.phase[i]=v-std::floor(v);}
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

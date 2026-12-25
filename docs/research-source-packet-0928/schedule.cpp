#include "Aggregate.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <cassert>
using Clock=std::chrono::steady_clock;
constexpr int stacks=48,maxBlock=256,blocks=100;
static float weights[16],stereo[16];
static double step[stacks][16],startPhase[stacks][16];
static aggregate::Stack state[stacks];
static double phase[stacks][16];
using Pair=std::array<float,2>;
static Pair result[blocks][stacks][maxBlock],reference[blocks][stacks][maxBlock];
struct Event {double f; uint8_t tap; bool wrap;};
struct Scratch {std::array<std::array<Event,32>,maxBlock> events;std::array<uint8_t,maxBlock> count;};
static Scratch scratch;
struct Counts{uint64_t wrap=0,split=0;};
static const auto& tables(){static const warpstudy::Ramp r(infinity::nativeedge::table(true));static const aggregate::Tables t(infinity::nativeedge::table(true),r);return t;}
static int mode(int slot){return 2+slot%2;}
static float amount(int slot){return slot%2?.72f:.67f;}
static void init(int rate,bool high){
 for(int s=0;s<stacks;s++)for(int i=0;i<16;i++){
  const double f=(high?880.:110.)*std::exp2((s/2%12)/12.);
  step[s][i]=f/rate*(1+.006*(i-7))*(1+.03*(i-7.)/8.);
  startPhase[s][i]=std::fmod(.173*i+.021*(s/2)+.021*(s%2)+.0011,1.);
 }
}
static void reset(){for(auto& s:state)s={};std::memcpy(phase,startPhase,sizeof phase);}
template<bool count> static void scheduled(int s,int block,int n,Pair* out,Counts& totals){
 auto& a=state[s];const auto shape=warpstudy::Shape::prepare(mode(s),amount(s));
 auto& sc=scratch;std::fill_n(sc.count.begin(),n,uint8_t(0));
 double raw[2]{},slopes[2]{};
 for(int i=0;i<16;++i){
  const double p=phase[s][i],d=step[s][i];
  const double v=aggregate::Stack::rawSample(shape,p);
  const double slope=(p<shape.split?shape.A:shape.B)*d;
  const double w=weights[i],side=w*stereo[i];
  raw[0]+=w*v;raw[1]+=side*v;slopes[0]+=w*slope;slopes[1]+=side*slope;
  auto enumerate=[&](double boundary,bool wrap){
   // First strictly future crossing. Start exactly on event: raw already
   // uses right side at start; prior interval would have deposited correction.
   double v=boundary;while(v<=p)v+=1.;
   const double end=p+n*d;
   for(;v<=end;v+=1.){
    const double t=(v-p)/d;
    int j=int(std::ceil(t))-1;
    if(j<0||j>=n)std::abort();
    const double f=t-j;
    if(!(f>0&&f<=1))std::abort();
    auto& c=sc.count[size_t(j)];if(c>=32)std::abort();
    sc.events[size_t(j)][c++]={f,uint8_t(i),wrap};
   }
  };
  // Same order as baseline: original loop per tap, wrap before split.
  enumerate(1.,true);enumerate(shape.split,false);
  const double end=p+n*d;phase[s][i]=end-std::floor(end);
 }
 const auto& t=tables();
 for(int j=0;j<n;j++){
  raw[0]+=slopes[0];raw[1]+=slopes[1];
  for(int ei=0;ei<sc.count[size_t(j)];ei++){
   const auto e=sc.events[size_t(j)][ei];const int i=e.tap;
   const double D=(e.wrap?shape.A-shape.B:shape.B-shape.A)*step[s][i];
   const double J=e.wrap?-2.:0.;
   const double w=weights[i],sd=w*stereo[i];
   const double offset=J+(1-e.f)*D;
   raw[0]+=w*offset;raw[1]+=sd*offset;slopes[0]+=w*D;slopes[1]+=sd*D;
   if(e.wrap){a.event<false,count,true>(t,block*n+j,e.f,-2.f,float(D),weights[i],weights[i]*stereo[i]);if constexpr(count)++totals.wrap;}
   else{a.event<false,count,false>(t,block*n+j,e.f,0.f,float(D),weights[i],weights[i]*stereo[i]);if constexpr(count)++totals.split;}
  }
  const int p=aggregate::Stack::wrap(block*n+j),r=aggregate::Stack::wrap(block*n+j-aggregate::delay);
  for(int ch=0;ch<2;ch++){a.raw[ch][p]=float(raw[ch]);out[j][ch]=a.raw[ch][r]+a.cor[ch][r];a.cor[ch][r]=0;}
 }
}
template<bool count> static std::vector<double> render(int n,bool candidate,Counts& totals){
 std::vector<double> ms;ms.reserve(blocks);
 for(int b=0;b<blocks;b++){
  auto t0=Clock::now();
  for(int s=0;s<stacks;s++){
   if(candidate)scheduled<count>(s,b,n,result[b][s],totals);
   else {
    for(int j=0;j<n;j++)result[b][s][j]=state[s].tick<false,count,true>(tables(),b*n+j,step[s],weights,stereo,mode(s),amount(s),amount(s),phase[s]);
   }
  }
  ms.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t0).count());
 }
 if constexpr(count){if(!candidate)for(auto& a:state){totals.wrap+=a.wraps;totals.split+=a.splits;assert(a.backwards==0);}}
 return ms;
}
double quantile(std::vector<double> a,double q){std::sort(a.begin(),a.end());const double ix=q*(a.size()-1);size_t i=size_t(ix);return a[i]+(ix-i)*(a[std::min(i+1,a.size()-1)]-a[i]);}
int main(){
 for(int i=0;i<16;i++){weights[i]=.03f+.003f*i;stereo[i]=float((i-7.)/8.*.9);}
 (void)tables();
 std::printf("rate,block,high,timed_blocks,wraps,split_events,max_phase_error,relative_rms_db,max_abs_error,base_p50_ms,candidate_p50_ms,base_p99_ms,candidate_p99_ms,base_max_ms,candidate_max_ms\n");
 for(int rate:{48000,96000})for(bool high:{false,true}){
  int n=rate/375;init(rate,high);
  Counts a{},b{};reset();render<true>(n,false,a);std::memcpy(reference,result,sizeof result);
  double expected[stacks][16];std::memcpy(expected,phase,sizeof phase);
  reset();render<true>(n,true,b);
  assert(a.wrap==b.wrap&&a.split==b.split);
  double maxPhase=0,energy=0,error=0,maxError=0;
  for(int s=0;s<stacks;s++)for(int i=0;i<16;i++){double d=std::abs(expected[s][i]-phase[s][i]);maxPhase=std::max(maxPhase,std::min(d,1-d));}
  for(int block=0;block<blocks;block++)for(int s=0;s<stacks;s++)for(int j=0;j<n;j++)for(int ch=0;ch<2;ch++){
    const double v=reference[block][s][j][ch],e=double(result[block][s][j][ch])-v;energy+=v*v;error+=e*e;maxError=std::max(maxError,std::abs(e));
  }
  assert(maxPhase<1e-8&&maxError<1e-4);
  std::vector<double> times[2];for(int rep=0;rep<6;rep++)for(int i:{0,1}){
   int candidate=(rep&1)?1-i:i;Counts unused{};reset();
   auto t=render<false>(n,candidate!=0,unused);times[candidate].insert(times[candidate].end(),t.begin()+2,t.end());
  }
  std::printf("%d,%d,%d,%zu,%llu,%llu,%.12g,%.6f,%.12g,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",rate,n,int(high),times[0].size(),(unsigned long long)a.wrap,(unsigned long long)a.split,maxPhase,10*std::log10(error/energy),maxError,quantile(times[0],.5),quantile(times[1],.5),quantile(times[0],.99),quantile(times[1],.99),quantile(times[0],1),quantile(times[1],1));std::fflush(stdout);
 }
}

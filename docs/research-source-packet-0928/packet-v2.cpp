#include "Aggregate.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
using Clock=std::chrono::steady_clock;
constexpr int stacks=48,maxBlock=256,blocks=80;
using Pair=std::array<float,2>;
struct Control{double rate,detune;float amount;};
static Control input[blocks][stacks][maxBlock+1];
static Pair output[blocks][stacks][maxBlock],reference[blocks][stacks][maxBlock];
static double startPhase[stacks][16],phase[stacks][16],ratios[16],spread[16];
static float weights[16],stereo[16];
static aggregate::Stack state[stacks];
struct Event{int turn;uint8_t tap;bool wrap;};
struct Scratch{
 double prefixR[maxBlock+1],prefixD[maxBlock+1];warpstudy::Shape shape[maxBlock+1];
 Event events[maxBlock][32];uint8_t count[maxBlock];
};
static Scratch sc;
struct Counts{uint64_t wraps=0,splits=0,backwards=0,scheduled=0,fallback=0;};
static const auto& tables(){static const warpstudy::Ramp ramp(infinity::nativeedge::table(true));static const aggregate::Tables t(infinity::nativeedge::table(true),ramp);return t;}
static int mode(int s){return 2+s%2;}
static void init(int rate,bool high,int motion){
 int n=rate/375;
 for(int s=0;s<stacks;s++){
  const double f=(high?880.:110.)*std::exp2((s/2%12)/12.);
  for(int i=0;i<16;i++)startPhase[s][i]=std::fmod(.173*i+.021*(s/2)+.021*(s%2)+.0011,1.);
  for(int b=0;b<blocks;b++)for(int j=0;j<=n;j++){
   const auto t=double(b*n+j)/rate;
   const double pitch=motion?std::exp2(.06*std::sin(6.283185307179586*motion*t+.13*s)/12.):1.;
   input[b][s][j]={f*pitch/rate,motion?.03+.018*std::sin(6.283185307179586*motion*t+.07*s):.03,
     motion?float(.5+.43*std::sin(6.283185307179586*motion*t+.09*s)):float(s%2?.72:.67)};
  }
 }
}
static void reset(){for(auto& s:state)s={};std::memcpy(phase,startPhase,sizeof phase);}
template<bool count> static void baseline(int s,int b,int n,Pair* out){
 auto& a=state[s];const auto* c=input[b][s];
 for(int j=0;j<n;j++){
  alignas(32) double steps[16];
  for(int i=0;i<16;i+=4){auto r=_mm256_mul_pd(_mm256_set1_pd(c[j+1].rate),_mm256_loadu_pd(ratios+i));
   auto d=_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(c[j+1].detune),_mm256_loadu_pd(spread+i)));
   _mm256_store_pd(steps+i,_mm256_mul_pd(r,d));}
  out[j]=a.tick<false,count,true>(tables(),b*n+j,steps,weights,stereo,mode(s),c[j].amount,c[j+1].amount,phase[s]);
 }
}
template<bool count> static void packet(int s,int b,int n,Pair* out,Counts& totals){
 auto& a=state[s];const auto* c=input[b][s];
 double minR=1e9,maxR=0,maxD=0,maxDs=0;
 sc.prefixR[0]=sc.prefixD[0]=0;sc.shape[0]=warpstudy::Shape::prepare(mode(s),c[0].amount);
 for(int j=1;j<=n;j++){
  double rate=c[j].rate,d=c[j].detune;
  if(!(rate>0&&std::isfinite(d)))std::abort();
  minR=std::min(minR,rate);maxR=std::max(maxR,rate);maxD=std::max(maxD,std::abs(d));
  sc.prefixR[j]=sc.prefixR[j-1]+rate;sc.prefixD[j]=sc.prefixD[j-1]+rate*d;
  sc.shape[j]=warpstudy::Shape::prepare(mode(s),c[j].amount);
  maxDs=std::max(maxDs,sc.shape[j].split-sc.shape[j-1].split);
 }
 // Conservative proof of every monotone relative trajectory. Negative or
 // grazing/nonmonotone movement uses complete old sample path for this block.
 if(!(minR*.9*(1-maxD)>maxDs+1e-12&&maxR*1.1*(1+maxD)<.5)){
  if constexpr(count)++totals.fallback;
  baseline<count>(s,b,n,out);return;
 }
 if constexpr(count)++totals.scheduled;
 std::fill_n(sc.count,n,uint8_t(0));
 double p0[16];std::copy_n(phase[s],16,p0);
 auto u=[&](int i,int j){return p0[i]+ratios[i]*(sc.prefixR[j]+spread[i]*sc.prefixD[j]);};
 int group[16]{},turn[16]{};
 // weighted phase intercept, common-rate coefficient, detune coefficient,
 // weight per segment and per mid/side channel
 alignas(32) __m256d sums[2][2]{{_mm256_setzero_pd(),_mm256_setzero_pd()},{_mm256_setzero_pd(),_mm256_setzero_pd()}};
 alignas(32) __m256d tap[16][2],wrapOffset[16][2];
 for(int i=0;i<16;i++)for(int ch=0;ch<2;ch++){
  double w=ch?double(weights[i])*stereo[i]:weights[i];
  tap[i][ch]=_mm256_setr_pd(w*p0[i],w*ratios[i],w*ratios[i]*spread[i],w);
  wrapOffset[i][ch]=_mm256_setr_pd(w,0,0,0);
 }
 auto update=[&](int i,int g,int k,bool add){
  const auto turn=_mm256_set1_pd(double(k));
  for(int ch=0;ch<2;ch++){
   const auto v=_mm256_sub_pd(tap[i][ch],_mm256_mul_pd(wrapOffset[i][ch],turn));
   sums[g][ch]=add?_mm256_add_pd(sums[g][ch],v):_mm256_sub_pd(sums[g][ch],v);
  }
 };
 for(int i=0;i<16;i++){
  group[i]=p0[i]>=sc.shape[0].split;update(i,group[i],0,true);
  auto enumerate=[&](bool wrap){
   auto v=[&](int j){return u(i,j)-(wrap?0.:sc.shape[j].split);};
   const double start=v(0),end=v(n);const int first=int(std::floor(start))+1;
   const double scale=n/(end-start);
   for(int k=first;double(k)<=end;k++){
    // Secant estimate, then bounded local correction. No crossing discarded.
    int at=std::clamp(int(std::ceil((k-start)*scale)),1,n);
    for(int z=0;z<4&&at<n&&v(at)<k;z++)++at;
    for(int z=0;z<4&&at>1&&v(at-1)>=k;z++)--at;
    if(v(at)<k||(at>1&&v(at-1)>=k)){
      int lo=1,hi=n;while(lo<hi){int m=(lo+hi)/2;if(v(m)>=k)hi=m;else lo=m+1;}at=lo;
    }
    int j=at-1;auto& cnt=sc.count[j];if(cnt>=32)std::abort();
    sc.events[j][cnt++]={k,uint8_t(i),wrap};
   }
  };
  enumerate(true);enumerate(false);
 }
 const auto& t=tables();
 for(int j=0;j<n;j++){
  uint32_t touched=0;
  for(int ei=0;ei<sc.count[j];ei++){
   auto e=sc.events[j][ei];const int i=e.tap;touched|=uint32_t(1)<<i;
   const double p=u(i,j),stepNow=c[j+1].rate*ratios[i]*(1+c[j+1].detune*spread[i]);
   const double ds=sc.shape[j+1].split-sc.shape[j].split;
   double f=(e.turn-(p-(e.wrap?0.:sc.shape[j].split)))/(stepNow-(e.wrap?0.:ds));
   // Boundary numerical roundoff only; non-monotone crossing cannot enter.
   if(f<=0||f>1+1e-9)std::abort();f=std::min(1.,f);
   const auto at=warpstudy::Shape::prepare(mode(s),double(c[j].amount)+(double(c[j+1].amount)-c[j].amount)*f);
   if(e.wrap){a.event<false,count,true>(t,b*n+j,f,-2.f,float((at.A-at.B)*stepNow),weights[i],weights[i]*stereo[i]);if constexpr(count)++totals.wraps;}
   else{a.event<false,count,false>(t,b*n+j,f,0.f,float((at.B-at.A)*(stepNow-ds)),weights[i],weights[i]*stereo[i]);if constexpr(count)++totals.splits;}
  }
  while(touched){int i=__builtin_ctz(touched);touched&=touched-1;const double v=u(i,j+1);const int k=int(std::floor(v)),g=(v-k)>=sc.shape[j+1].split;
   if(g!=group[i]||k!=turn[i]){update(i,group[i],turn[i],false);group[i]=g;turn[i]=k;update(i,g,k,true);}}
  const int p=aggregate::Stack::wrap(b*n+j),r=aggregate::Stack::wrap(b*n+j-aggregate::delay);
  const auto& sh=sc.shape[j+1];const double R=sc.prefixR[j+1],D=sc.prefixD[j+1];
  for(int ch=0;ch<2;ch++){
   const auto mulL=_mm256_setr_pd(sh.A,sh.A*R,sh.A*D,-1.);
   const auto mulH=_mm256_setr_pd(sh.B,sh.B*R,sh.B*D,(sh.A-sh.B)*sh.split-1.);
   const auto y=_mm256_add_pd(_mm256_mul_pd(sums[0][ch],mulL),_mm256_mul_pd(sums[1][ch],mulH));
   const auto z=_mm_add_pd(_mm256_castpd256_pd128(y),_mm256_extractf128_pd(y,1));
   const double v=_mm_cvtsd_f64(_mm_hadd_pd(z,z));
   a.raw[ch][p]=float(v);out[j][ch]=a.raw[ch][r]+a.cor[ch][r];a.cor[ch][r]=0;
  }
 }
 for(int i=0;i<16;i++){double v=u(i,n);phase[s][i]=v-std::floor(v);}
}
template<bool count> static std::vector<double> render(int n,bool candidate,Counts& totals){
 std::vector<double> ms;ms.reserve(blocks);
 for(int b=0;b<blocks;b++){
  const auto t0=Clock::now();
  for(int s=0;s<stacks;s++){
   if(candidate)packet<count>(s,b,n,output[b][s],totals);else baseline<count>(s,b,n,output[b][s]);
  }
  ms.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t0).count());
 }
 if constexpr(count)for(auto& a:state){totals.wraps+=a.wraps;totals.splits+=a.splits;totals.backwards+=a.backwards;}
 return ms;
}
double q(std::vector<double> a,double p){std::sort(a.begin(),a.end());const double ix=p*(a.size()-1);size_t i=size_t(ix);return a[i]+(ix-i)*(a[std::min(i+1,a.size()-1)]-a[i]);}
int main(){
 for(int i=0;i<16;i++){ratios[i]=1+.006*(i-7);spread[i]=(i-7.)/8.;weights[i]=.03f+.003f*i;stereo[i]=float(spread[i]*.9);}
 (void)tables();
 std::printf("rate,block,high,motion_hz,timed_blocks,wraps,splits,backwards,scheduled_packets,fallback_packets,max_phase_error,relative_rms_db,max_abs_error,base_p50_ms,candidate_p50_ms,base_p99_ms,candidate_p99_ms,base_max_ms,candidate_max_ms\n");
 for(int rate:{48000,96000})for(bool high:{false,true})for(int motion:{0,17,101,701}){
  int n=rate/375;init(rate,high,motion);
  Counts a{},b{};reset();render<true>(n,false,a);std::memcpy(reference,output,sizeof output);
  double expected[stacks][16];std::memcpy(expected,phase,sizeof phase);
  reset();render<true>(n,true,b);
  if(!(a.wraps==b.wraps&&a.splits==b.splits&&a.backwards==b.backwards)){
   std::fprintf(stderr,"count mismatch %d %d %d: %llu/%llu %llu/%llu %llu/%llu\n",rate,high,motion,(unsigned long long)a.wraps,(unsigned long long)b.wraps,(unsigned long long)a.splits,(unsigned long long)b.splits,(unsigned long long)a.backwards,(unsigned long long)b.backwards);std::abort();}
  double maxPhase=0,energy=0,error=0,maxError=0;
  for(int s=0;s<stacks;s++)for(int i=0;i<16;i++){double d=std::abs(expected[s][i]-phase[s][i]);maxPhase=std::max(maxPhase,std::min(d,1-d));}
  for(int block=0;block<blocks;block++)for(int s=0;s<stacks;s++)for(int j=0;j<n;j++)for(int ch=0;ch<2;ch++){
   const double ref=reference[block][s][j][ch],e=double(output[block][s][j][ch])-ref;energy+=ref*ref;error+=e*e;maxError=std::max(maxError,std::abs(e));}
  assert(maxPhase<1e-8&&maxError<1e-4);
  std::vector<double> ms[2];for(int rep=0;rep<6;rep++)for(int i:{0,1}){
   int candidate=(rep&1)?1-i:i;Counts c{};reset();
   auto t=render<false>(n,candidate!=0,c);ms[candidate].insert(ms[candidate].end(),t.begin()+2,t.end());
  }
  std::printf("%d,%d,%d,%d,%zu,%llu,%llu,%llu,%llu,%llu,%.12g,%.6f,%.12g,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",rate,n,int(high),motion,ms[0].size(),(unsigned long long)a.wraps,(unsigned long long)a.splits,(unsigned long long)a.backwards,(unsigned long long)b.scheduled,(unsigned long long)b.fallback,maxPhase,10*std::log10(error/energy),maxError,q(ms[0],.5),q(ms[1],.5),q(ms[0],.99),q(ms[1],.99),q(ms[0],1),q(ms[1],1));std::fflush(stdout);
 }
}

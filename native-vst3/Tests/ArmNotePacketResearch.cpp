#include "PositiveNeonNotePacket4.h"
#include "PackedBuiltinMips.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <random>
#include <vector>
using namespace infinity;
#if defined(__aarch64__) || defined(_M_ARM64)
namespace {
struct Fixture {
 alignas(16) double phase[24][16],ratios[16],spread[16],pitch[24];
 float weight[16],stereo[16],level[24],width[24],raw[24],side[24];
 PackedMip0Frame table[2];
 std::array<float,9*512> mips[2];
 Fixture(){
  for(int j=0;j<16;++j){spread[j]=2.*j/15-1.;ratios[j]=std::exp2(spread[j]*30/1200);
   weight[j]=j==0||j==1?.3275f:.345f/14;
   stereo[j]=float(spread[j]*(1.17-.17*std::abs(spread[j])));}
  for(int k=0;k<24;++k){
   pitch[k]=.00035*std::exp2(k/12.);
   level[k]=.075f+.005f*k;width[k]=.91f-.018f*k;raw[k]=side[k]=0;
   for(int j=0;j<16;++j)phase[k][j]=std::fmod(.283*k+.143*j+.067,1.);
  }
  for(int f=0;f<2;++f){
   for(int m=0;m<9;++m)for(int j=0;j<512;++j){
    const double a=6.283185307179586*j/512;
    double z=0;for(int h=1;h<=std::max(1,64>>m);++h)z+=std::sin(a*h+.1*f)/(h+.1);
    mips[f][m*512+j]=float(z*.45);
   }
   table[f].prepare(mips[f].data());
  }
 }
};
enum Shape{Saw,Pulse,Table};
void advance(Fixture& f,const Fixture& orig,int n,Shape shape,bool packet,int frame){
 // Fixed ratios, diverse per-note phase, pitch and gains. Actual all 16 taps.
 for(int k=0;k<n;++k){f.raw[k]=.013f*(k+1);f.side[k]=-.004f*k;f.pitch[k]=orig.pitch[k]*(1.+.00001*(frame%511));}
 int k=0;
 if(packet)for(;k+4<=n;k+=4){
  double* phases[4]{f.phase[k],f.phase[k+1],f.phase[k+2],f.phase[k+3]};
  if(shape==Saw)positiveNeonNotePacket::render<false>(phases,f.ratios,f.weight,f.stereo,f.pitch+k,1.f,f.level+k,f.width+k,f.raw+k,f.side+k);
  else if(shape==Pulse)positiveNeonNotePacket::render<true>(phases,f.ratios,f.weight,f.stereo,f.pitch+k,1.f,f.level+k,f.width+k,f.raw+k,f.side+k);
  else positiveNeonNotePacket::renderMip0(phases,f.ratios,f.weight,f.stereo,f.pitch+k,f.table[0],f.table[1],.37f,f.level+k,f.width+k,f.raw+k,f.side+k);
 }
 for(;k<n;++k){
  if(shape==Saw)positiveNeon::render16<false>(f.phase[k],f.ratios,f.weight,f.stereo,f.pitch[k],1.f,f.level[k],f.width[k],f.raw[k],f.side[k]);
  else if(shape==Pulse)positiveNeon::render16<true>(f.phase[k],f.ratios,f.weight,f.stereo,f.pitch[k],1.f,f.level[k],f.width[k],f.raw[k],f.side[k]);
  else renderPackedMip0Positive16(f.phase[k],f.ratios,f.weight,f.stereo,f.pitch[k],f.table[0],f.table[1],.37f,f.level[k],f.width[k],f.raw[k],f.side[k]);
 }
}
struct Diff {uint64_t count=0;double max=0;void add(double a,double b){if(a!=b){++count;max=std::max(max,std::abs(a-b));}}};
void parity(){
 Fixture base;bool pass=true;
 printf("arm_note_packet_stage,shape,notes,frames,phase_discrepancies,phase_max,raw_discrepancies,raw_max,side_discrepancies,side_max\n");
 for(auto shape:{Saw,Pulse,Table})for(int n:{4,8,13,24}){
  auto a=base,b=base;Diff p,m,s;const int frames=8192;
  for(int frame=0;frame<frames;++frame){
   advance(a,base,n,shape,false,frame);advance(b,base,n,shape,true,frame);
   for(int k=0;k<n;++k){m.add(a.raw[k],b.raw[k]);s.add(a.side[k],b.side[k]);for(int j=0;j<16;++j)p.add(a.phase[k][j],b.phase[k][j]);}
  }
  printf("parity,%d,%d,%d,%llu,%.12g,%llu,%.12g,%llu,%.12g\n",shape,n,frames,(unsigned long long)p.count,p.max,(unsigned long long)m.count,m.max,(unsigned long long)s.count,s.max);fflush(stdout);
  pass=pass&&p.count==0&&m.count==0&&s.count==0;
 }
 printf("packet_exact_all=%d (research only; non-exact kernels must not be selected)\n",int(pass));
}
struct T {double mean,p99,p999,max;};
static volatile float sink;
T timeRun(int n,Shape shape,bool packet){
 Fixture orig,cur=orig;std::vector<double> times;times.reserve(400);
 for(int block=0;block<400;++block){auto start=std::chrono::steady_clock::now();
  for(int s=0;s<512;++s)advance(cur,orig,n,shape,packet,block*512+s);
  times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
  sink=cur.raw[block%n]+cur.side[block%n];
 }
 double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();
 std::sort(times.begin(),times.end());return {mean,times[395],times[399],times.back()};
}
void timing(){
 printf("arm_note_packet_timing,shape,notes,host_buffer_equiv,rep,mode,mean_ms,p99_ms,p999_ms,max_ms\n");
 for(auto shape:{Saw,Pulse,Table})for(int n:{8,24})for(int rep=0;rep<2;++rep){
  for(bool method:{false,true,true,false}){auto t=timeRun(n,shape,method);
   printf("kernel_only,%d,%d,128,%d,%d,%.9g,%.9g,%.9g,%.9g\n",shape,n,rep,method,t.mean,t.p99,t.p999,t.max);fflush(stdout);}
 }
}
// Investigate differences in old scalar centre/single tail versus paired tap
// path. Compile this diagnostic with the production ARM floating-point mode,
// not a globally forced no-contraction target. Partition waveform and
// accumulator rounding so a tiny PCM error is not assumed to be a phase bug.
float legacyEdge(double wrapped,double inc){
 const float t=wrapped>=1.?0.f:float(wrapped),w=std::clamp(float(std::abs(inc)),.0000001f,.49f);
 if(t<w){const float x=t/w;return x+x-x*x-1.f;}
 if(t>1.f-w){const float x=(t-1.f)/w;return x*x+x+x+1.f;}
 return 0.f;
}
float strictEdge(double wrapped,double inc){
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 const float t=float(wrapped-std::floor(wrapped)),w=std::clamp(float(std::abs(inc)),.0000001f,.49f);
 if(t<w){const float x=t/w;return x+x-x*x-1.f;}
 if(t>1.f-w){const float x=(t-1.f)/w;return x*x+x+x+1.f;}
 return 0.f;
}
float legacyWave(bool pulse,double p,double d,float e){
 if(pulse)return (p<.48?1.f:-1.f)+e*(contiguousneon::edge(p,d)-contiguousneon::edge(p-.48,d));
 return float(2*p-1)-e*legacyEdge(p,d);
}
float strictWave(bool pulse,double p,double d,float e){
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 if(pulse)return (p<.48?1.f:-1.f)+e*(strictEdge(p,d)-strictEdge(p-.48,d));
 return float(2*p-1)-e*strictEdge(p,d);
}
void legacyMix(float wave,float gain,float width,float stereo,float& m,float& s){
 m+=wave*gain;s+=wave*gain*width*stereo;
}
void strictMix(float wave,float gain,float width,float stereo,float& m,float& s){
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
 m+=wave*gain;s+=wave*gain*width*stereo;
}
void stageProbe(){
 printf("arm_precision_stage,shape,rate,phase_mismatch,phase_max,legacy_wave_mismatch,legacy_wave_max,strict_wave_mismatch,strict_wave_max,mix_mid_mismatch,mix_mid_max,mix_side_mismatch,mix_side_max\n");
 std::mt19937_64 rng(12345);
 for(bool pulse:{false,true})for(double rate:{.00015,.002,.04,.28}){
  Diff p,legacy,strict,mid,side;
  for(int i=0;i<100000;++i){
   const double ratios[2]{.99,1.01},spread[2]{-.8,.7};
   double phases[2]{std::generate_canonical<double,53>(rng),std::generate_canonical<double,53>(rng)};
   double ref[2]{phases[0],phases[1]},step[2]{};float wave[2]{};
   // Ensure a nontrivial proportion of samples are exactly at the edges.
   if(i%3==0){phases[0]=ref[0]=1-rate*.99*(.2+.9*std::generate_canonical<double,53>(rng));}
   if(pulse&&i%3==1){phases[0]=ref[0]=.48-rate*.99*std::generate_canonical<double,53>(rng);}
   const float edge=.6f+float(i%5)*.1f;
   const bool ok=pulse?neon::pulse(phases,ratios,spread,rate,0,edge,step,wave):neon::saw(phases,ratios,spread,rate,0,edge,step,wave);
   if(!ok)std::abort();
   for(int j=0;j<2;++j){
    ref[j]+=rate*ratios[j];if(ref[j]>=1.)ref[j]-=std::floor(ref[j]);
    p.add(phases[j],ref[j]);legacy.add(wave[j],legacyWave(pulse,ref[j],step[j],edge));strict.add(wave[j],strictWave(pulse,ref[j],step[j],edge));
    float a=.317f,b=a,c=-.153f,d=c;legacyMix(wave[j],.327f,.831f,.763f,a,c);strictMix(wave[j],.327f,.831f,.763f,b,d);mid.add(a,b);side.add(c,d);
   }
  }
  printf("stages,%d,%.8g,%llu,%.12g,%llu,%.12g,%llu,%.12g,%llu,%.12g,%llu,%.12g\n",pulse,rate,(unsigned long long)p.count,p.max,(unsigned long long)legacy.count,legacy.max,(unsigned long long)strict.count,strict.max,(unsigned long long)mid.count,mid.max,(unsigned long long)side.count,side.max);
 }
}
}
#endif
int main(){
#if defined(__aarch64__) || defined(_M_ARM64)
 stageProbe();parity();timing();
#else
 std::puts("ARM note packet research not executed: build is not arm64.");
#endif
 return 0;
}

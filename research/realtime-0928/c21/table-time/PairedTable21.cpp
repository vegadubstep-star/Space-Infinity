#define main transpose_grid_main
#include "TableTimeProbe21.cpp"
#undef main
#include <fstream>
struct ExtendedStats { double mean,p50,p95,p99,p999,max; size_t misses; int maxActive,maxReleased,minActive; };
template<int method> ExtendedStats longTrial(int notes,int bs,double rate,bool events,int pair,FILE* trace){
 Fixture f(rate,3,.37f,2);auto s=std::make_unique<State>();for(int i=0;i<notes;++i)activate(*s,i,0,f);
 // Prewarm legitimate live voice state in each arm; the event stream starts
 // at frame zero identically afterward. No changes to the requested tap count.
 std::vector<double> times;constexpr int blocks=1500;times.reserve(blocks);float l[2048],r[2048];
 const int warm=128;
 for(int b=0;b<warm;++b)run<method>(*s,f,notes,b*bs*4,bs*4,false,l,r);
 if(events)for(int i=notes/3;i<notes;++i)s->voices[i].released=true;
 // Held/overlap fixture has all 24 voices and up to 16 in release;
 // periodic event logic retriggers/changes release state without truncating
 // the engine's existing envelope. Count actual state after each block.
 size_t misses=0;int maxActive=0,maxReleased=0,minActive=notes;
 const double deadline=1000.*bs/(rate/4);
 for(int b=0;b<blocks;++b){
  const auto start=std::chrono::steady_clock::now();run<method>(*s,f,notes,(warm+b)*bs*4,bs*4,events,l,r);
  const double t=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  times.push_back(t);sink=l[(b*11)%(bs*4)]+r[(b*11)%(bs*4)];
  int active=0,released=0;for(int i=0;i<notes;++i){const auto& v=s->voices[i];active+=v.active;released+=v.active&&v.released;}
  maxActive=std::max(active,maxActive);minActive=std::min(active,minActive);maxReleased=std::max(released,maxReleased);misses+=t>deadline;
  fprintf(trace,"%d,%g,%d,%d,%d,%d,%d,%.9f,%d,%d\n",notes,rate/4,bs,events,pair,method,b,t,active,released);
 }
 double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();std::sort(times.begin(),times.end());
 auto p=[&](double q){return times[size_t(std::ceil(q*times.size()))-1];};
 return {mean,p(.5),p(.95),p(.99),p(.999),times.back(),misses,maxActive,maxReleased,minActive};
}
int main(){
 FILE* trace=fopen("table-paired-raw.csv","wb");if(!trace)return 3;
 fprintf(trace,"notes,rate,buffer,events,pair,method,block,ms,active,released\n");
 printf("notes,rate,buffer,events,pair,method,mean,p50,p95,p99,p999,max,deadline,misses,maxactive,maxreleased,minactive\n");
 fflush(stdout);
 for(double rate:{48000.*4,96000.*4})for(bool events:{true}){
  const int notes=24,bs=128;
  // ABBA twice. Same pair label groups the baseline and candidate.
  for(int i=0;i<8;++i){
   const int p=i/2;const bool candidate=(i%4==1||i%4==2);
   auto a=candidate?longTrial<2>(notes,bs,rate,events,p,trace):longTrial<0>(notes,bs,rate,events,p,trace);
   printf("%d,%g,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%zu,%d,%d,%d\n",notes,rate/4,bs,events,p,candidate?2:0,a.mean,a.p50,a.p95,a.p99,a.p999,a.max,1000.*bs/(rate/4),a.misses,a.maxActive,a.maxReleased,a.minActive);
   fflush(stdout);fflush(trace);
  }
 }
 fclose(trace);
}

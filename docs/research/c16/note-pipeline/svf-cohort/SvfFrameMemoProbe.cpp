#include "SvfFrameMemo.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>
using namespace infinity;
using namespace std;
constexpr int maxNotes=24,frames=512;
using Bank=array<array<PreparedAnalogueSvf,2>,maxNotes>;
struct Input {double g,damp;bool active;};
using Frame=array<Input,maxNotes>;
static uint32_t rng=0xc0313541;
uint32_t next(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
double randf(){return double(next()>>8)/16777216.;}
bool exact(const PreparedAnalogueSvf&a,const PreparedAnalogueSvf&b){return a.g==b.g&&a.damping==b.damping&&a.reciprocal==b.reciprocal&&a.previousG==b.previousG&&a.previousDamping==b.previousDamping;}
template<bool memo> unsigned process(Bank& bank,const Frame& in,int notes,bool cascade) {
    unsigned shares=0;
    SvfFrameMemo first,second;
    for(int k=0;k<notes;++k)if(in[k].active){
        const auto [g,d,active]=in[k]; (void)active;
        if constexpr(memo){first.prepare(bank[k][0],g,d);if(cascade)second.prepare(bank[k][1],g,1.4142f);}
        else {bank[k][0].prepare(g,d);if(cascade)bank[k][1].prepare(g,1.4142f);}
    }
    if constexpr(memo)shares=first.shares+second.shares;
    return shares;
}
int main(){
  uint64_t compared=0,shares=0;
  Bank a{},b{};
  for(int t=0;t<100000;++t){
      Frame in{};double g=.0003+randf()*.6,d=.08+randf()*1.3;bool cascade=next()%2;
      for(int n=0;n<24;++n){
          if(next()%151==0)a[n]=b[n]={};
          in[n]={next()%4?g:g+randf()*.001,next()%4?d:d+randf()*.001,bool(next()%5)};
          compared+=in[n].active*(1+int(cascade));
      }
      process<false>(a,in,24,cascade);shares+=process<true>(b,in,24,cascade);
      for(int n=0;n<24;++n)for(int c=0;c<2;c++)if(!exact(a[n][c],b[n][c]))return 2;
  }
  cerr<<"exact randomized coefficient states="<<compared<<" shares="<<shares<<"\n";
  cout<<"notes,cascade,topology,rep,prior_mean_ns,new_mean_ns,prior_p99_ns,new_p99_ns,prior_max_ns,new_max_ns,cohort_shares\n"<<setprecision(12);
  volatile double sink=0;
  for(int notes:{8,24}) for(bool cascade:{false,true})for(int type:{0,1,2,3,4}){
    // held, shared moving, clustered moving, independent, occasional steps.
    vector<Frame> in(frames*100);
    for(size_t i=0;i<in.size();i++){
        double g=.16+.1*sin(i*.0008),d=.4+.15*sin(i*.0003);
        if(type==0)g=.16,d=.4;
        if(type==4)g=.16+(i/64%300)*.0001,d=.4;
        for(int k=0;k<notes;k++){
          double offs=type==2?(k/4)*.001:type==3?(k*.002+randf()*.0001):0;
          in[i][k]={g+offs,d, true};
        }
    }
    for(int rep=0;rep<3;++rep){
       vector<double> old,fast;uint64_t cnt=0;
       for(bool mode:{false,true,true,false}){
          Bank s{};vector<double> t;
          for(size_t i=0;i<in.size();i+=frames){
            auto start=chrono::steady_clock::now(); unsigned local=0;
            if(mode)for(size_t j=i;j<i+frames;++j)local+=process<true>(s,in[j],notes,cascade);
            else for(size_t j=i;j<i+frames;++j)process<false>(s,in[j],notes,cascade);
            t.push_back(chrono::duration<double,nano>(chrono::steady_clock::now()-start).count());cnt+=local;
            // Consume every state to prevent dead-store elimination.
            for(int k=0;k<notes;k++)for(int c=0;c<=int(cascade);c++)sink=sink+s[k][c].reciprocal;
          }
          auto& dst=mode?fast:old;dst.insert(dst.end(),t.begin(),t.end());
       }
       auto stats=[](vector<double>& x){sort(x.begin(),x.end());return array<double,3>{accumulate(x.begin(),x.end(),0.)/x.size(),x[size_t(ceil(.99*x.size()))-1],x.back()};};
       auto x=stats(old),y=stats(fast);
       cout<<notes<<','<<cascade<<','<<type<<','<<rep<<','<<x[0]<<','<<y[0]<<','<<x[1]<<','<<y[1]<<','<<x[2]<<','<<y[2]<<','<<cnt<<'\n';
    }
  }
  cerr<<"sink="<<sink<<'\n';
}

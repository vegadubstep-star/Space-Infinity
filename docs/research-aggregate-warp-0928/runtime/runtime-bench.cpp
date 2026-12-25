#include "AggregateBank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <random>
#include <vector>
using warpstudy::AggregateBank;
int main(){
    auto* bank=new AggregateBank;
    float w[16],st[16];double ratios[16],spread[16];
    for(int k=0;k<16;++k){w[k]=.04f+.03f*float(k%5);st[k]=float(k%2?1:-1)*float(.25+.04*(k%7));ratios[k]=std::exp2((k-7.5)*.003);spread[k]=(k-7.5)/7.5;}
    volatile float sink=0;
    std::printf("rate,transpose,moving,pass,candidate,mean_ms,p50_ms,p95_ms,p99_ms,max_ms,misses,callbacks\n");
    for(int rate:{48000,96000})for(int transpose:{12,24})for(int moving:{0,1})for(int pass=0;pass<4;++pass){
        bool candidate=pass==1||pass==2;bank->prepare(true,candidate,false);
        std::mt19937 rng(27);double phase[24][2][16];double rates[24][2];uint64_t age[24];
        for(int v=0;v<24;++v){age[v]=v+1;for(int o=0;o<2;++o){rates[v][o]=440*std::exp2((48+(v%8)*2+transpose+o*.1-69.)/12)/rate;
        for(int k=0;k<16;++k)phase[v][o][k]=std::generate_canonical<double,32>(rng);}}
        int block=rate/375;std::vector<double> times;times.reserve(120);
        for(int cb=0;cb<128;++cb){
            auto t0=std::chrono::steady_clock::now();
            bank->configureGeometry(0,16,w,st);bank->configureGeometry(1,16,w,st);
            if(cb%30==0 && cb>0)for(int v=0;v<8;++v){age[v]+=24;for(int o=0;o<2;++o)for(int k=0;k<16;++k)phase[v][o][k]=std::generate_canonical<double,32>(rng);}
            for(int i=0;i<block;++i){
                int n=cb*block+i;bank->advance();float m=0,s=0;
                for(int v=0;v<24;++v)for(int o=0;o<2;++o){
                    float amt=moving?float(.55+.35*std::sin(n*.002+v*.14+o*.7)):.74f;
                    double det=moving?.012*std::sin(n*.0013+v*.2):.01;
                    bank->render(v,o,age[v],phase[v][o],ratios,spread,rates[v][o],det,o+2,amt,.83f,.87f,m,s);
                }
                sink+=m+s;
            }
            auto t1=std::chrono::steady_clock::now();if(cb>=8)times.push_back(std::chrono::duration<double,std::milli>(t1-t0).count());
        }
        double mean=0;int misses=0;for(auto v:times){mean+=v;misses+=v>1000.*block/rate;}mean/=times.size();std::sort(times.begin(),times.end());
        auto pct=[&](double q){return times[size_t(std::ceil(times.size()*q))-1];};
        std::printf("%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%zu\n",rate,transpose,moving,pass,candidate,mean,pct(.5),pct(.95),pct(.99),times.back(),misses,times.size());
    }
    delete bank;return sink==1234567;
}

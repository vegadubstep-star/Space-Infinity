#include "AggregateBank.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <chrono>
#include <vector>
using warpstudy::AggregateBank;
int main(int argc,char**argv){
    auto *a=new AggregateBank,*b=new AggregateBank;
    a->prepare(true,false,true);b->prepare(true,true,true);
    float w[16],st[16];double phases[2][16],ratios[16],spread[16];
    std::mt19937 rng(27);
    for(int k=0;k<16;++k){w[k]=.04f+.03f*float(k%5);st[k]=float(k%2?1:-1)*float(.25+.04*(k%7));ratios[k]=std::exp2((k-7.5)*.003);spread[k]=(k-7.5)/7.5;}
    if(argc>1){
        a->configureGeometry(0,16,w,st);b->configureGeometry(0,16,w,st);
        if(std::string(argv[1])=="geometry"){w[1]+=.00001f;b->configureGeometry(0,16,w,st);}
        for(int k=0;k<16;++k)phases[0][k]=.1*k-std::floor(.1*k);
        float m=0,s=0;b->advance();b->render(0,0,1,phases[0],ratios,spread,.01,0,2,.5f,1,1,m,s);
        b->advance();if(std::string(argv[1])=="gap")b->advance();
        if(std::string(argv[1])=="phase")phases[0][4]+=.001;
        b->render(0,0,1,phases[0],ratios,spread,.01,0,2,.5f,1,1,m,s);
        return 4;
    }
    std::printf("rate,note,warp,motion,phase_mismatches,zero_start_errors,relative_mid_db,relative_side_db,max_error,starts,steals,retirements,phase_checks,wraps,splits\n");
    for(int rate:{48000,96000})for(int note:{48,60,72,84,96})for(int mode:{2,3})for(int motion:{0,17,101}){
      a->prepare(true,false,true);b->prepare(true,true,true);
      a->configureGeometry(0,16,w,st);b->configureGeometry(0,16,w,st);
      uint64_t age=1;int since=0;long phaseErrors=0,zeroErrors=0;double err[2]{},ref[2]{},mx=0;
      const double step=440*std::exp2((note-69.)/12)/rate;
      for(int n=0;n<rate/2;++n){
        if(n==0||n==rate/6||n==rate/3){
            if(n==rate/3){a->retire(0);b->retire(0);}
            ++age;since=0;
            for(int k=0;k<16;++k)phases[1][k]=phases[0][k]=std::generate_canonical<double,32>(rng);
        }
        float amt=motion?float(.5+.4*std::sin(n*6.283185307179586*motion/rate)):.72f;
        float gain=float(.7+.3*std::sin(n*.0005)),width=float(.5+.4*std::sin(n*.013));
        const double detune=motion?.01*std::sin(n*.0013):.01;
        a->advance();b->advance();float m=0,s=0,mb=0,sb=0;
        a->render(0,0,age,phases[0],ratios,spread,step,detune,mode,amt,gain,width,m,s);
        b->render(0,0,age,phases[1],ratios,spread,step,detune,mode,amt,gain,width,mb,sb);
        if(std::memcmp(phases[0],phases[1],sizeof(phases[0])))++phaseErrors;
        if(since<32 && (m!=0||s!=0||mb!=0||sb!=0))++zeroErrors;
        ++since;
        double diff[2]{double(m)-mb,double(s)-sb};err[0]+=diff[0]*diff[0];err[1]+=diff[1]*diff[1];ref[0]+=double(m)*m;ref[1]+=double(s)*s;
        mx=std::max({mx,std::abs(diff[0]),std::abs(diff[1])});
      }
      if(phaseErrors||zeroErrors||a->calls!=b->calls||a->starts[0]!=3||b->starts[0]!=3||b->steals[0]!=1||b->retirements[0]!=1||b->startup[0]!=96||b->phaseChecks[0]!=b->calls[0]-3)return 2;
      std::printf("%d,%d,%d,%d,%ld,%ld,%.9f,%.9f,%.9g,%llu,%llu,%llu,%llu,%llu,%llu\n",rate,note,mode,motion,phaseErrors,zeroErrors,10*log10(err[0]/ref[0]),10*log10(err[1]/ref[1]),mx,(unsigned long long)b->starts[0],(unsigned long long)b->steals[0],(unsigned long long)b->retirements[0],(unsigned long long)b->phaseChecks[0],(unsigned long long)b->wraps[0],(unsigned long long)b->splits[0]);
    }
    delete a;delete b;
}

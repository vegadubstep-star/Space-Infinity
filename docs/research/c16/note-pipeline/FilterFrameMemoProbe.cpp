#include "FilterFrameMemo.h"
#include <array>
#include <chrono>
#include <vector>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <cstring>
#include <limits>
using infinity::VoiceFilterCoefficients;
using infinity::FilterFrameMemo;
constexpr int maxNotes=24,frames=512,blocks=40;
struct Note { VoiceFilterCoefficients q; float smooth=0; std::array<char,3600> hot{}; };
struct Row{double mean,p99,max;};
volatile double sink=0;
bool check(const VoiceFilterCoefficients& a,const VoiceFilterCoefficients& b){
 return a.previousFrequency==b.previousFrequency&&a.onePole==b.onePole&&a.previousRate==b.previousRate&&a.g==b.g&&a.acidG==b.acidG&&
 a.previousMode==b.previousMode&&a.previousStereo==b.previousStereo&&a.previousContinuous==b.previousContinuous&&a.anchorFrequency==b.anchorFrequency&&
 a.anchorG==b.anchorG&&a.anchorAcidG==b.anchorAcidG&&a.anchorOnePole==b.anchorOnePole&&a.anglePerHz==b.anglePerHz;
}
float target(int s,int i,int shape,int sr) {
 float base=6000.f+4000.f*std::sin(float(s)*.0007f);
 if(shape==0)return 5000.f; // held
 if(shape==1)return base; // shared sweep
 if(shape==2)return base+((i/4)%3)*133.0f; // cohorts, held or smooth
 if(shape==3)return base+i*93.0f; // independent target, not production eligible
 return std::min(float(sr)*.39f,500.f+std::abs(float(s%8192)-4096.f)*20.f); // shared rapid bend & anchors
}
template<bool memo> Row run(int n,int sr,int shape,int mode,bool continuous,bool stereo) {
 std::array<Note,maxNotes> notes{};
 std::vector<double> elapsed;elapsed.reserve(blocks);
 std::array<float,frames*blocks> shared{};
 for(int s=0;s<frames*blocks;++s) shared[s]=target(s,0,shape,sr);
 double sum=0.;
 for(int b=0;b<blocks;++b){
   auto start=std::chrono::steady_clock::now();
   for(int f=0;f<frames;++f){
     int s=b*frames+f;
     FilterFrameMemo m;
     for(int i=0;i<n;++i){
       auto& v=notes[i];
       float t=shared[s]+(shape==2?((i/4)%3)*133.0f:shape==3?i*93.0f:0.f);
       v.smooth=v.smooth<=0?t:v.smooth+.0007f*(t-v.smooth);
       if constexpr(memo)m.update(v.q,v.smooth,sr,mode,stereo,continuous);
       else v.q.update(v.smooth,sr,mode,stereo,continuous);
       sum+=v.q.g+v.q.onePole+v.q.acidG;
     }
   }
   elapsed.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
 }
 sink=sum;std::sort(elapsed.begin(),elapsed.end());double total=0;for(double x:elapsed)total+=x;
 return {total/elapsed.size(),elapsed[(elapsed.size()*99+99)/100-1],elapsed.back()};
}
int main(){
 std::mt19937 rng(93711);std::array<Note,maxNotes> a{},b{};
 size_t checked=0;
 for(int s=0;s<100000;++s){
   FilterFrameMemo m;int n=1+rng()%24,sr=44100*(1+rng()%4),mode=rng()%8;
   bool cont=rng()%2,stereo=rng()%2;
   if(s%8) {sr=192000;mode=1;cont=true;stereo=true;}
   float base=50.f+float(rng()%65000);
   if(s%4)base=5000.f+float(s%10000)*.001f;
   for(int i=0;i<n;++i){
     if(rng()%500==0){a[i]={};b[i]={};}
     float f=base+(s%3==0?i*2.0f:s%3==1?(i/4)*.002f:0);
     auto x=a[i].q.update(f,sr,mode,stereo,cont);
     auto y=m.update(b[i].q,f,sr,mode,stereo,cont);
     if(x!=y||!check(a[i].q,b[i].q)){std::cerr<<"Mismatch "<<s<<" "<<i<<std::endl;return 2;}
     ++checked;
   }
 }
 std::cout<<"Exact coefficient and cache state updates: "<<checked<<"\n";
 std::ofstream out("filter-memo.csv");out<<"notes,rate,shape,mode,continuous,stereo,repeat,kind,mean_us,p99_us,max_us\n";
 for(int n:{8,24})for(int sr:{192000,384000})for(int shape:{0,1,2,3,4})for(int mode:{0,1,4,6})for(bool cont:{false,true}){
   bool stereo=mode!=0;
   for(int r=0;r<1;++r){
    for(int k:{0,1,1,0}){
      auto x=k?run<true>(n,sr,shape,mode,cont,stereo):run<false>(n,sr,shape,mode,cont,stereo);
      out<<n<<','<<sr<<','<<shape<<','<<mode<<','<<cont<<','<<stereo<<','<<r<<','<<k<<','<<x.mean<<','<<x.p99<<','<<x.max<<'\n';
    }
   }
 }
}

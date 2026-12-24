#include "../../native-vst3/Source/NativeEdgeQuality.h"
#include "../../native-vst3/Source/UnisonSawAvx2.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>
using namespace infinity::nativeedge;
struct Stack{double phase[16],ratio[16],spread[16],pitch,detune;float weight[16],side[16],gain,width;};
void scalar(Stack& s,float&m,float&side){auto& t=rawTriangleRamp();for(int i=0;i<16;++i){const double d=s.pitch*s.ratio[i]*(s.detune==0?1.:1.+s.detune*s.spread[i]);s.phase[i]=wrap(s.phase[i]+d);float v=t.sample(s.phase[i],d)*(s.gain*s.weight[i]);m+=v;side+=v*s.width*s.side[i];}}
void vector(Stack& s,float&m,float&side){renderTriangle16Avx2(rawTriangleRamp(),s.phase,s.ratio,s.spread,s.weight,s.side,s.pitch,s.detune,s.gain,s.width,m,side);}
int main(){
 if(!infinity::sawAvx2Available())return 2;
 std::mt19937_64 rng(532);std::uniform_real_distribution<double> d(0,1);
 auto make=[&](double p){Stack s{};s.pitch=p;s.detune=(d(rng)-.5)*.15;s.gain=float(.1+d(rng));s.width=float(d(rng));for(int i=0;i<16;++i){s.phase[i]=d(rng);s.ratio[i]=std::exp2((i-7.5)*.0075);s.spread[i]=(i-7.5)/7.5;s.weight[i]=float(d(rng)*.1);s.side[i]=float(s.spread[i]);}return s;};
 double mm=0,ss=0;for(int k=0;k<300000;++k){auto a=make(.00005+d(rng)*.25),b=a;float m=0,n=0,s=0,t=0;scalar(a,m,s);vector(b,n,t);if(std::memcmp(a.phase,b.phase,sizeof(a.phase))){std::cerr<<"phase difference";return 3;}mm=std::max(mm,std::abs(double(m)-n));ss=std::max(ss,std::abs(double(s)-t));if(m!=n||s!=t){std::cerr<<"float difference "<<k<<" "<<m<<" "<<n<<" "<<s<<" "<<t<<"\n";return 4;}}
 std::cout<<"300000 exact parity; max errors "<<mm<<","<<ss<<"\n";
 int notes[]{48,51,55,58,60,63,67,70,50,53,57,60,62,65,69,72,52,55,59,62,64,67,71,74};std::cout<<"transpose,scalar_ms,vector_ms,gain_pct\n";
 for(int trans:{-12,0,12,24}){std::vector<Stack> v;for(int k=0;k<24;++k)for(int o=0;o<2;++o)v.push_back(make(440*std::exp2((notes[k]+trans-69.)/12)/48000));
 auto run=[&](bool vec){auto state=v;float a=0,b=0;auto start=std::chrono::steady_clock::now();for(int i=0;i<2400;++i)for(auto& s:state){if(vec)vector(s,a,b);else scalar(s,a,b);}volatile float sink=a+b;(void)sink;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
 std::vector<double> a,b;for(int i=0;i<6;++i)if(i%2){b.push_back(run(true));a.push_back(run(false));}else{a.push_back(run(false));b.push_back(run(true));}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());double x=(a[2]+a[3])*.5,y=(b[2]+b[3])*.5;std::cout<<trans<<","<<x<<","<<y<<","<<100*(1-y/x)<<std::endl;}
}

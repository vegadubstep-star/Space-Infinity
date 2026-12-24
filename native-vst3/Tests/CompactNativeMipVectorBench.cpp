#include "../Source/CompactNativeMip.h"
#include "../Source/UnisonSawAvx2.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>
#include <cstring>

using namespace infinity::compactmip;
struct Stack{int hint=0;double phase[16],ratio[16],spread[16],pitch,minRatio,maxRatio,off;float weight[16],side[16],scan,level,width;};
std::vector<float> bank(17*layout.stride);
void scalar(Stack& s,float&m,float&side){
 for(int k=0;k<16;++k){double step=s.pitch*s.ratio[k]*(1.+s.off*s.spread[k]);auto& p=s.phase[k];p+=step;if(p>=1)p-=1.;float val=frameSample(bank.data(),p,step,s.scan),weighted=val*(s.level*s.weight[k]);m+=weighted;side+=weighted*s.width*s.side[k];}
}
void vector(Stack& s,float&m,float&side){
 const double bound=std::abs(s.off);
 const double lo=s.pitch*s.minRatio*(1.-bound),hi=s.pitch*s.maxRatio*(1.+bound);
 if(!(lo>0.&&hi<.5&&bound<.99)){scalar(s,m,side);return;}
 const int a=band(lo).lower,b=band(hi).lower;
 renderPositiveStack16Avx2(bank.data(),s.phase,s.ratio,s.spread,s.weight,s.side,s.pitch,s.off,a==b?a:-1,s.scan,s.level,s.width,m,side);
}
void wide(Stack& s,float&m,float&side,bool mixed=false){
 const double bound=std::abs(s.off);
 const double lo=s.pitch*s.minRatio*(1.-bound),hi=s.pitch*s.maxRatio*(1.+bound);
 if(!(lo>0.&&hi<.5&&bound<.99)){scalar(s,m,side);return;}
 const int tier=commonTier(lo,hi,s.hint);
 renderWide(bank.data(),s.phase,s.ratio,s.spread,s.weight,s.side,s.pitch,s.off,tier,s.scan,s.level,s.width,m,side,mixed);
}
int main(){
 if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable\n";return 0;}
 for(int f=0;f<17;++f)for(int j=0;j<16;++j){
  float src[512];for(int i=0;i<512;++i){double v=0;for(int h=1;h<=std::min(64,caps[j]);++h)v+=std::sin(i*6.283185307179586*h/512+f*.01*h)/h;src[i]=float(v);}
  fill(bank.data()+f*layout.stride+layout.offsets[j],src,layout.lengths[j]);
 }
 std::mt19937 rng(928);std::uniform_real_distribution<double> d(0,1);
 auto make=[&](double pitch,float scan,double spreadScale=.0075){Stack s{};s.pitch=pitch;s.scan=scan;s.off=(d(rng)-.5)*.1;s.level=float(.2+d(rng));s.width=float(d(rng));s.minRatio=1e6;s.maxRatio=0;
 for(int k=0;k<16;++k){s.phase[k]=d(rng);s.spread[k]=(k-7.5)/7.5;s.ratio[k]=std::exp2((k-7.5)*spreadScale);s.minRatio=std::min(s.minRatio,s.ratio[k]);s.maxRatio=std::max(s.maxRatio,s.ratio[k]);s.weight[k]=float(d(rng)*.1);s.side[k]=float((k-7.5)/7.5);}return s;};
 unsigned vecCount=0;float maxerr=0;
 for(int i=0;i<100000;++i){auto a=make(.0003+.45*d(rng),float(d(rng))),b=a,c=a,e=a;c.hint=int(d(rng)*16);float m=0,n=0,s=0,t=0,w=0,z=0;scalar(a,m,s);vector(b,n,t);wide(c,w,z);float u=0,v=0;wide(e,u,v,true);if(std::memcmp(a.phase,e.phase,sizeof(a.phase))||m!=u||s!=v)return 4;if(std::memcmp(a.phase,c.phase,sizeof(a.phase))||m!=w||s!=z)return 3;if(band(b.pitch*b.minRatio).lower==band(b.pitch*b.maxRatio).lower)++vecCount;maxerr=std::max({maxerr,std::abs(m-n),std::abs(s-t)});if(std::memcmp(a.phase,b.phase,sizeof(a.phase))||m!=n||s!=t){std::cerr<<"parity fail "<<i<<" "<<m<<" "<<n<<" "<<s<<" "<<t<<" error "<<maxerr<<"\n";return 1;}}
 // Persistent phases through changing pitch, scan, ratio and local detune.
 auto old=make(.007,.37f,.0175),candidate=old;
 for(int i=0;i<40000;++i){
  old.pitch=.004+.012*double(i%701)/701;old.off=.15*std::sin(i*.017);
  old.scan=float(.5+.49*std::sin(i*.013));old.minRatio=100.;old.maxRatio=0.;
  for(int k=0;k<16;++k){old.ratio[k]=std::exp2((k-7.5)*(.006+.02*double(i%301)/301));old.minRatio=std::min(old.minRatio,old.ratio[k]);old.maxRatio=std::max(old.maxRatio,old.ratio[k]);candidate.ratio[k]=old.ratio[k];}
  candidate.pitch=old.pitch;candidate.off=old.off;candidate.scan=old.scan;
  candidate.minRatio=old.minRatio;candidate.maxRatio=old.maxRatio;
  float m=0,n=0,s=0,t=0;wide(old,m,s);wide(candidate,n,t,true);
  if(std::memcmp(old.phase,candidate.phase,sizeof(old.phase))||m!=n||s!=t)return 5;
 }
 std::cerr<<"40000 persistent moving compact stacks exact phase/mix\n";
 for(int j=0;j<16;++j){for(double lower:{std::nextafter(layout.ends[j],0.),layout.ends[j],std::nextafter(layout.ends[j],1.)})for(double upper:{lower,std::nextafter(lower,1.)})for(int hint=0;hint<16;++hint){int h=hint;const int expected=band(lower).lower==band(upper).lower?band(lower).lower:-1;if(commonTier(lower,upper,h)!=expected)return 2;}}
 std::cerr<<"100k exact phase and mix parity "<<vecCount<<" uniform band\n";std::cout<<"transposition,scan,scalar_median_ms,vector_median_ms,wide_median_ms,wide_vs_four_gain_pct,mixed_median_ms,mixed_vs_wide_gain_pct,ratio_exponent_step\n";
 int notes[]{48,51,55,58,60,63,67,70,50,53,57,60,62,65,69,72,52,55,59,62,64,67,71,74};
 for(double detune:{.0075,.0175})for(int tr:{-12,0,12,24})for(auto scan:{0.f,.37f}){
  std::vector<Stack> fx;for(int k=0;k<24;++k)for(int o=0;o<2;++o)fx.push_back(make(440*std::exp2((notes[k]+tr-69.)/12)/48000,scan,detune));
  auto bench=[&](int mode){auto state=fx;float m=0,s=0;auto start=std::chrono::steady_clock::now();for(int i=0;i<2400;++i)for(auto& v:state){if(mode==3)wide(v,m,s,true);else if(mode==2)wide(v,m,s);else if(mode==1)vector(v,m,s);else scalar(v,m,s);}volatile float sink=m+s;(void)sink;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
  std::vector<double> a,b,c,d;bench(0);bench(1);bench(2);bench(3);
  for(int pair=0;pair<6;++pair)if(pair%2){d.push_back(bench(3));c.push_back(bench(2));b.push_back(bench(1));a.push_back(bench(0));}else{a.push_back(bench(0));b.push_back(bench(1));c.push_back(bench(2));d.push_back(bench(3));}
  std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());std::sort(c.begin(),c.end());std::sort(d.begin(),d.end());double x=(a[2]+a[3])*.5,y=(b[2]+b[3])*.5,z=(c[2]+c[3])*.5,q=(d[2]+d[3])*.5;std::cout<<tr<<","<<scan<<","<<x<<","<<y<<","<<z<<","<<(1-z/y)*100<<","<<q<<","<<(1-q/z)*100<<","<<detune<<std::endl;
 }
}

#else
#include <iostream>
int main(){std::cout<<"AVX2 unavailable on this architecture\n";return 0;}
#endif

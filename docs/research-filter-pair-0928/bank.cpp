#include "StereoCircuitKernels.h"
#include <immintrin.h>
#include <chrono>
#include <random>
#include <vector>
#include <iostream>
#include <iomanip>
#include <cstring>
#include <cassert>
constexpr int N=24,C=N*2,FR=256,blocks=100;
struct Input{std::array<float,C> x;std::array<double,N> g,d;};
struct Old{std::array<PreparedAnalogueSvf,N> q{},q2{};double z[C][2]{},z2[C][2]{};
 void frame(const Input& a,float* out,int mode){for(int n=0;n<N;++n){q[n].prepare(a.g[n],a.d[n]);auto o=infinity::svfStereoPair(q[n],a.x[2*n],a.x[2*n+1],z[2*n],z[2*n+1],mode==4?0:mode-1);if(mode==4){q2[n].prepare(a.g[n],1.4142f);o=infinity::svfStereoPair(q2[n],o[0],o[1],z2[2*n],z2[2*n+1],0);}out[2*n]=o[0];out[2*n+1]=o[1];}}
};
struct Bank{
 std::array<PreparedAnalogueSvf,N> q{},q2{};
 double z[C][2]{},z2[C][2]{};
 static __m128 stage(__m128 in,double (*s)[2],__m256d g,__m256d r,__m256d d,int resp){
  const auto m0=_mm_loadu_pd(s[0]),s0=_mm_loadu_pd(s[1]),m1=_mm_loadu_pd(s[2]),s1=_mm_loadu_pd(s[3]);
  const auto a=_mm256_set_m128d(_mm_unpacklo_pd(m1,s1),_mm_unpacklo_pd(m0,s0));
  const auto b=_mm256_set_m128d(_mm_unpackhi_pd(m1,s1),_mm_unpackhi_pd(m0,s0));
  const auto x=_mm256_cvtps_pd(in);
  const auto band=_mm256_mul_pd(_mm256_add_pd(a,_mm256_mul_pd(g,_mm256_sub_pd(x,b))),r);
  const auto low=_mm256_add_pd(b,_mm256_mul_pd(g,band));
  const auto na=_mm256_sub_pd(_mm256_add_pd(band,band),a),nb=_mm256_sub_pd(_mm256_add_pd(low,low),b);
  const auto loA=_mm256_castpd256_pd128(na),loB=_mm256_castpd256_pd128(nb),hiA=_mm256_extractf128_pd(na,1),hiB=_mm256_extractf128_pd(nb,1);
  _mm_storeu_pd(s[0],_mm_unpacklo_pd(loA,loB));_mm_storeu_pd(s[1],_mm_unpackhi_pd(loA,loB));
  _mm_storeu_pd(s[2],_mm_unpacklo_pd(hiA,hiB));_mm_storeu_pd(s[3],_mm_unpackhi_pd(hiA,hiB));
  return _mm256_cvtpd_ps(resp==0?low:resp==1?_mm256_sub_pd(_mm256_sub_pd(x,_mm256_mul_pd(d,band)),low):band);
 }
 void frame(const Input& a,float* out,int mode){
  for(int n=0;n<N;n+=2){
   auto& p=q[n];auto& v=q[n+1];p.prepare(a.g[n],a.d[n]);v.prepare(a.g[n+1],a.d[n+1]);
   auto g=_mm256_setr_pd(p.g,p.g,v.g,v.g),r=_mm256_setr_pd(p.reciprocal,p.reciprocal,v.reciprocal,v.reciprocal),d=_mm256_setr_pd(p.damping,p.damping,v.damping,v.damping);
   auto o=stage(_mm_loadu_ps(a.x.data()+2*n),z+2*n,g,r,d,mode==4?0:mode-1);
   if(mode==4){
    auto& p2=q2[n];auto& v2=q2[n+1];p2.prepare(a.g[n],1.4142f);v2.prepare(a.g[n+1],1.4142f);
    o=stage(o,z2+2*n,g,_mm256_setr_pd(p2.reciprocal,p2.reciprocal,v2.reciprocal,v2.reciprocal),_mm256_set1_pd(1.4142f),0);
   }
   _mm_storeu_ps(out+2*n,o);
  }
 }
};
template<class Engine>std::vector<double> run(const std::vector<Input>& in, int mode,int frames,std::vector<float>& out,Engine& q){
 using Clock=std::chrono::steady_clock;std::vector<double> t;
 for(int b=0;b<blocks;++b){auto start=Clock::now();for(int f=b*frames;f<(b+1)*frames;++f)q.frame(in[f],out.data()+size_t(f)*C,mode);auto end=Clock::now();t.push_back(std::chrono::duration<double,std::micro>(end-start).count());}
 return t;
}
double quant(std::vector<double> x,double p){std::sort(x.begin(),x.end());return x[size_t(p*(x.size()-1))];}
int main(){std::mt19937 gen(42);std::uniform_real_distribution<double> rnd(-1,1);std::cout<<"rate,mode,moving,frames,old_med_us,new_med_us,old_p99_us,new_p99_us,old_max_us,new_max_us,change_percent,exact_outputs\n";
 for(int rate:{48000,96000,192000,384000})for(int mode:{1,2,3,4})for(bool moving:{false,true}){
  int frames=rate/375;std::vector<Input> in(blocks*frames);std::array<double,N> baseg, based;
  for(int n=0;n<N;++n){baseg[n]=.05+.3*(1+rnd(gen));based[n]=.5+.3*rnd(gen);}
  for(size_t f=0;f<in.size();++f){auto& a=in[f];for(int c=0;c<C;++c)a.x[c]=float(rnd(gen));for(int n=0;n<N;++n){a.g[n]=baseg[n]*(moving?1+.3*std::sin(f*.011+n):1);a.d[n]=based[n]*(moving?1+.2*std::cos(f*.007+n):1);}}
  std::vector<float> a(in.size()*C),b(a.size());std::vector<double> old,now;
  for(int pass=0;pass<6;++pass){Old o;Bank q;std::vector<double> t,u;if(pass%2){u=run(in,mode,frames,b,q);t=run(in,mode,frames,a,o);}else{t=run(in,mode,frames,a,o);u=run(in,mode,frames,b,q);}
   assert(std::memcmp(a.data(),b.data(),a.size()*sizeof(float))==0);
   assert(!std::memcmp(o.z,q.z,sizeof(o.z))&&!std::memcmp(o.z2,q.z2,sizeof(o.z2)));

   old.insert(old.end(),t.begin()+2,t.end());now.insert(now.end(),u.begin()+2,u.end());
  }
  auto x=quant(old,.5),y=quant(now,.5);std::cout<<rate<<','<<mode<<','<<moving<<','<<frames<<','<<x<<','<<y<<','<<quant(old,.99)<<','<<quant(now,.99)<<','<<quant(old,1)<<','<<quant(now,1)<<','<<100*(y/x-1)<<','<<a.size()*6<<std::endl;
 }
}

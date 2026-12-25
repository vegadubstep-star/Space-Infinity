#include "AggregateV1.h"
#include <cstdio>
#include <chrono>
#include <random>
#include <array>
#include <vector>
using Clock=std::chrono::steady_clock;
volatile float sink;
int main(){
 const auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);warpopt::Table packed(t,ramp);aggregate::Tables tables(t,ramp);
 const int chord[8]{48,51,55,58,60,63,67,70};constexpr int V=24,N=16;
 std::array<float,N>w{},st{};std::array<double,N> sp{},ratio{};
 for(int i=0;i<N;++i){sp[i]=(i-7.5)/7.5;ratio[i]=std::exp2(sp[i]*.4/12);w[i]=1.f/16;st[i]=sp[i];}
 auto reference=[&](double*phase,const double*steps,int mode,float amount){
  auto shape=warpstudy::Shape::prepare(mode,amount);float s=0,side=0;
  for(int i=0;i<16;i+=4){const auto inc=_mm256_loadu_pd(steps+i),one=_mm256_set1_pd(1.);
   auto p=_mm256_add_pd(_mm256_loadu_pd(phase+i),inc);p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,one,_CMP_GE_OQ),one));
   _mm256_storeu_pd(phase+i,p);alignas(16)float vals[4];_mm_store_ps(vals,warpopt::wave4(packed,shape,p,inc));for(int k=0;k<4;++k){s+=vals[k]*w[i+k];side+=vals[k]*w[i+k]*st[i+k];}}
  return std::array<float,2>{s,side};
 };
 FILE* result=fopen("static.csv","w");fprintf(result,"rate,note,warp,amount,mode,relative_mid_db,relative_side_db,max_error,wraps,splits,backwards\n");
 for(int sr:{48000,96000})for(int note:{48,60,72,84,96})for(int mode:{2,3})for(float amount:{.15f,.5f,.85f}){
  for(int m=0;m<2;++m){aggregate::Stack s;double phase[N],steps[N];std::array<std::array<float,2>,128> hist{};
   for(int v=0;v<N;++v){phase[v]=s.phase[v]=std::fmod(.073*v+.017,1.);steps[v]=440*std::exp2((note-69)/12.)/sr*ratio[v];}
   double e[2]{},p[2]{},mx=0;
   for(int n=0;n<12000;++n){hist[n&127]=reference(phase,steps,mode,amount);
    const auto v=m?s.tick<true,true>(tables,n,steps,w.data(),st.data(),mode,amount,amount):s.tick<false,true>(tables,n,steps,w.data(),st.data(),mode,amount,amount);
    if(n>128){auto a=hist[(n-aggregate::delay)&127];for(int j=0;j<2;++j){const double d=v[j]-a[j];e[j]+=d*d;p[j]+=double(a[j])*a[j];mx=std::max(mx,std::abs(d));}}
   }
   fprintf(result,"%d,%d,%d,%.3f,%d,%.8f,%.8f,%.9g,%zu,%zu,%zu\n",sr,note,mode,amount,m,10*log10(e[0]/p[0]),10*log10(e[1]/p[1]),mx,s.wraps,s.splits,s.backwards);
  }
 }
 fclose(result);
 puts("rate,transpose,moving,repeat,method,mean_ms,p999_ms,max_ms,misses,callbacks");
 for(int sr:{48000,96000})for(int trans:{12,24})for(bool moving:{false,true}){
  auto go=[&](int method,int repeat){
   std::array<aggregate::Stack,V*2> stack{};double phase[V*2][N];float prior[V*2]{};
   for(int v=0;v<V*2;++v)for(int j=0;j<N;++j)phase[v][j]=stack[v].phase[j]=std::fmod(.073*j+.017*v,1.);
   constexpr int B=120;double base[V];for(int v=0;v<V;++v)base[v]=440*std::exp2((chord[v%8]+2*(v/8)+trans-69)/12.)/sr;
   std::array<double,B> elapsed{};float acc=0;
   for(int b=0;b<B;++b){const auto begin=Clock::now();for(int frame=0;frame<sr/375;++frame){
    const int n=b*(sr/375)+frame;
    for(int v=0;v<V;++v){const double rate=base[v]*(1.+.001*std::sin(n*.001+v*.04)),detune=moving?.015*std::sin(n*.007+v*.1):.002;float amount=moving?float(.45+.3*std::sin(n*.002+v*.02)):.6f;
     double steps[N];for(int i=0;i<N;++i)steps[i]=rate*ratio[i]*(1.+detune*sp[i]);
     for(int o=0;o<2;++o){const int k=2*v+o;float prev=n?prior[k]:amount;std::array<float,2> a;
      if(method==0)a=reference(phase[k],steps,o+2,amount);
      else if(method==1)a=stack[k].tick<false>(tables,n,steps,w.data(),st.data(),o+2,prev,amount);
      else a=stack[k].tick<true>(tables,n,steps,w.data(),st.data(),o+2,prev,amount);
      prior[k]=amount;acc+=a[0]+a[1];
     }
    }
   }elapsed[b]=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();}
   sink=acc;double mean=0;int misses=0;for(double x:elapsed){mean+=x;misses+=x>1000./375;}std::sort(elapsed.begin(),elapsed.end());
   printf("%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%d,%d\n",sr,trans,moving,repeat,method,mean/B,elapsed[B-1],elapsed.back(),misses,B);fflush(stdout);
  };
  for(int j=0;j<4;++j){if(j%2){go(2,j);go(1,j);go(0,j);}else{go(0,j);go(1,j);go(2,j);}}
 }
}

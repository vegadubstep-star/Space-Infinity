#include "FusedCentres.h"
#include <cstdio>
#include <random>
#include <chrono>
#include <cstring>
#include <cassert>
using Clock=std::chrono::steady_clock;
volatile float sink;
int main(){
 const auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);warpopt::Table table(t,ramp);
 std::mt19937_64 rng(6189);std::uniform_real_distribution<double> u(0,1);
 size_t bad[2]{},fast[2]{},maxzero[2]{};
 for(int i=0;i<600000;++i){
  alignas(32) double p[4],step[4];for(int j=0;j<4;++j){p[j]=u(rng);step[j]=std::exp2(-17+15.99*u(rng));}
  int m=i%2+2;double a=u(rng);auto sh=warpstudy::Shape::prepare(m,a);
  if(i%10==0){p[0]=0.;p[1]=sh.split;p[2]=.5;p[3]=std::nextafter(sh.split,0.);}
  alignas(16)float y[4],z[4],w[4];int r0,r1;
  _mm_store_ps(y,warpopt::wave4(table,sh,_mm256_load_pd(p),_mm256_load_pd(step)));
  _mm_store_ps(z,fusedcentres::wave4<0>(table,sh,_mm256_load_pd(p),_mm256_load_pd(step),&r0));
  _mm_store_ps(w,fusedcentres::wave4<1>(table,sh,_mm256_load_pd(p),_mm256_load_pd(step),&r1));
  fast[0]+=r0;fast[1]+=r1;
  for(int j=0;j<4;++j){bad[0]+=memcmp(y+j,z+j,4)!=0;bad[1]+=memcmp(y+j,w+j,4)!=0;}
 }
 fprintf(stderr,"2.4M samples per strategy mismatch %zu %zu, fast groups %zu %zu\n",bad[0],bad[1],fast[0],fast[1]);if(bad[0]||bad[1])return 1;
 constexpr int V=24,F=2048,N=16;
 std::array<double,N> ratio{},sp{};std::array<float,N>w{},st{};
 const int chord[8]{48,51,55,58,60,63,67,70};
 for(int i=0;i<N;++i){sp[i]=(i-7.5)/7.5;ratio[i]=std::exp2(sp[i]*.4/12);w[i]=1.f/16;st[i]=sp[i];}
 puts("rate,transpose,moving,repeat,old_ms,dynamic_ms,bound_ms");
 for(int sr:{48000,96000})for(int trans:{0,12,24})for(bool moving:{false,true}){
  auto go=[&](int mode){
    double ph[V][2][N],fr[V];
    for(int v=0;v<V;++v){fr[v]=440*std::exp2((chord[v%8]+2*(v/8)+trans-69)/12.)/sr;for(int j=0;j<N;++j)for(int o=0;o<2;++o)ph[v][o][j]=std::fmod(.073*j+.017*v+.21*o,1.);}
    float s=0,side=0;auto begin=Clock::now();
    for(int f=0;f<F;++f)for(int v=0;v<V;++v){
      double rate=fr[v]*(1.+.001*std::sin(f*.001+v*.04));
      double detune=moving?.015*std::sin(f*.007+v*.1):.002;
      float amount=moving?float(.45+.3*std::sin(f*.002+v*.02)):.6f;
      for(int o=0;o<2;++o){
       float x=0,y=0;
       if(mode<0)fusedcentres::render<-1>(table,ph[v][o],ratio.data(),sp.data(),w.data(),st.data(),rate,detune,o+2,amount,.6f,.9f,x,y);
       else if(mode==0)fusedcentres::render<0>(table,ph[v][o],ratio.data(),sp.data(),w.data(),st.data(),rate,detune,o+2,amount,.6f,.9f,x,y);
       else fusedcentres::render<1>(table,ph[v][o],ratio.data(),sp.data(),w.data(),st.data(),rate,detune,o+2,amount,.6f,.9f,x,y);
       s+=x;side+=y;
      }
    }sink=s+side;return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
  };
  go(-1);go(0);go(1);
  for(int k=0;k<6;k++){double a,b,c;if(k%2){c=go(1);b=go(0);a=go(-1);}else{a=go(-1);b=go(0);c=go(1);}printf("%d,%d,%d,%d,%.6f,%.6f,%.6f\n",sr,trans,moving,k,a,b,c);fflush(stdout);}
 }
}

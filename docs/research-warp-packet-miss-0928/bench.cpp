#include "Packet.h"
#include <chrono>
#include <cstdio>
#include <random>
using Clock=std::chrono::steady_clock;
volatile float sink;
int main(){
 auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);warpopt::Table table(t,ramp);
 std::mt19937_64 rng(619);std::uniform_real_distribution<double> u(0,1);
 size_t mismatch=0;
 for(int i=0;i<100000;i++){
   alignas(32) double p[16],q[16],r[16],sp[16];float w[16],st[16];
   for(int j=0;j<16;j++){p[j]=q[j]=u(rng);r[j]=.95+.1*u(rng);sp[j]=u(rng)*2-1;w[j]=u(rng);st[j]=u(rng)*2-1;}
   double rate=std::exp2(-14+10*u(rng)),d=.05*u(rng);auto sh=warpstudy::Shape::prepare(i%2+2,u(rng));
   float a=0,b=0,c=0,e=0;warppacket::Packet packet;
   for(int k=0;k<3;k++){packet.rate=-1.;warppacket::render(table,sh,p,r,sp,rate,d,w,st,.7f,.8f,a,b,nullptr);
   warppacket::render(table,sh,q,r,sp,rate,d,w,st,.7f,.8f,c,e,&packet);
   mismatch+=memcmp(p,q,sizeof(p))!=0||memcmp(&a,&c,4)!=0||memcmp(&b,&e,4)!=0;if(k==1)d+=.01;}
 }
 fprintf(stderr,"300k full stack comparisons mismatch %zu\n",mismatch);if(mismatch)return 1;
 constexpr int V=48,F=2400,N=16;
 std::array<double,N> rates{},spread{};std::array<float,N>w{},st{};
 for(int i=0;i<N;++i){double sp=(i-7.5)/7.5;rates[i]=std::exp2(sp*.4/12);spread[i]=sp;w[i]=1.f/16;st[i]=sp;}
 puts("rate,mode,transpose,motion,repeat,baseline_ms,packet_ms");
 for(int rate:{48000,96000})for(int mode:{2,3})for(int transpose:{0,12,24})for(int motion:{0,1}){
   auto go=[&](bool candidate){double ph[V][N],fr[V];warppacket::Packet packets[V];
   constexpr int chord[]{48,51,55,58,60,63,67,70};
   for(int v=0;v<V;++v){fr[v]=440*std::exp2((chord[v%8]-69.+transpose)/12.)/rate;for(int j=0;j<N;++j)ph[v][j]=std::fmod(.073*j+.017*v,1.);}
   float s=0,side=0;auto begin=Clock::now();
   for(int f=0;f<F;++f){
     float amount=motion?float(.75+.1*std::sin(f*.002)):.75f;
     double d=motion?.02*std::sin(f*.001):0.;
     auto sh=warpstudy::Shape::prepare(mode,amount);
     for(int v=0;v<V;++v){
       double r=fr[v]*(1.+.0001*std::sin(f*.001+v*.1));
       if(candidate)packets[v].rate=-1.;
       warppacket::render(table,sh,ph[v],rates.data(),spread.data(),r,d,w.data(),st.data(),.7f,.8f,s,side,candidate?&packets[v]:nullptr);
     }
   }sink=s+side;return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();};
   go(false);go(true);for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}printf("%d,%d,%d,%d,%d,%.6f,%.6f\n",rate,mode,transpose,motion,k,a,b);fflush(stdout);}
 }
}

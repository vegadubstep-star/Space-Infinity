#include "RateBank.h"
#include "VectorWarp16.h"
#include <cstdio>
#include <chrono>
#include <random>
using clockt=std::chrono::steady_clock;
volatile float sink=0;
int main(){
 const auto&t=infinity::nativeedge::table(true);warpstudy::Ramp ramp(t);
 ratebank::Bank bank(t,ramp);
 size_t bytes=0;for(auto& o:bank.octaves)bytes+=o.data.size()*sizeof(ratebank::Pair);fprintf(stderr,"bank bytes %zu\n",bytes);
 // Independent pointwise parity to actual clean-table periodic reference.
 std::mt19937_64 rng(6189);std::uniform_real_distribution<double> u(0,1);
 double delta=0,err=0,power=0;int n=200000;
 for(int i=0;i<n;++i){
  double p=u(rng),a=u(rng),step=std::exp2(-9.+7.9*u(rng));int m=i%2+2;
  auto sh=warpstudy::Shape::prepare(m,a);auto r=bank.prepare(step);float x=sh.at(ramp,t,p,step),y=bank.sample(r,sh,m,a,p);
  delta=std::max(delta,std::abs(double(y-x)));err+=(y-x)*(y-x);power+=x*x;
 }
 fprintf(stderr,"random samples %d max %.9g relative %.4fdB\n",n,delta,10*log10(err/power));
 // Compare adjacent octaves with representably neighboring rates.
 double jump=0;for(int e=-8;e<=-2;++e)for(int i=0;i<10000;++i){
  const double s=std::exp2(e),p=u(rng),a=u(rng);int m=i%2+2;auto sh=warpstudy::Shape::prepare(m,a);
  float x=bank.sample(bank.prepare(std::nextafter(s,0.)),sh,m,a,p),y=bank.sample(bank.prepare(s),sh,m,a,p);
  jump=std::max(jump,std::abs(double(x-y)));
 }
 fprintf(stderr,"octave adjacency max %.9g\n",jump);
 constexpr int V=48,F=2400,N=16;std::vector<float> mip(17*9*512),raw(17*512);
 for(int frame=0;frame<17;frame++)for(int l=0;l<9;l++)for(int p=0;p<512;p++){
    double z=0;for(int k=1;k<=std::max(1,256>>l);k++)z-=2*std::sin(2*3.141592653589793*k*p/512)/(3.141592653589793*k);
    mip[(frame*9+l)*512+p]=float(z);if(l==0)raw[frame*512+p]=float(2.*p/512-1);
 }
 auto reader=infinity::WarpedFrameRead::prepare(mip.data(),raw.data(),0,0.f);
 std::array<double,N> rates{},spr{};std::array<float,N>w{},st{};
 for(int i=0;i<N;++i){spr[i]=(i-7.5)/7.5;rates[i]=std::exp2(spr[i]*.4/12);w[i]=1.f/16;st[i]=spr[i];}
 puts("mode,transpose,moving,repeat,legacy_ms,bank_ms");
 for(int mode:{2,3})for(int transpose:{-12,0,12,24})for(bool moving:{false,true}){
  auto go=[&](bool candidate){
    double ph[V][N],fr[V];ratebank::Bank::Ratio packet[V][N];
    for(int v=0;v<V;++v){fr[v]=440*std::exp2((v%12-6+transpose)/12.)/48000;for(int j=0;j<N;++j){ph[v][j]=std::fmod(.073*j+.017*v,1.);packet[v][j]=bank.prepare(fr[v]*rates[j]);}}
    float s=0,side=0;auto begin=clockt::now();
    for(int f=0;f<F;++f){
     double motion=moving?1.+.02*std::sin(f*.001):1.;
     float amount=moving?float(.75+.1*std::sin(f*.002)):.75f;
     auto shape=warpstudy::Shape::prepare(mode,amount);
     for(int v=0;v<V;++v){
      double rate=fr[v]*motion;
      if(candidate){
       for(int i=0;i<N;++i){double inc=rate*rates[i];auto &p=ph[v][i];p+=inc;if(p>=1)p-=1;auto r=moving?bank.prepare(inc):packet[v][i];
        float a=r.oct?bank.sample(r,shape,mode,amount,p):shape.at(ramp,t,p,inc);s+=a*w[i];side+=a*w[i]*.8f*st[i];}
      }else infinity::renderVectorWarp16Guarded(ph[v],rates.data(),spr.data(),w.data(),st.data(),rate,0.,mode,amount,0.,true,amount,0.,reader,1.f,.8f,s,side);
     }
    }sink=s+side;return std::chrono::duration<double,std::milli>(clockt::now()-begin).count();
  };
  go(false);go(true);for(int k=0;k<6;k++){double a,b;if(k%2){b=go(true);a=go(false);}else{a=go(false);b=go(true);}printf("%d,%d,%d,%d,%.6f,%.6f\n",mode,transpose,moving,k,a,b);fflush(stdout);}
 }
}

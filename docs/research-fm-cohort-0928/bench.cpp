#include "Cohort.h"
#include "Smooth.h"
#include <cstdio>
#include <chrono>
#include <random>
#include <vector>
using namespace pmring;
using Clock=std::chrono::steady_clock;
constexpr double pi=3.1415926535897932384626433832795,phi=.137;
volatile float sink=0;
const auto& base=infinity::nativeedge::table(true);
const Polyphase table(base);
void weights(float*w,float*s,double tilt){float sum=0;for(int i=0;i<16;++i){w[i]=float(1.+tilt*(i-7.5)/7.5);sum+=w[i];}
    for(int i=0;i<16;++i){w[i]/=sum;s[i]=w[i]*float((i-7.5)/7.5);}}
int main(){
 std::mt19937_64 rng(118);std::uniform_real_distribution<double> u(0,1);
 double maxM=0,maxS=0,errM=0,errS=0,powM=0,powS=0;size_t comparisons=0,events=0;
 for(int k=0;k<20000;++k){
    std::array<Ring,16> a{};Cohort b;Events ea,eb;
    double pa[16],pb[16],step[16];float w[16],s[16];weights(w,s,u(rng)*.85);
    int factor=1<<(k%4);
    for(int t=0;t<16;++t){pa[t]=pb[t]=u(rng);step[t]=.002+.035*u(rng);}
    double theta=u(rng)*2*pi,main=.01+.7*u(rng),beta=.05+1.15*u(rng);
    for(int n=0;n<64;++n){
       double mod[9],der[9];for(int i=0;i<=factor;++i){const double angle=theta+main*i/factor;mod[i]=beta*std::sin(angle);der[i]=beta*main/factor*std::cos(angle);}
       auto x=separate(a,table,ea,n,pa,step,factor,mod,der,w,s);
       auto y=cohort(b,table,eb,n,pb,step,factor,mod,der,w,s);
       assert(ea.count==eb.count&&ea.overflow==eb.overflow);
       for(int t=0;t<16;++t)assert(pa[t]==pb[t]);
       const double dm=double(x.mid)-y.mid,ds=double(x.side)-y.side;
       maxM=std::max(maxM,std::abs(dm));maxS=std::max(maxS,std::abs(ds));
       errM+=dm*dm;errS+=ds*ds;powM+=double(x.mid)*x.mid;powS+=double(x.side)*x.side;
       theta+=main;++comparisons;
    } events+=ea.count;
 }
 std::fprintf(stderr,"%zu full16 comparisons, %zu events exact, max abs mid/side %.12g %.12g, RMS relative dB %.6f %.6f\n",comparisons,events,maxM,maxS,10*std::log10(errM/powM),10*std::log10(errS/powS));
 if(maxM>2e-6||maxS>2e-6)return 2;
 constexpr int stacks=48,taps=16,blocks=100;
 std::puts("rate,ratio,beta,repeat,variant,block,elapsed_ms,events,overflow");
 for(int rate:{48000,96000})for(int ratio:{2,4})for(double beta:{.15,.6,1.2}){
  const int block=rate/375;
  auto factorFor=[&](double f){int k=1;while(k<8&&beta*std::pow(2*pi*ratio*f/(rate*k),4)/384>1e-6)k*=2;return k;};
  auto run=[&](auto combined,int repeat){
    using State=std::conditional_t<decltype(combined)::value,Cohort,std::array<Ring,taps>>;
    std::vector<State> rings(stacks);std::array<Smooth,stacks> sm{};int factors[stacks];Events ev;double carrier[stacks][taps],steps[stacks][taps],phase[stacks]{};float w[stacks][16],s[stacks][16],sw[stacks]{},ss[stacks]{};
    for(int v=0;v<stacks;++v){factors[v]=factorFor(443+(v%8)*48);weights(w[v],s[v],.05*(v%8));for(int t=0;t<taps;++t){sw[v]+=w[v][t];ss[v]+=s[v][t];steps[v][t]=(443.+(v%8)*48.)/rate*std::exp2((t-7.5)*.3/90.);carrier[v][t]=.01*v+.047*t;}}
    float mix=0.;
    for(int bl=0;bl<blocks;++bl){
     auto begin=Clock::now();const size_t before=ev.count;
     for(int f=0;f<block;++f){const int n=bl*block+f;
      for(int v=0;v<stacks;++v){
       double mod[9],der[9],mainStep=(443.+(v%8)*48.)/rate;const int factor=factors[v];
       for(int k=0;k<=factor;++k){const double angle=2*pi*ratio*(phase[v]+mainStep*k/factor)+phi;mod[k]=beta*std::sin(angle);der[k]=beta*2*pi*ratio*mainStep/factor*std::cos(angle);}
       Pair x;
       if constexpr(decltype(combined)::value)x=cohort(rings[v],table,ev,n,carrier[v],steps[v],factor,mod,der,w[v],s[v]);
       else x=separate(rings[v],table,ev,n,carrier[v],steps[v],factor,mod,der,w[v],s[v]);
       const float y=sm[v].tick(n,float(2*mod[factor]));mix+=x.mid+y*sw[v]+.8f*(x.side+y*ss[v]);
       phase[v]+=mainStep;phase[v]-=std::floor(phase[v]);
      }}
     const double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
     std::printf("%d,%d,%.2f,%d,%s,%d,%.6f,%zu,%d\n",rate,ratio,beta,repeat,decltype(combined)::value?"cohort":"separate",bl,ms,ev.count-before,int(ev.overflow));
     if(ev.overflow){std::fprintf(stderr,"unsupported boundary\n");std::exit(4);}
    }sink=mix;
  };
  for(int r=0;r<4;++r)if(r%2){run(std::true_type{},r);run(std::false_type{},r);}else{run(std::false_type{},r);run(std::true_type{},r);}
  std::fflush(stdout);
 }
}

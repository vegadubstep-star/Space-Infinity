#include "Ring.h"
#include "VectorGate.h"
#include "Smooth.h"
#include <cstdio>
#include <chrono>
#include <cstring>
#include <random>
#include <vector>
using namespace pmring;
using Clock=std::chrono::steady_clock;
constexpr double pi=3.1415926535897932384626433832795,phi=.137;
volatile float sink=0;
const auto& base=infinity::nativeedge::table(true);
const Polyphase table(base);
template<bool packed> float tick(Ring&r,Events& ev,int64_t n,double q0,double step,int factor,const double* mod,const double* der,double smooth=0.){
    for(int k=0;k<factor;k++){
        const double a=q0+step*k/factor+mod[k], b=q0+step*(k+1)/factor+mod[k+1];
        crossings(a,b,step/factor+der[k],step/factor+der[k+1],k,factor,n,ev,[&](int64_t start,double f,int sign){
            if constexpr(packed)r.packed(table,start,f,sign);else r.scalar(base,start,f,sign);
        });
    }
    const double q=q0+step+mod[factor];
    return r.finish(n,float(2*(q-std::floor(q))-1+smooth));
}
float stackTick(std::array<Ring,16>&r,Events&ev,int64_t n,const double*phase,const double*step,int factor,const double*mod,const double*der){
    vectorGate(phase,step,factor,n,mod,der,ev,[&](int tap,int64_t start,double frac,int sign){r[tap].packed(table,start,frac,sign);});
    float mix=0.;
    for(int t=0;t<16;++t){double q=phase[t]+step[t]+mod[factor];mix+=r[t].finish(n,float(2*(q-std::floor(q))-1));}
    return mix;
}
void checkGate(){
    std::mt19937_64 rng(161);std::uniform_real_distribution<double> u(0,1);
    size_t comparisons=0,events=0;double maxError=0.;
    for(int k=0;k<10000;++k){
        std::array<Ring,16>a{},b{};Events ea,eb;double phase[16],step[16];int factor=1<<(k%4);
        for(int i=0;i<16;++i){phase[i]=u(rng);step[i]=.002+.035*u(rng);}
        double theta=u(rng)*2*pi,main=.01+.7*u(rng),beta=.05+1.15*u(rng);
        for(int n=0;n<32;++n){
            double mod[9],der[9];
            for(int i=0;i<=factor;++i){double angle=theta+main*i/factor;mod[i]=beta*std::sin(angle);der[i]=beta*main/factor*std::cos(angle);}
            float x=0.;
            for(int i=0;i<16;++i)x+=tick<true>(a[i],ea,n,phase[i],step[i],factor,mod,der);
            float y=stackTick(b,eb,n,phase,step,factor,mod,der);
            maxError=std::max(maxError,std::abs(double(x)-y));
            if(std::memcmp(a.data(),b.data(),sizeof(a))!=0||ea.count!=eb.count||ea.overflow!=eb.overflow||x!=y){
                std::fprintf(stderr,"gate mismatch k=%d n=%d factor=%d events=%zu/%zu error=%g\n",k,n,factor,ea.count,eb.count,double(x)-y);std::exit(5);}
            for(int i=0;i<16;++i){phase[i]+=step[i];phase[i]-=std::floor(phase[i]);}
            theta+=main;++comparisons;
        } events+=ea.count;
    }
    std::fprintf(stderr,"%zu full16 stack comparisons, %zu events exact, max error %.12g\n",comparisons,events,maxError);
}
int main(int argc,char**argv){
    checkGate();
    // Phase correction parity on fractional and overlapping events incl. exact
    // integer positions (direct deposition equality only, not root behavior).
    std::mt19937_64 rng(916);std::uniform_real_distribution<double> u(0,1);
    double maxerr=0.,sum=0.,power=0.;
    for(int trial=0;trial<100000;trial++){
        Ring a,b;
        for(int i=0;i<4;++i){
            int n=int(rng()%N);double f=(trial%97==0)?0.:u(rng);int sign=(rng()&1)?1:-1;
            a.scalar(base,n,f,sign);b.packed(table,n,f,sign);
        }
        for(int k=0;k<N;++k){double e=double(a.correction[k])-b.correction[k];maxerr=std::max(maxerr,std::abs(e));sum+=e*e;power+=double(a.correction[k])*a.correction[k];}
    }
    std::fprintf(stderr,"400000 deposits maximum %.12g, relative %.6f dB\n",maxerr,10*std::log10(sum/power));
    if(maxerr>1e-6)return 1;
    if(argc>1&&std::strcmp(argv[1],"render")==0){
        // Technical stationary waveform data, not a music composition. Warm
        // up 2*delay to converge the ring and capture one coherent period.
        for(int rate:{48000,96000})for(int hz:{443,881,1759})for(int ratio:{2,4})for(double beta:{.15,.6,1.2})for(int factor:{1,2,4,8}){
            Ring a,b;Events ea,eb;const double step=double(hz)/rate;double max=0.;size_t count=0;
            char name[256];std::snprintf(name,sizeof(name),"raw/%d-%d-%d-%d-%d.bin",rate,hz,ratio,int(beta*100+.5),factor);
            auto* out=std::fopen(name,"wb");if(!out)return 2;
            for(int n=-2*delay;n<rate+delay;n++){
                double mod[9],der[9];const double q0=step*(n-1);
                for(int k=0;k<=factor;k++){
                    const double angle=2*pi*ratio*(q0+step*k/factor)+phi;
                    mod[k]=beta*std::sin(angle);der[k]=beta*2*pi*ratio*step/factor*std::cos(angle);
                }
                if(n==1){ea={};eb={};}
                const auto x=tick<false>(a,ea,n,q0,step,factor,mod,der),y=tick<true>(b,eb,n,q0,step,factor,mod,der);
                if(n-delay>=0&&n-delay<rate){max=std::max(max,std::abs(double(x)-y));std::fwrite(&y,sizeof(y),1,out);++count;}
                if(n==rate){std::printf("%d,%d,%d,%.2f,%d,%zu,%zu,%zu,%d,%.9g\n",rate,hz,ratio,beta,factor,ea.count,eb.count,eb.maxEvents,int(ea.overflow||eb.overflow),max);}
            }
            std::fclose(out);if(count!=size_t(rate)||ea.overflow||eb.overflow||max>2e-6)return 3;
        }
        return 0;
    }
    // Isolated source budget under 24 notes, two independent 16-tap
    // stacks. Synthetic pure sine modulator per stack shared over taps.
    constexpr int stacks=48,taps=16,blocks=100;
    std::puts("rate,ratio,beta,max_subintervals,repeat,variant,block,elapsed_ms,events,overflow");
    for(int rate:{48000,96000})for(int ratio:{2,4})for(double beta:{.15,.6,1.2}){
        const int block=rate/375;
        const auto factorFor=[&](double f){
            int k=1;while(k<8&&beta*std::pow(2*pi*ratio*f/(rate*k),4)/384>1e-6)k*=2;return k;};
        const int fixed=factorFor(443+7*48);
        auto run=[&](auto packed,int repeat){
            std::vector<std::array<Ring,taps>> rings(stacks);std::array<Smooth,stacks> smooth{};int factors[stacks];Events ev;double carrier[stacks][taps],steps[stacks][taps],phase[stacks]{};
            for(int v=0;v<stacks;++v)factors[v]=decltype(packed)::value?factorFor(443+(v%8)*48):fixed;
            for(int v=0;v<stacks;++v)for(int t=0;t<taps;++t){
                steps[v][t]=(443.+(v%8)*48.)/rate*std::exp2((t-7.5)*.3/90.);
                carrier[v][t]=.01*v+.047*t;
            }
            float mix=0.;
            for(int bl=0;bl<blocks;++bl){
                const auto begin=Clock::now();const size_t before=ev.count;
                for(int f=0;f<block;++f){
                    const int n=bl*block+f;
                    for(int v=0;v<stacks;++v){
                        const double mainStep=(443.+(v%8)*48.)/rate;
                        const int factor=factors[v];
                        double mod[9],der[9];
                        for(int k=0;k<=factor;++k){const double angle=2*pi*ratio*(phase[v]+mainStep*k/factor)+phi;
                            mod[k]=beta*std::sin(angle);der[k]=beta*2*pi*ratio*mainStep/factor*std::cos(angle);}
                        mix+=stackTick(rings[v],ev,n,carrier[v],steps[v],factor,mod,der);
                        mix+=float(taps*smooth[v].tick(n,float(2*mod[factor])));
                        for(int t=0;t<taps;++t){carrier[v][t]+=steps[v][t];carrier[v][t]-=std::floor(carrier[v][t]);}
                        phase[v]+=mainStep;phase[v]-=std::floor(phase[v]);
                    }
                }
                const double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
                std::printf("%d,%d,%.2f,%d,%d,%s,%d,%.6f,%zu,%d\n",rate,ratio,beta,fixed,repeat,decltype(packed)::value?"adaptive":"fixed",bl,ms,ev.count-before,int(ev.overflow));
                if(ev.overflow){std::fprintf(stderr,"unsupported exact event boundary/overflow in synthetic test\n");std::exit(4);}
            }
            sink=mix;
        };
        for(int r=0;r<4;++r)if(r%2){run(std::true_type{},r);run(std::false_type{},r);}else{run(std::false_type{},r);run(std::true_type{},r);}
        std::fflush(stdout);
    }
}

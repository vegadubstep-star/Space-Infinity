// Source-rate island, using actual legacy positive16 oscillator and real SVF.
// Only the source runs at 2x. Delayed controls and all filter state run at 4x.
// Research fixture; not the processor or a release candidate yet.
#include "AnalogueCircuit.h"
#include "NativeEdgeQuality.h"
#include "PositiveSaw.h"
#include "SmoothSource.h"
#include <array>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <chrono>
#include <cmath>
#include <vector>
#include <string>
#include <iomanip>
#include <cstdint>
#include <random>
#include <immintrin.h>
#include <cstring>
using D16=std::array<double,16>;
using F16=std::array<float,16>;
constexpr int notes=24,delay=16,mask=31;
constexpr double pi=3.14159265358979323846;
constexpr std::array<float,8> h{-.00020930368248741848f,.0013743675615971816f,-.005292199444334453f,.015325094517756689f,-.03712777456543936f,.08142207653239435f,-.18106189382101998f,.625569632901533f};
struct Control {
    D16 ratio[2],pair[2],inv[2],log[2];double maxratio[2]{};double g;float resonance;
};
struct Stereo {float mid=0,side=0;};
struct History {
    std::array<Stereo,32> ring{};
    void push(int j,Stereo x) {ring[j&mask]=x;}
    Stereo sample(int n) const {
        int j=n/2;
        if(!(n&1))return ring[(j-8)&mask];
        Stereo v{};
        for(int k=0;k<8;++k) {
            const auto a=ring[(j-k)&mask],b=ring[(j-15+k)&mask];
            v.mid+=(a.mid+b.mid)*h[k];v.side+=(a.side+b.side)*h[k];
        }
        return v;
    }
};
struct alignas(32) Note {
    alignas(32) D16 phase[2];
    History history;
    double filter[2][2]{},cascade[2][2]{};
    AnalogueLadder ladder[2];
    double pitch;
    int start,release;
};
struct Fixture {
    int host,rate,N,mode,motion,shape;
    double cutoff,attack,releaseSeconds;
    std::array<Note,notes> initial;
    F16 weights[2],stereo[2];
    std::vector<Control> controls;
    std::vector<std::array<float,notes>> env;
    Fixture(int hs,int fm,int mo,int sh,double fc,double secs):host(hs),rate(4*hs),N(int(rate*secs)&~1),mode(fm),motion(mo),shape(sh),cutoff(fc),attack(.46),releaseSeconds(3.2),controls(N+delay),env(N) {
        std::mt19937_64 gen(562122);std::uniform_real_distribution<double> random(0,1);
        int chord[8]{48,55,60,64,67,72,76,79};
        for(int i=0;i<notes;i++){
            auto& v=initial[i];
            v.pitch=440*std::exp2((chord[i%8]+(i/8==1?2:i/8==2?5:0)-69)/12.)/rate;
            v.start=(int(rate*.12*(i/8))&~1); v.release=(int(rate*.12*(i/8+1))&~1);
            if(i/8==2)v.release=N+1;
            for(int o=0;o<2;++o)for(int tap=0;tap<16;++tap)v.phase[o][tap]=random(gen);
        }
        for(int o=0;o<2;++o)for(int k=0;k<16;++k){
            stereo[o][k]=float((k%2?1:-1)*(0.25+.75*(k/2)/7.));
            weights[o][k]=float((k==0?1.25:.95)/16);
        }
        for(int n=0;n<N+delay;n++){
            auto& p=controls[n];const double t=double(n)/rate;
            const double moving=motion==0?0:motion==1?std::sin(2*pi*.60*t):std::sin(2*pi*17.*t);
            const double cents[2]{30.+17.*moving,42.-6.*moving};
            for(int o=0;o<2;++o)for(int k=0;k<16;++k){
                const double u=k==0?0:(k%2?1.:-1.)*double((k+1)/2)/8.;
                p.ratio[o][k]=std::exp2(u*cents[o]/1200.);
                const auto prior=n?controls[n-1].ratio[o][k]:p.ratio[o][k];
                p.pair[o][k]=.5*(p.ratio[o][k]+prior);
                p.log[o][k]=std::log2(p.ratio[o][k]);p.inv[o][k]=1./p.pair[o][k];p.maxratio[o]=std::max(p.maxratio[o],p.pair[o][k]);
            }
            double fc=motion?cutoff*(1+.30*std::sin(2*pi*.81*t)):cutoff;
            p.g=std::tan(pi*fc/rate);p.resonance=.17f;
            if(n<N)for(int j=0;j<notes;j++){
                const auto& v=initial[j];const auto age=double(n-v.start)/rate;
                const auto held=double(std::min(n,v.release)-v.start)/rate;
                env[n][j]=age<0?0.f:float((.92*(1-std::exp(-held/attack)))*std::exp(-std::max(0.,double(n-v.release)/rate)/releaseSeconds));
            }
        }
    }
};
struct Result {std::vector<float> out;double ms;std::size_t calls;std::array<Note,notes> final;};
Result render(Fixture const& f,int radius,bool low){
    using namespace infinity;
    nativeedge::StepTable table(true,radius,nativeedge::StepTable::resolution/2);
    Result result;result.out.resize(2*f.N);result.final=f.initial;auto& voices=result.final;
    // A fixed source latency of 16 internal samples is applied in both
    // arms, but high reference output is stored directly at its own age.
    // The lower-rate arm processes controls at n-delay and must drain.
    PreparedAnalogueSvf filter,second;
    size_t calls=0;
    auto t0=std::chrono::steady_clock::now();
    for(int n=0;n<f.N+(low?delay:0);n++){
        int age=n-(low?delay:0);
        const auto& p=f.controls[n];
        const auto& ctl=f.controls[std::clamp(age,0,f.N-1)];
        filter.prepare(ctl.g,1.4142f-ctl.resonance*1.34f);
        second.prepare(ctl.g,1.4142f);
        float l=0,r=0;
        for(int j=0;j<notes;j++){
            auto& v=voices[j];Stereo x{};
            // Source time, independent from filter/control time.
            if(n>=v.start&&n<f.N+(low?delay:0)&&(!low||!(n&1))){
                for(int o=0;o<2;++o){
                    const double pitch=v.pitch*(o?1.0:1.0);
                    const bool pulse=o==1&&f.shape==1;
                    const float level=o==0?.58f:.36f, width=1;
                    if(low){
                        // At note start the first 2x source frame is aligned
                        // with the first original 4x advance, not twice it.
                        if(n==v.start)for(int k=0;k<16;k++)
                            v.phase[o][k]=nativeedge::wrap(v.phase[o][k]-pitch*(2.*p.pair[o][k]-p.ratio[o][k]));
                        double maxratio=p.maxratio[o];
                        const double extent=2*pitch*maxratio*radius;
                        int m=pulse?(extent<.24?2:extent<.48?1:-1):(extent<.5?0:extent<1?3:-1);
                        if(m>=0)nativeedge::renderAdjacentPreparedStack16Avx2(table,v.phase[o].data(),p.pair[o].data(),p.inv[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,.48,level,width,m,x.mid,x.side);
                        else nativeedge::renderStackAvx2(table,v.phase[o].data(),p.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,.48,level,width,pulse,x.mid,x.side);
                    }else{
                        if(pulse)renderPositivePulse16(v.phase[o].data(),p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,level,width,x.mid,x.side);
                        else renderPositiveSaw16(v.phase[o].data(),p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,level,width,x.mid,x.side);
                    }
                    ++calls;
                }
            }
            if(low){
                if(!(n&1))v.history.push(n/2,x);
                x=v.history.sample(n);
            }
            if(age<v.start||age>=f.N)continue;
            const float input[2]{x.mid+x.side,x.mid-x.side};
            float y[2]{};
            for(int c=0;c<2;++c){
                if(f.mode==5)y[c]=v.ladder[c].process(input[c],ctl.g/(1+ctl.g),ctl.resonance,1.3f);
                else{y[c]=filter.process(input[c],v.filter[c])[0];if(f.mode==4)y[c]=second.process(y[c],v.cascade[c])[0];}
            }
            const float gain=f.env[age][j]/5;
            l+=y[0]*gain;r+=y[1]*gain;
        }
        if(age>=0&&age<f.N){result.out[2*age]=l;result.out[2*age+1]=r;}
    }
    result.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();result.calls=calls;
    return result;
}
// Source phase, interpolation and filter states have different access
// patterns. Persistent hot SoA lives in a preallocated bank; no per-voice
// ring or scalar filter loads during the frame dispatch.
struct alignas(32) Bank {
    struct alignas(32) Phase{D16 p[2];};
    Phase phases[notes];
    alignas(32) float mid[32][notes]{},side[32][notes]{};
    alignas(32) double svf[2][2][notes]{},cascade[2][2][notes]{};
    alignas(32) float ml[notes]{},sl[notes]{},left[notes]{},right[notes]{};
};
inline __m128 filter4(__m128 x,double* s0,double* s1,__m256d g,__m256d reciprocal){
    const auto a=_mm256_load_pd(s0),b=_mm256_load_pd(s1);
    const auto band=_mm256_mul_pd(_mm256_add_pd(a,_mm256_mul_pd(g,_mm256_sub_pd(_mm256_cvtps_pd(x),b))),reciprocal);
    const auto lo=_mm256_add_pd(b,_mm256_mul_pd(g,band));
    _mm256_store_pd(s0,_mm256_sub_pd(_mm256_add_pd(band,band),a));
    _mm256_store_pd(s1,_mm256_sub_pd(_mm256_add_pd(lo,lo),b));
    return _mm256_cvtpd_ps(lo);
}
Result renderBank(Fixture const& f,int radius,bool low,bool compensated=false,bool spline=false){
    using namespace infinity;
    if(f.mode==5)throw std::runtime_error("nonlinear fallback is original 4x; never lower this filter");
    nativeedge::StepTable table(true,radius,nativeedge::StepTable::resolution/2);
    Result result;result.out.resize(2*f.N);result.final=f.initial;
    Bank b;
    for(int j=0;j<notes;++j)for(int o=0;o<2;++o)b.phases[j].p[o]=f.initial[j].phase[o];
    size_t calls=0;auto t0=std::chrono::steady_clock::now();
    for(int n=0;n<f.N+(low?delay:0);++n){
        int age=n-(low?delay:0);
        const auto& controls=f.controls[n];
        const auto& ctl=f.controls[std::clamp(age,0,f.N-1)];
        if(!low||!(n&1)){
            // Constant input order, one contiguous frame write. Do not mix
            // samples that belong to different generations.
            auto* m=b.mid[low?(n/2)&mask:0];
            auto* s=b.side[low?(n/2)&mask:0];
            for(int j=0;j<notes;j++){
                const auto& v=f.initial[j];Stereo x{};
                if(n>=v.start&&n<f.N+(low?delay:0)){
                    for(int o=0;o<2;++o){
                        const double pitch=v.pitch;const bool pulse=o==1&&f.shape==1;
                        const float level=o==0?.58f:.36f;
                        auto* p=b.phases[j].p[o].data();
                        if(low){
                            if(n==v.start)for(int k=0;k<16;k++)p[k]=nativeedge::wrap(p[k]-pitch*(2.*controls.pair[o][k]-controls.ratio[o][k]));
                            const double extent=2*pitch*controls.maxratio[o]*radius;
                            int mode=pulse?(extent<.24?2:extent<.48?1:-1):(extent<.5?0:extent<1?3:-1);
                            if(spline){
                                if(extent/radius>=.12)throw std::runtime_error("unproved pulse/saw support");
                                if(pulse)padisland::render16<true>(p,controls.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,level,1,x.mid,x.side);
                                else padisland::render16<false>(p,controls.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,level,1,x.mid,x.side);
                            }else if(compensated){
                                if(pulse)renderPositivePulse16(p,controls.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,1,level,1,x.mid,x.side);
                                else renderPositiveSaw16(p,controls.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,1,level,1,x.mid,x.side);
                            }else if(mode>=0)nativeedge::renderAdjacentPreparedStack16Avx2(table,p,controls.pair[o].data(),controls.inv[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,.48,level,1,mode,x.mid,x.side);
                            else nativeedge::renderStackAvx2(table,p,controls.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),2*pitch,.48,level,1,pulse,x.mid,x.side);
                        }else if(pulse)renderPositivePulse16(p,controls.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,level,1,x.mid,x.side);
                        else renderPositiveSaw16(p,controls.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,level,1,x.mid,x.side);
                        ++calls;
                    }
                }
                m[j]=x.mid;s[j]=x.side;
            }
        }
        if(age<0||age>=f.N)continue;
        const float* m=b.mid[low?((n/2)-8)&mask:0];
        const float* s=b.side[low?((n/2)-8)&mask:0];
        if(low&&((n&1)||compensated)){
            constexpr std::array<float,8> compensOdd{-.000330436664594f,.00232722272011f,-.00931987528639f,.0276203565651f,-.0674803477501f,.146088320103f,-.30330818237f,.704402942683f};
            constexpr std::array<float,9> compensEven{.00000977400731584f,-.000087089456068f,.000439976018878f,-.00165934901069f,.0052655069151f,-.015312554577f,.0449814062896f,-.159570278928f,1.25186521748f};
            constexpr std::array<float,8> splineOdd{-0.000734640642218f,0.00514343748342f,-0.0204155512827f,0.0596405507507f,-0.142056135348f,0.292354523048f,-0.538095578027f,0.844163394018f};
            constexpr std::array<float,9> splineEven{4.76591419837e-05f,-0.000421872743964f,0.00211100317758f,-0.00784489940654f,0.0242925774882f,-0.0675825455454f,0.181277134695f,-0.513612354558f,1.7634665955f};
            const int back=(n&1)?15:16;
            const int j=n/2;
            for(int i=0;i<notes;i+=8){
                auto sm=_mm256_setzero_ps(),ss=_mm256_setzero_ps();
                for(int k=0;k<8;k++){
                    const auto c=_mm256_set1_ps(spline?((n&1)?splineOdd[k]:splineEven[k]):compensated?((n&1)?compensOdd[k]:compensEven[k]):h[k]);
                    const int a=(j-k)&mask, bb=(j-back+k)&mask;
                    sm=_mm256_add_ps(sm,_mm256_mul_ps(_mm256_add_ps(_mm256_load_ps(b.mid[a]+i),_mm256_load_ps(b.mid[bb]+i)),c));
                    ss=_mm256_add_ps(ss,_mm256_mul_ps(_mm256_add_ps(_mm256_load_ps(b.side[a]+i),_mm256_load_ps(b.side[bb]+i)),c));
                }
                if(compensated&&!(n&1)){
                    const auto c=_mm256_set1_ps(spline?splineEven[8]:compensEven[8]);const auto a=(j-8)&mask;
                    sm=_mm256_add_ps(sm,_mm256_mul_ps(c,_mm256_load_ps(b.mid[a]+i)));
                    ss=_mm256_add_ps(ss,_mm256_mul_ps(c,_mm256_load_ps(b.side[a]+i)));
                }
                _mm256_store_ps(b.ml+i,sm);_mm256_store_ps(b.sl+i,ss);
            }
            m=b.ml;s=b.sl;
        }
        const auto g=_mm256_set1_pd(ctl.g);
        const double damping=1.4142f-ctl.resonance*1.34f;
        const auto recip=_mm256_set1_pd(1/(1+ctl.g*(ctl.g+damping)));
        const auto recip2=_mm256_set1_pd(1/(1+ctl.g*(ctl.g+1.4142f)));
        float l=0,r=0;
        for(int i=0;i<notes;i+=4){
            __m128 m4=_mm_load_ps(m+i),s4=_mm_load_ps(s+i);
            // All eight notes in each cohort start together. Filter history
            // for not-yet-started slots must not consume symmetric pre-ring.
            if(age<f.initial[i].start)continue;
            auto yl=filter4(_mm_add_ps(m4,s4),b.svf[0][0]+i,b.svf[0][1]+i,g,recip);
            auto yr=filter4(_mm_sub_ps(m4,s4),b.svf[1][0]+i,b.svf[1][1]+i,g,recip);
            if(f.mode==4){
                yl=filter4(yl,b.cascade[0][0]+i,b.cascade[0][1]+i,g,recip2);
                yr=filter4(yr,b.cascade[1][0]+i,b.cascade[1][1]+i,g,recip2);
            }
            const auto gains=_mm_div_ps(_mm_loadu_ps(f.env[age].data()+i),_mm_set1_ps(5));
            _mm_store_ps(b.left+i,_mm_mul_ps(yl,gains));_mm_store_ps(b.right+i,_mm_mul_ps(yr,gains));
            for(int k=i;k<i+4;++k){l+=b.left[k];r+=b.right[k];}
        }
        result.out[2*age]=l;result.out[2*age+1]=r;
    }
    result.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();result.calls=calls;
    for(int j=0;j<notes;++j){
        for(int o=0;o<2;++o)result.final[j].phase[o]=b.phases[j].p[o];
        for(int c=0;c<2;++c)for(int k=0;k<2;++k){
            result.final[j].filter[c][k]=b.svf[c][k][j];
            result.final[j].cascade[c][k]=b.cascade[c][k][j];
        }
    }
    return result;
}
int main(int argc,char**argv){
    if(argc!=8)return 2;
    int host=std::stoi(argv[1]), mode=std::stoi(argv[2]),motion=std::stoi(argv[3]),shape=std::stoi(argv[4]),radius=std::stoi(argv[5]);double fc=std::stod(argv[6]),secs=std::stod(argv[7]);
    Fixture f(host,mode,motion,shape,fc,secs);
    std::string prefix=std::string(argv[1])+"-"+argv[2]+"-"+argv[3]+"-"+argv[4]+"-"+argv[5]+"-"+argv[6];
    const int order[]{0,1,2,3,4,4,3,2,1,0};
    std::vector<float> ref;
    std::array<Note,notes> refFinal;
    for(int i=0;i<10;++i){
        int route=order[i];auto r=route==0?render(f,radius,false):renderBank(f,radius,route>=2,route>=3,route==4);
        std::cout<<prefix<<","<<i<<","<<route<<","<<r.ms<<","<<r.calls<<std::endl;
        if(i==0){ref=r.out;refFinal=r.final;}
        if(route==1){
            if(r.out!=ref)throw std::runtime_error("4x bank audio differs");
            for(int j=0;j<notes;++j)for(int c=0;c<2;++c)for(int k=0;k<2;++k)
                if(r.final[j].filter[c][k]!=refFinal[j].filter[c][k]||r.final[j].cascade[c][k]!=refFinal[j].cascade[c][k]||r.final[j].phase[c]!=refFinal[j].phase[c])
                    throw std::runtime_error("4x bank final stage state differs");
        }
        if(i<5){std::ofstream out(prefix+(route==0?"-ref.f32":route==1?"-bank.f32":route==2?"-low.f32":route==3?"-comp.f32":"-spline.f32"),std::ios::binary);out.write(reinterpret_cast<const char*>(r.out.data()),r.out.size()*sizeof(float));}
    }
    return 0;
}

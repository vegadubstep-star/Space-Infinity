// Combined source/filter island qualification with original note colour
// classes, two independent source histories, full high-rate sub/noise,
// distinct filter and envelope ages, and mode0/4 filter bank.
// The fixture is not FL Studio or actual factory playback.
#define main prior_fixture_main
#include "island.cpp"
#undef main
#include "SignatureVoicing.h"
#include "AnalogueResponse.h"
#include "StereoCircuitKernels.h"
struct SourceHistory {
    alignas(32) float m[32][notes]{},s[32][notes]{};
    alignas(32) float mid[notes]{},side[notes]{};
    void read(int n,bool spline){
        // Coefficients overwritten by generation script below from the
        // specified least-squares pass/stop constraints, not hand tuned.
        constexpr std::array<float,8> compensOdd{-.000330436664594f,.00232722272011f,-.00931987528639f,.0276203565651f,-.0674803477501f,.146088320103f,-.30330818237f,.704402942683f};
constexpr std::array<float,9> compensEven{.00000977400731584f,-.000087089456068f,.000439976018878f,-.00165934901069f,.0052655069151f,-.015312554577f,.0449814062896f,-.159570278928f,1.25186521748f};
constexpr std::array<float,8> splineOdd{-0.000734640642218f,0.00514343748342f,-0.0204155512827f,0.0596405507507f,-0.142056135348f,0.292354523048f,-0.538095578027f,0.844163394018f};
constexpr std::array<float,9> splineEven{4.76591419837e-05f,-0.000421872743964f,0.00211100317758f,-0.00784489940654f,0.0242925774882f,-0.0675825455454f,0.181277134695f,-0.513612354558f,1.7634665955f};
        const int j=n/2,back=(n&1)?15:16;
        for(int i=0;i<notes;i+=8){
            auto mm=_mm256_setzero_ps(),ss=_mm256_setzero_ps();
            for(int k=0;k<8;++k){
                const float coeff=spline?((n&1)?splineOdd[k]:splineEven[k]):(n&1)?compensOdd[k]:compensEven[k];
                const int a=(j-k)&mask,b=(j-back+k)&mask;
                const auto c=_mm256_set1_ps(coeff);
                mm=_mm256_add_ps(mm,_mm256_mul_ps(c,_mm256_add_ps(_mm256_load_ps(m[a]+i),_mm256_load_ps(m[b]+i))));
                ss=_mm256_add_ps(ss,_mm256_mul_ps(c,_mm256_add_ps(_mm256_load_ps(s[a]+i),_mm256_load_ps(s[b]+i))));
            }
            if(!(n&1)){
                const auto c=_mm256_set1_ps(spline?splineEven[8]:compensEven[8]);const int a=(j-8)&mask;
                mm=_mm256_add_ps(mm,_mm256_mul_ps(c,_mm256_load_ps(m[a]+i)));
                ss=_mm256_add_ps(ss,_mm256_mul_ps(c,_mm256_load_ps(s[a]+i)));
            }
            _mm256_store_ps(mid+i,mm);_mm256_store_ps(side+i,ss);
        }
    }
};
struct ActualNote {
    infinity::SignatureVoice sig;
    AnalogueColour colour;
    double svf[2][2]{},cascade[2][2]{};
    float pole[2]{};
    double subPhase=0;
    uint32_t noise=194372;
    float sub=0;
};
struct StageResult {double ms;std::vector<float> pcm;size_t calls;std::array<ActualNote,notes> state;};
StageResult stage(Fixture const& f,int route,float drive,float signature){
    using namespace infinity;
    const bool low=route>=2,spline=route==3,bank=route!=0;
    StageResult out{};out.pcm.resize(f.N*2);
    alignas(32) Bank::Phase phase[notes];
    SourceHistory src[2];
    alignas(32) float filterIn[2][notes]{},filterOut[2][notes]{};
    alignas(32) double state[2][2][notes]{},cascade[2][2][notes]{};
    alignas(32) float pole[2][notes]{};
    auto& notesState=out.state;
    for(int j=0;j<notes;j++){
        for(int o=0;o<2;++o)phase[j].p[o]=f.initial[j].phase[o];
        notesState[j].noise+=j*9171;
    }
    SignatureCoefficients sigCoeffs;sigCoeffs.prepare(f.rate);
    MusicalDrive preDrive;preDrive.configure(drive,18.f);
    // Mild memory-bearing colour stage is held exactly at 4x.
    const auto col=AnalogueColourSettings::make(.012f,.015f,.04f,.025f,f.rate);
    PreparedAnalogueSvf filter,second;
    auto t0=std::chrono::steady_clock::now();
    for(int n=0;n<f.N+(low?delay:0);n++){
        int age=n-(low?delay:0);
        const auto& p=f.controls[n];
        if(!low||!(n&1)){
            const int ix=low?(n/2)&mask:0;
            for(int j=0;j<notes;++j){
                const auto& v=f.initial[j];
                for(int o=0;o<2;++o){
                    Stereo x{};
                    if(n>=v.start&&n<f.N+(low?delay:0)){
                        const double pitch=v.pitch;const bool pulse=o==1&&f.shape==1;
                        const float gain=o==0?.58f:.36f;
                        auto* ph=phase[j].p[o].data();
                        if(low){
                            if(n==v.start)for(int k=0;k<16;++k)
                                ph[k]=nativeedge::wrap(ph[k]-pitch*(2*p.pair[o][k]-p.ratio[o][k]));
                            if(spline){
                                if(2*pitch*p.maxratio[o]>=.12)throw std::runtime_error("source bounds unproved");
                                if(pulse)padisland::render16<true>(ph,p.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch*2,gain,1,x.mid,x.side);
                                else padisland::render16<false>(ph,p.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch*2,gain,1,x.mid,x.side);
                            }else if(pulse)renderPositivePulse16(ph,p.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch*2,1,gain,1,x.mid,x.side);
                            else renderPositiveSaw16(ph,p.pair[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch*2,1,gain,1,x.mid,x.side);
                        }else if(pulse)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,x.mid,x.side);
                        else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,x.mid,x.side);
                        ++out.calls;
                    }
                    src[o].m[ix][j]=x.mid;src[o].s[ix][j]=x.side;
                }
            }
        }
        if(age<0||age>=f.N)continue;
        const auto& ctl=f.controls[age];
        if(low)for(auto& s:src)s.read(n,spline);
        const float currentFc=float(std::atan(ctl.g)*f.rate/pi);
        const float alpha=1.f-std::exp(float(-2*pi*currentFc/f.rate));
        filter.prepare(ctl.g,1.4142f-ctl.resonance*1.34f);
        second.prepare(ctl.g,1.4142f);
        // Delayed source consumption and upstream note signature, sub/noise,
        // and nonlinear input drive all execute at exactly the original 4x.
        for(int j=0;j<notes;j++){
            const auto& v=f.initial[j];auto& s=notesState[j];
            if(age<v.start){filterIn[0][j]=filterIn[1][j]=0;continue;}
            float raw=0,side=0;
            for(int o=0;o<2;++o){
                float m=low?src[o].mid[j]:src[o].m[0][j],w=low?src[o].side[j]:src[o].s[0][j];
                s.sig.oscillator(o,m,w,signature,16,true,sigCoeffs,v.pitch*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=v.pitch*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*std::sin(s.subPhase*2*pi)); // centered audible sub
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            raw+=(float(rng>>8)*(2.0f/16777215.0f)-1.0f)*.002f;
            s.sig.preFilter(raw,side,signature,sigCoeffs);
            if(drive>0){
                const float l=preDrive.process(raw+side),r=preDrive.process(raw-side);
                raw=.5f*(l+r);side=.5f*(l-r);
            }
            filterIn[0][j]=raw;filterIn[1][j]=side;
        }
        if(bank){
            const auto g=_mm256_set1_pd(filter.g),inv=_mm256_set1_pd(filter.reciprocal),inv2=_mm256_set1_pd(second.reciprocal);
            const auto coeff=_mm_set1_ps(alpha),rr=_mm_set1_ps(1+ctl.resonance*.7f);
            for(int j=0;j<notes;j+=4)if(age>=f.initial[j].start)for(int c=0;c<2;++c){
                auto x=_mm_load_ps(filterIn[c]+j);
                if(f.mode==0){
                    auto y=_mm_load_ps(pole[c]+j);
                    y=_mm_add_ps(y,_mm_mul_ps(coeff,_mm_sub_ps(_mm_mul_ps(x,rr),y)));
                    _mm_store_ps(pole[c]+j,y);
                    _mm_store_ps(filterOut[c]+j,y);
                }else{
                    auto y=filter4(x,state[c][0]+j,state[c][1]+j,g,inv);
                    if(f.mode==4)y=filter4(y,cascade[c][0]+j,cascade[c][1]+j,g,inv2);
                    _mm_store_ps(filterOut[c]+j,y);
                }
            }
        }else for(int j=0;j<notes;++j)if(age>=f.initial[j].start){
            auto& s=notesState[j];
            if(f.mode==0){
                for(int c=0;c<2;++c){
                    s.pole[c]+=alpha*(filterIn[c][j]*(1+ctl.resonance*.7f)-s.pole[c]);filterOut[c][j]=s.pole[c];
                }
            }else{
                auto y=svfStereoPair(filter,filterIn[0][j],filterIn[1][j],s.svf[0],s.svf[1],0);
                if(f.mode==4)y=svfStereoPair(second,y[0],y[1],s.cascade[0],s.cascade[1],0);
                filterOut[0][j]=y[0];filterOut[1][j]=y[1];
            }
        }
        float sumL=0,sumR=0;
        for(int j=0;j<notes;++j)if(age>=f.initial[j].start){
            auto& s=notesState[j];float m=filterOut[0][j],w=filterOut[1][j];
            s.sig.resonanceBody(m,w,signature,f.mode,ctl.resonance,currentFc,sigCoeffs);
            m+=s.sub;
            const float gain=f.env[age][j]*.14f;
            auto colour=colourPair(s.colour,col,(m+w)*gain,(m-w)*gain);
            s.sig.postVca(colour[0],colour[1],signature,sigCoeffs);
            sumL+=colour[0];sumR+=colour[1];
        }
        out.pcm[age*2]=sumL;out.pcm[age*2+1]=sumR;
    }
    out.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
    if(bank)for(int j=0;j<notes;++j)for(int c=0;c<2;++c){
        notesState[j].pole[c]=pole[c][j];
        for(int k=0;k<2;++k){notesState[j].svf[c][k]=state[c][k][j];notesState[j].cascade[c][k]=cascade[c][k][j];}
    }
    return out;
}
int main(int argc,char**argv){
    if(argc!=8)return 2;
    int host=std::stoi(argv[1]),mode=std::stoi(argv[2]),motion=std::stoi(argv[3]),shape=std::stoi(argv[4]);
    float drive=std::stof(argv[5]),signature=std::stof(argv[6]);double fc=std::stod(argv[7]);
    Fixture f(host,mode,motion,shape,fc,.65);
    const std::string prefix="stage-"+std::string(argv[1])+"-"+argv[2]+"-"+argv[3]+"-"+argv[4]+"-"+argv[5]+"-"+argv[6]+"-"+argv[7];
    const int order[]{0,1,2,3,3,2,1,0};
    StageResult ref;
    for(int i=0;i<8;i++){
        int route=order[i];auto r=stage(f,route,drive,signature);
        std::cout<<prefix<<","<<i<<","<<route<<","<<r.ms<<","<<r.calls<<std::endl;
        if(i==0)ref=r;
        if(route==1){
            if(r.pcm!=ref.pcm)throw std::runtime_error("bank actual high-rate output differs");
            for(int j=0;j<notes;++j)for(int c=0;c<2;++c){
                const auto& a=ref.state[j];const auto& b=r.state[j];
                if(a.pole[c]!=b.pole[c]||a.colour.memory!=b.colour.memory||a.colour.input!=b.colour.input||a.colour.output!=b.colour.output||a.sig.filterBass!=b.sig.filterBass||a.sig.pre.dc!=b.sig.pre.dc||a.sig.post.dc!=b.sig.post.dc)
                    throw std::runtime_error("bank broader states differ");
                for(int k=0;k<2;++k)if(a.svf[c][k]!=b.svf[c][k]||a.cascade[c][k]!=b.cascade[c][k])throw std::runtime_error("bank filter state differs");
            }
        }
        if(i<4){std::ofstream file(prefix+"-"+std::to_string(route)+".f32",std::ios::binary);file.write(reinterpret_cast<const char*>(r.pcm.data()),r.pcm.size()*sizeof(float));}
    }
}

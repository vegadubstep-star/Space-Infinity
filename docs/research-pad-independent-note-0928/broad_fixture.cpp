// Combined source/filter island qualification with original note colour
// classes, two independent source histories, full high-rate sub/noise,
// distinct filter and envelope ages, and mode0/4 filter bank.
// The fixture is not FL Studio or actual factory playback.
#define main prior_fixture_main
#include "native_fixture.cpp"
#undef main
#include "SignatureVoicing.h"
#include "AnalogueResponse.h"
#include "StereoCircuitKernels.h"
#include "NativeTableIsland.h"
#include "BroadStageBank.h"
struct SourceHistory {
    alignas(32) float m[64][notes]{},s[64][notes]{};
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
struct StageResult {double ms;std::vector<float> pcm;size_t calls;std::array<ActualNote,notes> state; std::array<Bank::Phase,notes> finalPhase;};
struct Tables {
    std::unique_ptr<const infinity::PhysicalWaveBank> physical=infinity::PhysicalWaveBank::build();
    std::shared_ptr<const infinity::CustomTableQuality> custom;
    // Each fixture represents an exact adjacent-pair slice of a source:
    // physical 4,6,7 (actual); type38 follows the original source generator;
    // custom is a declared synthetic harmonic table, not factory sample.
    std::shared_ptr<const infinity::CustomTableQuality> skew;
    Tables() {
        infinity::Wavetable w;w.count=2;
        for(int f=0;f<2;++f){
            float mean=0,peak=0;
            for(int i=0;i<512;++i){
                double x=double(i)/512;float value=0;
                for(int h=1;h<=64;++h){float k=float(h),morph=float(f+5)/16;
                    float a=std::sin(k*float(::pi)*(.22f+.15f*morph))/(k*k);
                    value+=a*std::exp(-k*.05f*morph)*std::sin(float(x*2*::pi*h));
                }
                w.frames[f][i]=value;mean+=value/512.f;
            }
            for(auto& x:w.frames[f]){x-=mean;peak=std::max(peak,std::abs(x));}
            for(auto& x:w.frames[f])x/=peak;
        }
        skew=infinity::CustomTableQuality::build(w);
        for(int f=0;f<2;++f)for(int i=0;i<512;++i)
            w.frames[f][i]=float(.67*std::sin(2*::pi*i/512.)+.19*std::sin(14*::pi*i/512.)+.1*std::cos((28+f*8)*::pi*i/512.)+.05*std::sin((196+f*36)*::pi*i/512.));
        custom=infinity::CustomTableQuality::build(w);
    }
    infinity::BuiltinFrameRead frame(int wave)const {
        auto t=wave==30?custom->frameRead(0):wave==38?skew->frameRead(0):physical->frameRead(wave,5.f/16);
        return {t.first,t.second,0};
    }
};
struct NoteTables { nativeisland::Bank a,b; double base=0,maxHz=0; };
using BankArray=std::array<std::array<NoteTables,2>,notes>;

StageResult stage(Fixture const& f,const Tables& tables,const BankArray& banks,int wa,int wb,int route,float drive,float signature){
    using namespace infinity;
    const bool low=(route&1)!=0,bank=true,wide=(route&2)!=0,rational=(route&4)!=0;
    StageResult out{};out.pcm.resize(f.N*2);
    alignas(32) Bank::Phase phase[notes];
    SourceHistory src[2];
    alignas(32) float wholeM[2][64][notes]{},wholeS[2][64][notes]{};
    const int waves[2]{wa,wb};
    const auto frameA=wa>=4?tables.frame(wa):infinity::BuiltinFrameRead{},frameB=wb>=4?tables.frame(wb):infinity::BuiltinFrameRead{};
    const infinity::BuiltinFrameRead frames[2]{frameA,frameB};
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
    broadstage::Stage stageBank;
    for(int j=0;j<notes;++j)stageBank.prepare(sigCoeffs,j,f.initial[j].pitch*f.rate);
    auto t0=std::chrono::steady_clock::now();
    for(int n=0;n<f.N+(low?delay:0);n++){
        int age=n-(low?delay:0);
        const auto& p=f.controls[n];
        const float scanAt=f.motion?float(.5+.45*std::sin(n*2*::pi*.33/f.rate)):.35f;
        for(int j=0;j<notes;++j){
            const auto& v=f.initial[j];
            for(int o=0;o<2;++o){
                Stereo x{};
                const bool island=low&&waves[o]>=4;
                const int ix=island?(n/4)&mask:n&mask;
                if(n>=v.start){
                    const double pitch=v.pitch;
                    const float gain=o==0?.58f:.36f;
                    auto* ph=phase[j].p[o].data();
                    if(island){
                        if(n&3)nativeisland::advance(ph,p.ratio[o].data(),pitch);
                        else{
                            const auto& bk=banks[j][o];
                            const float scan=scanAt;
                            nativeisland::render(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,bk.base,bk.a.data.data(),bk.b.data.data(),scan,gain,1,x.mid,x.side);
                            ++out.calls;
                        }
                    }else{
                        if(waves[o]>=4){
                            auto frame=frames[o];frame.frameMix=scanAt;
                            renderAdjacentTable16(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,banks[j][o].base,false,frame,gain,1,x.mid,x.side);
                        } else if(waves[o]==1)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,x.mid,x.side);
                        else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,x.mid,x.side);
                        ++out.calls;
                    }
                }
                if(island){if(!(n&3)){src[o].m[ix][j]=x.mid;src[o].s[ix][j]=x.side;}}
                else {wholeM[o][ix][j]=x.mid;wholeS[o][ix][j]=x.side;}
            }
        }
        if(n==f.N-1) for(int j=0;j<notes;++j) out.finalPhase[j]=phase[j];
        if(age<0||age>=f.N)continue;
        const auto& ctl=f.controls[age];
        // Halfband identity compensation: same even-age sample, symmetric
        // odd reconstruction. Noneligible source uses an exact delay.
        if(low)for(int o=0;o<2;++o)if(waves[o]>=4){
            auto& z=src[o];const int j=n/4,phase=n&3;
            constexpr float poly[4][17]={{0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,1.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f,0.000000000000000e+00f},{-7.149138607658700e-05f,7.141920962698365e-04f,-3.045218972441753e-03f,9.140677071631138e-03f,-2.239432023443359e-02f,4.885552555232631e-02f,-1.047434837657767e-01f,2.890996118120723e-01f,8.965922426770334e-01f,-1.622503565256817e-01f,7.105816479007124e-02f,-3.338968262387339e-02f,1.458882766631249e-02f,-5.447783160629145e-03f,1.564349008099823e-03f,-2.712540049036710e-04f,0.000000000000000e+00f},{-2.109001516749571e-04f,1.521513227239975e-03f,-5.812659960190146e-03f,1.642115364852495e-02f,-3.878811372177957e-02f,8.330480144968889e-02f,-1.825748718642029e-01f,6.261390773723937e-01f,6.261390773723937e-01f,-1.825748718642029e-01f,8.330480144968889e-02f,-3.878811372177957e-02f,1.642115364852495e-02f,-5.812659960190146e-03f,1.521513227239975e-03f,-2.109001516749571e-04f,0.000000000000000e+00f},{-2.712540049036710e-04f,1.564349008099823e-03f,-5.447783160629145e-03f,1.458882766631249e-02f,-3.338968262387339e-02f,7.105816479007124e-02f,-1.622503565256817e-01f,8.965922426770334e-01f,2.890996118120723e-01f,-1.047434837657767e-01f,4.885552555232631e-02f,-2.239432023443359e-02f,9.140677071631138e-03f,-3.045218972441753e-03f,7.141920962698365e-04f,-7.149138607658700e-05f,0.000000000000000e+00f}};
            if(phase==0)for(int k=0;k<notes;++k){z.mid[k]=z.m[(j-8)&mask][k];z.side[k]=z.s[(j-8)&mask][k];}
            else for(int k=0;k<notes;k+=8){
                auto m=_mm256_setzero_ps(),s=_mm256_setzero_ps();
                for(int tap=0;tap<16;++tap){int a=(j-tap)&mask;auto c=_mm256_set1_ps(poly[phase][tap]);
                    m=_mm256_add_ps(m,_mm256_mul_ps(c,_mm256_load_ps(z.m[a]+k)));
                    s=_mm256_add_ps(s,_mm256_mul_ps(c,_mm256_load_ps(z.s[a]+k)));}
                _mm256_store_ps(z.mid+k,m);_mm256_store_ps(z.side+k,s);
            }
        }
        const float currentFc=float(std::atan(ctl.g)*f.rate/::pi);
        const float alpha=1.f-std::exp(float(-2*::pi*currentFc/f.rate));
        filter.prepare(ctl.g,1.4142f-ctl.resonance*1.34f);
        second.prepare(ctl.g,1.4142f);
        // Delayed source consumption and upstream note signature, sub/noise,
        // and nonlinear input drive all execute at exactly the original 4x.
        alignas(32) float midIn[2][notes],sideIn[2][notes],noiseIn[notes],subIn[notes];
        for(int j=0;j<notes;j++){
            const auto& v=f.initial[j];auto& s=notesState[j];
            if(age<v.start){filterIn[0][j]=filterIn[1][j]=0;continue;}
            float raw=0,side=0;
            for(int o=0;o<2;++o){
                float m=low&&waves[o]>=4?src[o].mid[j]:wholeM[o][age&mask][j],w=low&&waves[o]>=4?src[o].side[j]:wholeS[o][age&mask][j];
                if(wide){midIn[o][j]=m;sideIn[o][j]=w;} else s.sig.oscillator(o,m,w,signature,16,true,sigCoeffs,v.pitch*f.rate);
                raw+=m;side+=w;
            }
            s.subPhase+=v.pitch*.5;if(s.subPhase>=1)s.subPhase-=1;
            s.sub=float(.012*std::sin(s.subPhase*2*::pi)); // centered audible sub
            auto& rng=s.noise;rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
            const float nx=(float(rng>>8)*(2.0f/16777215.0f)-1.0f)*.002f;
            if(wide){noiseIn[j]=nx;subIn[j]=s.sub;continue;}
            raw+=nx;
            s.sig.preFilter(raw,side,signature,sigCoeffs);
            if(drive>0){
                const float l=preDrive.process(raw+side),r=preDrive.process(raw-side);
                raw=.5f*(l+r);side=.5f*(l-r);
            }
            filterIn[0][j]=raw;filterIn[1][j]=side;
        }
        if(wide)for(int j=0;j<notes;j+=8)if(age>=f.initial[j].start){
            using namespace broadstage;
            auto mm=a(stageBank.tone(0,0,j,_mm256_load_ps(midIn[0]+j),signature,sigCoeffs),stageBank.tone(1,0,j,_mm256_load_ps(midIn[1]+j),signature,sigCoeffs));
            auto ss=a(stageBank.tone(0,1,j,_mm256_load_ps(sideIn[0]+j),signature,sigCoeffs),stageBank.tone(1,1,j,_mm256_load_ps(sideIn[1]+j),signature,sigCoeffs));
            mm=a(mm,_mm256_load_ps(noiseIn+j));
            if(signature>0){
                auto l=stageBank.signatureColour(0,j,a(mm,ss),signature,sigCoeffs,false),r=stageBank.signatureColour(1,j,d(mm,ss),signature,sigCoeffs,false);
                mm=m(s(.5f),a(l,r));ss=m(s(.5f),d(l,r));
            }
            if(drive>0){
                auto l=stageBank.drive(a(mm,ss),preDrive,rational),r=stageBank.drive(d(mm,ss),preDrive,rational);
                mm=m(s(.5f),a(l,r));ss=m(s(.5f),d(l,r));
            }
            _mm256_store_ps(filterIn[0]+j,mm);_mm256_store_ps(filterIn[1]+j,ss);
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
        if(!wide)for(int j=0;j<notes;++j)if(age>=f.initial[j].start){
            auto& s=notesState[j];float m=filterOut[0][j],w=filterOut[1][j];
            s.sig.resonanceBody(m,w,signature,f.mode,ctl.resonance,currentFc,sigCoeffs);
            m+=s.sub;
            const float gain=f.env[age][j]*.14f;
            auto colour=colourPair(s.colour,col,(m+w)*gain,(m-w)*gain);
            s.sig.postVca(colour[0],colour[1],signature,sigCoeffs);
            sumL+=colour[0];sumR+=colour[1];
        }
        if(wide)for(int j=0;j<notes;j+=8)if(age>=f.initial[j].start){
            using namespace broadstage;
            auto mm=stageBank.resonance(0,j,_mm256_load_ps(filterOut[0]+j),signature,f.mode,ctl.resonance,currentFc,sigCoeffs);
            auto ss=stageBank.resonance(1,j,_mm256_load_ps(filterOut[1]+j),signature,f.mode,ctl.resonance,currentFc,sigCoeffs);
            mm=a(mm,_mm256_load_ps(subIn+j));
            auto gain=m(_mm256_loadu_ps(f.env[age].data()+j),s(.14f));
            auto l=stageBank.colour(0,j,m(a(mm,ss),gain),col,rational),r=stageBank.colour(1,j,m(d(mm,ss),gain),col,rational);
            l=stageBank.signatureColour(0,j,l,signature,sigCoeffs,true);
            r=stageBank.signatureColour(1,j,r,signature,sigCoeffs,true);
            alignas(32) float L[8],R[8];_mm256_store_ps(L,l);_mm256_store_ps(R,r);
            for(int k=0;k<8;++k){sumL+=L[k];sumR+=R[k];}
        }
        out.pcm[age*2]=sumL;out.pcm[age*2+1]=sumR;
    }
    out.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
    if(bank)for(int j=0;j<notes;++j)for(int c=0;c<2;++c){
        notesState[j].pole[c]=pole[c][j];
        for(int k=0;k<2;++k){notesState[j].svf[c][k]=state[c][k][j];notesState[j].cascade[c][k]=cascade[c][k][j];}
    }
    if(wide)for(int j=0;j<notes;++j){
        auto& ns=notesState[j];
        for(int o=0;o<2;++o){
            ns.sig.tone[o].profile=stageBank.profile[j];
            for(int ch=0;ch<2;++ch){
                ns.sig.tone[o].low[ch]=stageBank.lo[o][ch].v[j];ns.sig.tone[o].body[ch]=stageBank.body[o][ch].v[j];ns.sig.tone[o].air[ch]=stageBank.air[o][ch].v[j];
            }
        }
        for(int ch=0;ch<2;++ch){
            ns.sig.pre.dc[ch]=stageBank.preDc[ch].v[j];ns.sig.post.dc[ch]=stageBank.postDc[ch].v[j];ns.sig.filterBass[ch]=stageBank.bass[ch].v[j];
            ns.colour.memory[ch]=stageBank.mem[ch].v[j];ns.colour.input[ch]=stageBank.input[ch].v[j];ns.colour.output[ch]=stageBank.output[ch].v[j];
        }
    }
    return out;
}
int broad_fixture_main(int argc,char**argv){
    if(argc!=9)return 2;
    int host=std::stoi(argv[1]),mode=std::stoi(argv[2]),motion=std::stoi(argv[3]),wa=std::stoi(argv[4]),wb=std::stoi(argv[5]);
    float drive=std::stof(argv[6]),signature=std::stof(argv[7]);double fc=std::stod(argv[8]);
    Fixture f(host,mode,motion,1,fc,.45);Tables tables;BankArray banks;
    int waves[]{wa,wb};
    for(int j=0;j<notes;++j)for(int o=0;o<2;++o){
        auto& bk=banks[j][o];bk.base=std::log2(f.initial[j].pitch*1024);
        if(waves[o]<4)continue;
        // Bound from the exact whole trajectory; production requires a
        // block/prepared worst-case musical pitch and detune bound.
        double maxRatio=0;for(const auto& p:f.controls)for(double r:p.ratio[o])maxRatio=std::max(maxRatio,r);
        bk.maxHz=f.initial[j].pitch*f.rate*maxRatio;
        auto frame=tables.frame(waves[o]);bk.a.build(frame.first,bk.maxHz,host);bk.b.build(frame.second,bk.maxHz,host);
    }
    std::string prefix="broadstage";for(int q=1;q<argc;++q)prefix+="-"+std::string(argv[q]);
    std::array<Bank::Phase,notes> expected{}; std::array<StageResult,2> ref;
    int order[]{0,2,3,1,6,7,7,6,1,3,2,0};
    for(int i=0;i<12;++i){
        const int route=order[i];auto r=stage(f,tables,banks,wa,wb,route,drive,signature);
        if(i==0) expected=r.finalPhase; else for(int j=0;j<notes;++j) for(int o=0;o<2;++o) for(int k=0;k<16;++k) if(expected[j].p[o][k]!=r.finalPhase[j].p[o][k]) {std::cerr<<"phase mismatch "<<j<<" "<<o<<" "<<k<<std::endl;return 3;}
        if(route<2){if(ref[route].pcm.empty())ref[route]=r;else if(ref[route].pcm!=r.pcm)return 4;}
        if(route==2||route==3) {
            // Do not silently accept a numerical difference in the exact wide arm.
            if(!ref[route&1].pcm.empty()&&ref[route&1].pcm!=r.pcm){std::cerr<<"wide PCM mismatch "<<route<<std::endl;return 5;}
            if(!ref[route&1].pcm.empty())for(int j=0;j<notes;++j){
                auto& x=r.state[j];auto& y=ref[route&1].state[j];
                bool same=true;
                for(int o=0;o<2;++o){auto& a=x.sig.tone[o];auto& b=y.sig.tone[o];same&=a.low==b.low&&a.body==b.body&&a.air==b.air;
                    const auto& u=a.profile;const auto& v=b.profile;same&=u.lower==v.lower&&u.upper==v.upper&&u.air==v.air&&u.bodyGain==v.bodyGain&&u.bassGain==v.bassGain&&u.airLoss==v.airLoss&&u.previousFrequency==v.previousFrequency&&u.previousPole==v.previousPole;}
                same&=x.sig.pre.dc==y.sig.pre.dc&&x.sig.post.dc==y.sig.post.dc&&x.sig.filterBass==y.sig.filterBass&&x.colour.memory==y.colour.memory&&x.colour.input==y.colour.input&&x.colour.output==y.colour.output;
                if(!same||std::memcmp(x.svf,y.svf,sizeof(x.svf))||std::memcmp(x.cascade,y.cascade,sizeof(x.cascade))||std::memcmp(x.pole,y.pole,sizeof(x.pole))||x.sub!=y.sub||x.subPhase!=y.subPhase||x.noise!=y.noise){std::cerr<<"wide state mismatch "<<route<<" "<<j<<std::endl;return 6;}
            }
        }
        std::cout<<prefix<<","<<i<<","<<route<<","<<r.ms<<","<<r.calls<<std::endl;
        if(i<6){std::ofstream file(prefix+"-"+std::to_string(route)+".f32",std::ios::binary);file.write(reinterpret_cast<const char*>(r.pcm.data()),r.pcm.size()*sizeof(float));}
    }
}

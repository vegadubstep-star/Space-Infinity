#define broad_fixture_main previous_broad_fixture_main
#include "broad_fixture.cpp"
#undef broad_fixture_main
#include "coeff.h"
StageResult windowStage(Fixture const& f,const Tables& tables,const BankArray& banks,int wa,int wb,int route,float drive,float signature,int tileLength){
    using namespace infinity;
    const bool low=route!=0,bank=true,wide=true,rational=false;
    StageResult out{};out.pcm.resize(f.N*2);
    alignas(32) Bank::Phase phase[notes];
    std::vector<std::array<std::array<Stereo,notes>,2>> tape(tileLength);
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
    for(int n=0;n<f.N;++n){
        const int age=n;
        if(n%tileLength==0){
            const int count=std::min(tileLength,f.N-n);
            for(int j=0;j<count;++j)tape[j]={};
            for(int j=0;j<notes;++j){
                const auto& v=f.initial[j];
                for(int o=0;o<2;++o){
                    // Restrict 2x to actual unwarped physical family. All
                    // other oscillators use original exact-rate source.
                    const bool eligible=low&&waves[o]>=4&&waves[o]<=9;
                    auto* ph=phase[j].p[o].data();
                    const int begin=std::max(n,v.start)-n;
                    const auto first=[&](int k){return k>=begin+31&&k+31<count&&(k&1);};
                    for(int k=begin;k<count;++k){
                        const int t=n+k;const auto& p=f.controls[t];
                        auto& x=tape[k][o][j];
                        if(eligible&&first(k)){nativeisland::advance(ph,p.ratio[o].data(),v.pitch);continue;}
                        const float gain=o==0?.58f:.36f;
                        if(waves[o]>=4){
                            auto frame=frames[o];
                            // Full real physical scan path, not one fixed adjacent pair.
                            const float scan=f.motion?float(.5+.45*std::sin(t*2*::pi*17./f.rate)):.35f;
                            if(waves[o]<=9){const auto r=tables.physical->frameRead(waves[o],scan);frame={r.first,r.second,r.blend};}
                            else frame.frameMix=scan;
                            renderAdjacentTable16(ph,p.ratio[o].data(),p.log[o].data(),f.weights[o].data(),f.stereo[o].data(),v.pitch,banks[j][o].base,false,frame,gain,1,x.mid,x.side);
                        }else if(waves[o]==1)renderPositivePulse16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),v.pitch,1,gain,1,x.mid,x.side);
                        else renderPositiveSaw16(ph,p.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),v.pitch,1,gain,1,x.mid,x.side);
                        ++out.calls;
                    }
                    if(eligible)for(int k=begin+31;k+31<count;++k)if(first(k)){
                        auto& x=tape[k][o][j];
                        for(size_t z=0;z<h16.size();++z){
                            const int d=int(2*z+1);const auto l=tape[k-d][o][j],r=tape[k+d][o][j];
                            x.mid+=h16[z]*(l.mid+r.mid);x.side+=h16[z]*(l.side+r.side);
                        }
                    }
                }
            }
        }
        if(n==f.N-1)for(int j=0;j<notes;++j)out.finalPhase[j]=phase[j];
        const auto& ctl=f.controls[age];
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
                const auto x=tape[n%tileLength][o][j];float m=x.mid,w=x.side;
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

int main(int argc,char**argv){
 if(argc!=8)return 2;
 int host=std::stoi(argv[1]),motion=std::stoi(argv[2]),wa=std::stoi(argv[3]),wb=std::stoi(argv[4]),tile=std::stoi(argv[5]);
 float drive=std::stof(argv[6]);
 Fixture f(host,0,motion,1,std::stod(argv[7]),.45);Tables tables;BankArray banks;
 for(int j=0;j<notes;++j)for(int o=0;o<2;++o)banks[j][o].base=std::log2(f.initial[j].pitch*1024);
 std::string prefix="window";for(int q=1;q<argc;++q)prefix+="-"+std::string(argv[q]);
 std::array<std::vector<float>,2> signal;
 std::array<Bank::Phase,notes> phases;
 int order[]={0,1,1,0,1,0};
 for(int i=0;i<6;++i){
    int r=order[i];auto v=windowStage(f,tables,banks,wa,wb,r,drive,0.1f,tile);
    if(i==0)phases=v.finalPhase;
    else for(int j=0;j<notes;++j)for(int o=0;o<2;++o)if(v.finalPhase[j].p[o]!=phases[j].p[o])throw std::runtime_error("phase mismatch");
    if(signal[r].empty()){signal[r]=v.pcm;std::ofstream file(prefix+"-"+std::to_string(r)+".f32",std::ios::binary);file.write(reinterpret_cast<const char*>(v.pcm.data()),v.pcm.size()*sizeof(float));}
    else if(signal[r]!=v.pcm)throw std::runtime_error("repeat mismatch");
    std::cout<<prefix<<","<<i<<","<<r<<","<<v.ms<<","<<v.calls<<std::endl;
 }
}

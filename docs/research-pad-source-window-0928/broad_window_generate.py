from pathlib import Path
src=(Path(__file__).parent/'../research-pad-independent-note-0928/broad_fixture.cpp').read_text()
a=src.index('StageResult stage('); b=src.index('int broad_fixture_main(',a)
s=src[a:b]
s=s.replace('StageResult stage(', 'StageResult windowStage(').replace('int route,float drive,float signature','int route,float drive,float signature,int tileLength')
s=s.replace('const bool low=(route&1)!=0,bank=true,wide=(route&2)!=0,rational=(route&4)!=0;', 'const bool low=route!=0,bank=true,wide=true,rational=false;')
s=s.replace('    SourceHistory src[2];\n    alignas(32) float wholeM[2][64][notes]{},wholeS[2][64][notes]{};', '    std::vector<std::array<std::array<Stereo,notes>,2>> tape(tileLength);')
beg=s.index('    for(int n=0;n<f.N+(low?delay:0);n++){')
end=s.index('        const float currentFc',beg)
s=s[:beg]+'''    for(int n=0;n<f.N;++n){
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
                            const float scan=f.motion?float(.5+.45*std::sin(t*2*::pi*.33/f.rate)):.35f;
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
''' + s[end:]
s=s.replace('float m=low&&waves[o]>=4?src[o].mid[j]:wholeM[o][age&mask][j],w=low&&waves[o]>=4?src[o].side[j]:wholeS[o][age&mask][j];','const auto x=tape[n%tileLength][o][j];float m=x.mid,w=x.side;')
out=Path(__file__).with_name('broad_window.cpp')
out.write_text('#define broad_fixture_main previous_broad_fixture_main\n#include "broad_fixture.cpp"\n#undef broad_fixture_main\n#include "coeff.h"\n'+s+'''
int main(int argc,char**argv){
 if(argc!=7)return 2;
 int host=std::stoi(argv[1]),motion=std::stoi(argv[2]),wa=std::stoi(argv[3]),wb=std::stoi(argv[4]),tile=std::stoi(argv[5]);
 float drive=std::stof(argv[6]);
 Fixture f(host,0,motion,1,8400.,.45);Tables tables;BankArray banks;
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
''')

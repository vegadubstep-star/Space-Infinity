#define main prior_fixture_main
#include "native_fixture.cpp"
#undef main
#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
#include "CellCache.h"
struct alignas(32) Phases { D16 value[2]; };
struct Result2 { double ms; std::vector<float> pcm; std::array<Phases,notes> final; };
Result2 run(const Fixture& f,const infinity::PhysicalWaveBank& b,int shape,int mode){
    Result2 r{};r.pcm.resize(f.N*notes*4);for(int j=0;j<notes;++j)for(int o=0;o<2;++o)r.final[j].value[o]=f.initial[j].phase[o];
    std::array<double,notes> bases{};for(int j=0;j<notes;++j)bases[j]=std::log2(f.initial[j].pitch*1024);
    std::array<std::array<cellcache::Cache,2>,notes> cache{};
    auto t0=std::chrono::steady_clock::now();
    const auto frame=b.frameRead(7,5.f/16);const infinity::BuiltinFrameRead table{frame.first,frame.second,.35f};
    auto scan=[&](int n){return f.motion?float(.5+.45*std::sin(n*2*pi*.33/f.rate)):.35f;};
    auto value=[&](int n,int j,int o,float m,float s){auto k=(n*notes+j)*4+o*2;r.pcm[k]=m;r.pcm[k+1]=s;};
    for(int n=0;n<f.N;n+=8){
        int num=std::min(8,f.N-n);
        float scans[8]{};for(int a=0;a<num;++a)scans[a]=scan(n+a);
        for(int j=0;j<notes;++j)for(int o=0;o<2;++o){
            int wave=o==0?shape:7;auto& p=r.final[j].value[o];
            const auto pitch=f.initial[j].pitch;auto base=bases[j];
            for(int a=0;a<num;++a)if(n+a>=f.initial[j].start){
                float m=0,s=0;const auto& c=f.controls[n+a];float gain=o==0?.58f:.36f;
                auto fr=table;fr.frameMix=scans[a];
                if(wave==0)infinity::renderPositiveSaw16(p.data(),c.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,m,s);
                else if(wave==1)infinity::renderPositivePulse16(p.data(),c.ratio[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,1,gain,1,m,s);
                else if(mode)cellcache::render(cache[j][o],p.data(),c.ratio[o].data(),c.log[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,base,fr,gain,1,m,s);
                else infinity::renderAdjacentTable16(p.data(),c.ratio[o].data(),c.log[o].data(),f.weights[o].data(),f.stereo[o].data(),pitch,base,false,fr,gain,1,m,s);
                value(n+a,j,o,m,s);
            }
        }
    }
    r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();return r;
}
int main(){
    auto b=infinity::PhysicalWaveBank::build();std::cout<<"host,motion,shape,pass,mode,ms,samples,exact\n";
    for(int rate:{44100,48000,96000})for(int motion:{0,1,2})for(int shape:{0,1,7}){
        Fixture f(rate,0,motion,1,1800.,.28);Result2 ref;
        int order[]={0,1,1,0,1,0,0,1};
        for(int i=0;i<8;++i){
            auto r=run(f,*b,shape,order[i]);
            if(i==0)ref=r;
            bool ok=std::memcmp(r.pcm.data(),ref.pcm.data(),r.pcm.size()*sizeof(float))==0&&std::memcmp(r.final.data(),ref.final.data(),sizeof(r.final))==0;
            std::cout<<rate<<','<<motion<<','<<shape<<','<<i<<','<<order[i]<<','<<r.ms<<','<<r.pcm.size()<<','<<ok<<std::endl;
            if(!ok)return 3;
        }
    }
}

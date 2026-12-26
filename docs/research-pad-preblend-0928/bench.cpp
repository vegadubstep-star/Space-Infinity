#define main prior_fixture_main
#include "native_fixture.cpp"
#undef main
#include "PhysicalWaveBank.h"
#include "AdjacentTable16.h"
namespace infinity {void renderScalarLoadTable16(double*,const double*,const double*,const float*,const float*,double,double,bool,const BuiltinFrameRead&,float,float,float&,float&) noexcept;}
struct alignas(32) Phases { D16 value[2]; };
struct Result2 { double ms=0; std::vector<float> pcm; std::array<Phases,notes> final; uint64_t blend=0,full=0; };
struct PackedFrame {
    alignas(32) std::array<float,9*512> values;
    infinity::BuiltinFrameRead prepare(infinity::BuiltinFrameRead frame){
        if(frame.frameMix==0.f)return frame;
        for(size_t j=0;j<values.size();++j){float a=frame.first[j];values[j]=a+(frame.second[j]-a)*frame.frameMix;}
        return {values.data(),values.data(),0.f};
    }
};
Result2 run(const Fixture& f,const infinity::PhysicalWaveBank& bank,const infinity::CustomTableQuality& custom,int shape,int scanMode,int mode) {
    Result2 r; r.pcm.resize(f.N*notes*2);
    for(int j=0;j<notes;++j)for(int o=0;o<2;++o)r.final[j].value[o]=f.initial[j].phase[o];
    std::array<double,notes> bases{};for(int j=0;j<notes;++j)bases[j]=std::log2(f.initial[j].pitch*1024);
    auto t0=std::chrono::steady_clock::now();
    auto scan=[&](int age,int o){return scanMode?float(.5+.44*std::sin(age*2*pi*(o?4.3:.33)/f.rate+o*.25)):o?.623f:.36f;};
    auto read=[&](int o,float s){auto v=(shape==30&&o==0)?custom.frameRead(s):bank.frameRead(o==0?shape:7,s);return infinity::BuiltinFrameRead{v.first,v.second,v.blend};};
    for(int n=0;n<f.N;n+=256) {
        int num=std::min(256,f.N-n);
        infinity::BuiltinFrameRead arms[2];PackedFrame packed[2];
        const bool blend=(mode>=2)&&!scanMode;
        if(blend)for(int o=0;o<2;++o)arms[o]=packed[o].prepare(read(o,scan(n,o)));
        for(int j=0;j<notes;++j)for(int a=0;a<num;++a)if(n+a>=f.initial[j].start) {
            const auto& c=f.controls[n+a];float m=0.f,s=0.f;
            for(int o=0;o<2;++o) {
                auto fr=blend?arms[o]:read(o,scan(n+a,o));
                auto& p=r.final[j].value[o];
                const auto pitch=f.initial[j].pitch;
                // Exact conservative highest possible mip test for this synthetic ratio bank.
                const auto top=bases[j]+std::log2(c.maxratio[o])<0;
                auto fn=(mode&1)?infinity::renderScalarLoadTable16:infinity::renderAdjacentTable16;
                fn(p.data(),c.ratio[o].data(),c.log[o].data(),f.weights[o].data(),f.stereo[o].data(),
                    pitch,bases[j],top,fr,o?.36f:.58f,1.f,m,s);
                if(blend)++r.blend;else ++r.full;
            }
            auto pos=(size_t(n+a)*notes+j)*2;r.pcm[pos]=m;r.pcm[pos+1]=s;
        }
    }
    r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();return r;
}
int main(){
    auto b=infinity::PhysicalWaveBank::build();
    infinity::Wavetable custom;custom.count=17;
    for(int f=0;f<17;++f)for(int i=0;i<512;++i){double t=i*2*pi/512;custom.frames[f][i]=float(.49*std::sin(t)+.38*std::sin((f+3)*t)+.10*std::sin((2*f+41)*t));}
    auto q=infinity::CustomTableQuality::build(custom);
    std::cout<<"host,motion,shape,scan,pass,mode,ms,components,blended,full,phase_exact,pcm_exact,relative_db,max_abs\n";
    for(int rate:{44100,48000,96000})for(int motion:{0,2})for(int shape:{6,7,30})for(int sm:{0,1}){
        Fixture f(rate,0,motion,1,1800.,.28);Result2 ref;
        const int order[]={0,1,2,3,3,2,1,0};
        for(int i=0;i<8;++i){
            auto r=run(f,*b,*q,shape,sm,order[i]);
            if(i==0)ref=r;
            bool phase=std::memcmp(r.final.data(),ref.final.data(),sizeof(r.final))==0;
            bool exact=std::memcmp(r.pcm.data(),ref.pcm.data(),r.pcm.size()*sizeof(float))==0;
            long double e=0,p=0;float mx=0;
            for(size_t z=0;z<r.pcm.size();++z){double d=double(r.pcm[z])-ref.pcm[z];e+=d*d;p+=double(ref.pcm[z])*ref.pcm[z];mx=std::max(mx,float(std::abs(d)));}
            std::cout<<rate<<','<<motion<<','<<shape<<','<<sm<<','<<i<<','<<order[i]<<','<<r.ms<<','<<r.pcm.size()<<','<<r.blend<<','<<r.full<<','<<phase<<','<<exact<<','<<(e==0?-999.:10*std::log10(e/p))<<','<<mx<<std::endl;
            if(!phase||((order[i]<2||sm)&&!exact))return 3;
        }
    }
}
